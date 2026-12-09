#pragma once

#include <QHostAddress>
#include <QObject>
#include <QString>

class QUdpSocket;
class QTimer;

// Сетевой слой синхронизации: обнаружение соседей и обмен сообщениями по UDP.
class UdpSync : public QObject
{
    Q_OBJECT

public:
    explicit UdpSync(QObject *parent = nullptr);
    ~UdpSync() override;

    bool start(const QString &name, quint16 port, QString *error);
    void stop();
    bool isRunning() const;
    quint16 port() const { return m_port; }
    QString name() const { return m_name; }

    void announce();
    bool sendMessage(const QHostAddress &address, quint16 port, const QString &text,
                     QString *error);

signals:
    void messageReceived(const QString &from, const QString &text);
    void peerDiscovered(const QHostAddress &address, quint16 port, const QString &name);
    void logLine(const QString &line);
    void errorOccurred(const QString &message);

private slots:
    void readPending();
    void periodicAnnounce();

private:
    void handlePacket(const QByteArray &datagram, const QHostAddress &sender);
    void sendPacket(const QByteArray &datagram, const QHostAddress &address, quint16 port);

    QUdpSocket *m_socket = nullptr;
    QTimer *m_announceTimer = nullptr;
    QString m_name;
    quint16 m_port = 0;
};
