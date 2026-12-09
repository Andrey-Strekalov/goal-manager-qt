#pragma once

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QString>

class QNetworkAccessManager;
class QNetworkReply;

// HTTP-клиент праздников: запрос к открытому API, разбор JSON и кэш ответа.
class HolidayClient : public QObject
{
    Q_OBJECT

public:
    explicit HolidayClient(QObject *parent = nullptr);

    void requestHolidays();
    bool loadCached(QJsonObject *payload, QDateTime *savedAt, QString *error);

    static QString cachePath();

signals:
    void dataReceived(const QJsonObject &payload, bool fromCache);
    void errorOccurred(const QString &message);
    void logLine(const QString &line);

private slots:
    void onFinished(QNetworkReply *reply);

private:
    void saveCache(const QByteArray &body);
    static QByteArray readCacheFile();

    QNetworkAccessManager *m_manager = nullptr;
    QPointer<QNetworkReply> m_pending;
};
