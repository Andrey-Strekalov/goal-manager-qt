#include "udpsync.h"

#include <QAbstractSocket>
#include <QDebug>
#include <QNetworkInterface>
#include <QTimer>
#include <QUdpSocket>
#include <QUuid>

namespace {
constexpr int kAnnounceIntervalMs = 3000;

// Формат: "ТИП|идентификатор|имя|порт|текст".
QByteArray makePacket(const QString &type, const QString &id, const QString &name,
                      quint16 port, const QString &text = QString())
{
    QString line = type + QLatin1Char('|') + id + QLatin1Char('|') + name
                   + QLatin1Char('|') + QString::number(port);
    if (!text.isEmpty())
        line += QLatin1Char('|') + text;
    return line.toUtf8();
}

QList<QHostAddress> broadcastTargets()
{
    QList<QHostAddress> targets;
    const auto add = [&targets](const QHostAddress &address) {
        if (!address.isNull() && !targets.contains(address))
            targets.append(address);
    };

    add(QHostAddress::Broadcast);
    for (const QNetworkInterface &iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning))
            continue;
        if (flags & QNetworkInterface::IsLoopBack)
            continue;
        for (const QNetworkAddressEntry &entry : iface.addressEntries()) {
            if (entry.ip().protocol() != QAbstractSocket::IPv4Protocol)
                continue;
            add(entry.broadcast());
        }
    }
    add(QHostAddress::LocalHost);   // два экземпляра на одной машине
    return targets;
}
}

UdpSync::UdpSync(QObject *parent)
    : QObject(parent)
{
}

UdpSync::~UdpSync()
{
    stop();
}

bool UdpSync::start(const QString &name, quint16 chatPort, QString *error)
{
    stop();

    m_name = name;
    m_id = QUuid::createUuid().toString(QUuid::WithoutBraces);

    m_chatSocket = new QUdpSocket(this);
    m_discoverySocket = new QUdpSocket(this);

    connect(m_chatSocket, &QUdpSocket::readyRead, this, &UdpSync::readChatSocket);
    connect(m_discoverySocket, &QUdpSocket::readyRead, this, &UdpSync::readDiscoverySocket);
    connect(m_chatSocket, &QUdpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(QStringLiteral("Ошибка сокета чата: %1").arg(m_chatSocket->errorString()));
    });
    connect(m_discoverySocket, &QUdpSocket::errorOccurred, this,
            [this](QAbstractSocket::SocketError) {
                emit errorOccurred(QStringLiteral("Ошибка сокета обнаружения: %1")
                                       .arg(m_discoverySocket->errorString()));
            });

    // Личный порт уникален у каждого экземпляра и занимается монопольно.
    if (!m_chatSocket->bind(QHostAddress::AnyIPv4, chatPort, QUdpSocket::DontShareAddress)) {
        if (error)
            *error = QStringLiteral("Порт %1 занят или недоступен: %2")
                         .arg(chatPort).arg(m_chatSocket->errorString());
        stop();
        return false;
    }

    // Порт обнаружения общий, поэтому привязка разделяемая.
    if (!m_discoverySocket->bind(QHostAddress::AnyIPv4, kDiscoveryPort,
                                 QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть порт обнаружения %1: %2")
                         .arg(kDiscoveryPort).arg(m_discoverySocket->errorString());
        stop();
        return false;
    }

    m_port = chatPort;
    m_announceTimer = new QTimer(this);
    m_announceTimer->setInterval(kAnnounceIntervalMs);
    connect(m_announceTimer, &QTimer::timeout, this, &UdpSync::periodicAnnounce);
    m_announceTimer->start();

    announce();
    emit logLine(QStringLiteral("[UDP] чат на порту %1, обнаружение на порту %2")
                     .arg(chatPort).arg(kDiscoveryPort));
    return true;
}

void UdpSync::stop()
{
    if (m_announceTimer) {
        m_announceTimer->stop();
        m_announceTimer->deleteLater();
        m_announceTimer = nullptr;
    }
    if (m_chatSocket) {
        m_chatSocket->close();            // порт освобождается
        m_chatSocket->deleteLater();
        m_chatSocket = nullptr;
    }
    if (m_discoverySocket) {
        m_discoverySocket->close();
        m_discoverySocket->deleteLater();
        m_discoverySocket = nullptr;
    }
    if (m_port != 0) {
        m_port = 0;
        emit logLine(QStringLiteral("[UDP] сокеты закрыты"));
    }
}

bool UdpSync::isRunning() const
{
    return m_chatSocket && m_chatSocket->state() == QAbstractSocket::BoundState;
}

void UdpSync::announce()
{
    if (!m_discoverySocket)
        return;

    // Объявление уходит на ОБЩИЙ порт обнаружения, а не на свой личный.
    const QByteArray packet = makePacket(QStringLiteral("HELLO"), m_id, m_name, m_port);
    const auto targets = broadcastTargets();
    for (const QHostAddress &address : targets)
        sendPacket(m_discoverySocket, packet, address, kDiscoveryPort);
}

void UdpSync::periodicAnnounce()
{
    announce();
}

void UdpSync::sendPacket(QUdpSocket *socket, const QByteArray &datagram,
                         const QHostAddress &address, quint16 port)
{
    if (!socket)
        return;
    if (socket->writeDatagram(datagram, address, port) != datagram.size())
        emit errorOccurred(QStringLiteral("Отправка на %1:%2 не выполнена: %3")
                               .arg(address.toString()).arg(port)
                               .arg(socket->errorString()));
}

bool UdpSync::sendMessage(const QHostAddress &address, quint16 port,
                          const QString &text, QString *error)
{
    Q_ASSERT(m_chatSocket != nullptr);
    if (!isRunning()) {
        if (error)
            *error = QStringLiteral("Синхронизация не запущена");
        return false;
    }
    if (address.isNull()) {
        if (error)
            *error = QStringLiteral("Неверный адрес получателя");
        return false;
    }
    if (text.trimmed().isEmpty()) {
        if (error)
            *error = QStringLiteral("Пустое сообщение не отправляется");
        return false;
    }

    // Сообщение идёт на ЛИЧНЫЙ порт получателя через сокет чата.
    const QByteArray packet = makePacket(QStringLiteral("MSG"), m_id, m_name, m_port, text);
    sendPacket(m_chatSocket, packet, address, port);
    return true;
}

void UdpSync::readChatSocket()
{
    readSocket(m_chatSocket);
}

void UdpSync::readDiscoverySocket()
{
    readSocket(m_discoverySocket);
}

void UdpSync::readSocket(QUdpSocket *socket)
{
    if (!socket)
        return;

    while (socket->hasPendingDatagrams()) {
        QByteArray buffer(int(socket->pendingDatagramSize()), Qt::Uninitialized);
        QHostAddress sender;
        quint16 senderPort = 0;

        const qint64 read = socket->readDatagram(buffer.data(), buffer.size(),
                                                 &sender, &senderPort);
        if (read < 0) {
            emit errorOccurred(QStringLiteral("Приём не удался: %1").arg(socket->errorString()));
            continue;
        }
        buffer.resize(int(read));
        handlePacket(buffer, sender, socket == m_discoverySocket);
    }
}

void UdpSync::handlePacket(const QByteArray &datagram, const QHostAddress &sender, bool fromDiscovery)
{
    const QString line = QString::fromUtf8(datagram);
    const QStringList fields = line.split(QLatin1Char('|'));
    if (fields.size() < 4)
        return;

    const QString type = fields.at(0);
    const QString senderId = fields.at(1);
    const QString peerName = fields.at(2);
    const quint16 peerPort = quint16(fields.at(3).toUInt());

    // Главное исправление: собственные пакеты (в том числе широковещательные)
    // не должны превращаться в «соседа» и не должны приходить во входящие.
    if (senderId == m_id)
        return;

    if (type == QLatin1String("HELLO")) {
        emit peerDiscovered(sender, peerPort, peerName);
        if (fromDiscovery && m_discoverySocket) {
            const QByteArray answer = makePacket(QStringLiteral("HELLO_ACK"), m_id, m_name, m_port);
            sendPacket(m_discoverySocket, answer, sender, kDiscoveryPort);
        }
        return;
    }

    if (type == QLatin1String("HELLO_ACK")) {
        emit peerDiscovered(sender, peerPort, peerName);
        return;
    }

    if (type == QLatin1String("MSG")) {
        QString text;
        if (fields.size() > 4) {
            const int fourthSeparator = line.indexOf(QLatin1Char('|'),
                                                     line.indexOf(QLatin1Char('|'),
                                                                  line.indexOf(QLatin1Char('|'))
                                                                  + 1) + 1);
            text = line.mid(fourthSeparator + 1);
        }
        emit messageReceived(peerName, text);
        emit logLine(QStringLiteral("[UDP] сообщение от %1").arg(peerName));
    }
}
