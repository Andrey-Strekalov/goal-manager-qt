#include "udpsync.h"

#include <QAbstractSocket>
#include <QDebug>
#include <QUdpSocket>

namespace {
// Формат простого протокола: "ТИП|имя|порт|текст".
QByteArray makePacket(const QString &type, const QString &name, quint16 port,
                      const QString &text = QString())
{
    QString line = type + QLatin1Char('|') + name + QLatin1Char('|') + QString::number(port);
    if (!text.isEmpty())
        line += QLatin1Char('|') + text;
    return line.toUtf8();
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

bool UdpSync::start(const QString &name, quint16 port, QString *error)
{
    stop();

    m_name = name;
    m_socket = new QUdpSocket(this);
    connect(m_socket, &QUdpSocket::readyRead, this, &UdpSync::readPending);
    connect(m_socket, &QUdpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        emit errorOccurred(QStringLiteral("Ошибка сокета: %1").arg(m_socket->errorString()));
    });

    // Порт занимается монопольно: занятый порт должен дать понятный отказ.
    if (!m_socket->bind(QHostAddress::AnyIPv4, port, QUdpSocket::DontShareAddress)) {
        if (error)
            *error = QStringLiteral("Порт %1 занят или недоступен: %2")
                         .arg(port).arg(m_socket->errorString());
        m_socket->deleteLater();
        m_socket = nullptr;
        return false;
    }

    m_port = port;
    emit logLine(QStringLiteral("[UDP] порт %1 открыт, имя «%2»").arg(port, name));
    return true;
}

void UdpSync::stop()
{
    if (m_socket) {
        m_socket->close();            // порт освобождается, «висящих» сокетов нет
        m_socket->deleteLater();
        m_socket = nullptr;
        emit logLine(QStringLiteral("[UDP] сокет закрыт"));
    }
    m_port = 0;
}

bool UdpSync::isRunning() const
{
    return m_socket && m_socket->state() == QAbstractSocket::BoundState;
}

void UdpSync::sendPacket(const QByteArray &datagram, const QHostAddress &address, quint16 port)
{
    if (!isRunning())
        return;
    if (m_socket->writeDatagram(datagram, address, port) != datagram.size())
        emit errorOccurred(QStringLiteral("Отправка на %1:%2 не выполнена: %3")
                               .arg(address.toString()).arg(port)
                               .arg(m_socket->errorString()));
}

bool UdpSync::sendMessage(const QHostAddress &address, quint16 port,
                          const QString &text, QString *error)
{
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

    const QByteArray packet = makePacket(QStringLiteral("MSG"), m_name, m_port, text);
    sendPacket(packet, address, port);
    return true;
}

void UdpSync::readPending()
{
    if (!m_socket)
        return;

    // Один сигнал может означать несколько накопившихся датаграмм.
    while (m_socket->hasPendingDatagrams()) {
        QByteArray buffer(int(m_socket->pendingDatagramSize()), Qt::Uninitialized);
        QHostAddress sender;
        quint16 senderPort = 0;

        const qint64 read = m_socket->readDatagram(buffer.data(), buffer.size(),
                                                   &sender, &senderPort);
        if (read < 0) {
            emit errorOccurred(QStringLiteral("Приём не удался: %1").arg(m_socket->errorString()));
            continue;
        }
        buffer.resize(int(read));
        handlePacket(buffer, sender);
    }
}

void UdpSync::handlePacket(const QByteArray &datagram, const QHostAddress &sender)
{
    Q_UNUSED(sender)

    const QString line = QString::fromUtf8(datagram);
    const QStringList fields = line.split(QLatin1Char('|'));
    if (fields.size() < 3)
        return;

    const QString type = fields.at(0);
    const QString peerName = fields.at(1);

    if (type == QLatin1String("MSG")) {
        const int secondSeparator = line.indexOf(QLatin1Char('|'), line.indexOf(QLatin1Char('|')) + 1);
        const int thirdSeparator = line.indexOf(QLatin1Char('|'), secondSeparator + 1);
        const QString text = thirdSeparator >= 0 ? line.mid(thirdSeparator + 1) : QString();
        emit messageReceived(peerName, text);
        emit logLine(QStringLiteral("[UDP] сообщение от %1").arg(peerName));
    }
}
