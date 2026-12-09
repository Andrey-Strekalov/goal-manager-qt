#pragma once

#include <QHostAddress>
#include <QObject>
#include <QString>

class QUdpSocket;
class QTimer;

// Сетевой слой синхронизации: обнаружение соседей и обмен сообщениями по UDP.
// Обнаружение идёт через общий порт, сообщения — на личный порт экземпляра.
class UdpSync : public QObject
{
    Q_OBJECT

public:
    static constexpr quint16 kDiscoveryPort = 45470;

    explicit UdpSync(QObject *parent = nullptr);
    ~UdpSync() override;

    bool start(const QString &name, quint16 chatPort, QString *error);
    void stop();
    bool isRunning() const;
    quint16 port() const { return m_port; }
    QString name() const { return m_name; }
    QString instanceId() const { return m_id; }

    void announce();
    bool sendMessage(const QHostAddress &address, quint16 port, const QString &text,
                     QString *error);

signals:
    void messageReceived(const QString &from, const QString &text);
    void peerDiscovered(const QHostAddress &address, quint16 port, const QString &name);
    void logLine(const QString &line);
    void errorOccurred(const QString &message);

private slots:
    void readChatSocket();
    void readDiscoverySocket();
    void periodicAnnounce();

private:
    void readSocket(QUdpSocket *socket);
    void handlePacket(const QByteArray &datagram, const QHostAddress &sender, bool fromDiscovery);
    void sendPacket(QUdpSocket *socket, const QByteArray &datagram,
                    const QHostAddress &address, quint16 port);

    QUdpSocket *m_chatSocket = nullptr;        // личный порт экземпляра
    QUdpSocket *m_discoverySocket = nullptr;   // общий порт обнаружения
    QTimer *m_announceTimer = nullptr;
    QString m_name;
    QString m_id;                              // отсев собственных пакетов
    quint16 m_port = 0;
};
