#include "holidayclient.h"

#include <QDebug>
#include <QMap>
#include <QSaveFile>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QUrl>

namespace {
constexpr int TIMEOUT_MS = 10000;

QJsonObject parseHolidays(const QByteArray &body, QString *error)
{
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(body, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("Ответ не разобран как JSON: %1")
                         .arg(parseError.errorString());
        return {};
    }
    if (!document.isArray()) {
        if (error)
            *error = QStringLiteral("Ожидался массив праздников");
        return {};
    }

    const QJsonArray array = document.array();
    if (array.isEmpty()) {
        if (error)
            *error = QStringLiteral("В ответе нет ближайших праздников");
        return {};
    }

    QMap<QDate, QStringList> calendar;
    const auto today = QDate::currentDate();
    for (const auto &value : array) {
        const auto object = value.toObject();
        const auto date = QDate::fromString(object.value("date").toString(), Qt::ISODate);
        const auto name = object.value("localName").toString().trimmed();
        if (!date.isValid() || date < today || name.isEmpty())
            continue;
        auto &names = calendar[date];
        if (!names.contains(name))
            names.append(name);
    }

    QJsonArray items;
    for (auto day = calendar.cbegin(); day != calendar.cend(); ++day)
        items.append(QJsonObject{{"date", day.key().toString(Qt::ISODate)},
                                 {"name", day.value().join(QStringLiteral(" · "))}});

    if (items.isEmpty()) {
        if (error)
            *error = QStringLiteral("В ответе нет пригодных записей о праздниках");
        return {};
    }

    QJsonObject payload;
    payload[QStringLiteral("items")] = items;
    payload[QStringLiteral("fetchedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    return payload;
}
}

HolidayClient::HolidayClient(QObject *parent)
    : QObject(parent)
    , m_manager(new QNetworkAccessManager(this))
{
    connect(m_manager, &QNetworkAccessManager::finished, this, &HolidayClient::onFinished);
}

QString HolidayClient::cachePath()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("holidays-cache.json"));
}

QByteArray HolidayClient::readCacheFile()
{
    QFile file(cachePath());
    if (!file.exists() || !file.open(QIODevice::ReadOnly))
        return {};
    return file.readAll();
}

void HolidayClient::requestHolidays()
{
    if (m_pending) {
        emit logLine(QStringLiteral("[HTTP] предыдущий запрос отменён"));
        m_pending->abort();
    }

    QUrl url(QStringLiteral("https://date.nager.at/api/v3/NextPublicHolidays/RU"));
    QNetworkRequest request(url);
    request.setRawHeader("User-Agent", "GoalManager/1.0 (educational project)");
    request.setRawHeader("Accept", "application/json");
    request.setTransferTimeout(TIMEOUT_MS);

    emit logLine(QStringLiteral("[HTTP] GET %1").arg(url.toString()));
    m_pending = m_manager->get(request);
}

void HolidayClient::onFinished(QNetworkReply *reply)
{
    if (!reply)
        return;
    reply->deleteLater();
    if (m_pending == reply)
        m_pending.clear();

    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = reply->readAll();

    if (reply->error() == QNetworkReply::OperationCanceledError) {
        emit logLine(QStringLiteral("[HTTP] запрос отменён"));
        return;
    }
    if (reply->error() == QNetworkReply::TimeoutError) {
        emit errorOccurred(QStringLiteral("Превышено время ожидания ответа (%1 с)")
                               .arg(TIMEOUT_MS / 1000));
        return;
    }
    if (reply->error() != QNetworkReply::NoError) {
        emit errorOccurred(QStringLiteral("Сеть недоступна: %1").arg(reply->errorString()));
        return;
    }
    if (status != 200) {
        emit errorOccurred(QStringLiteral("Сервис вернул код %1").arg(status));
        return;
    }

    QString problem;
    const QJsonObject payload = parseHolidays(body, &problem);
    if (payload.isEmpty()) {
        emit errorOccurred(problem);
        return;
    }

    saveCache(body);
    emit logLine(QStringLiteral("[HTTP] получено праздников: %1")
                     .arg(payload.value(QStringLiteral("items")).toArray().size()));
    emit dataReceived(payload, false);
}

void HolidayClient::saveCache(const QByteArray &body)
{
    QSaveFile file(cachePath());
    if (!file.open(QIODevice::WriteOnly)) {
        emit logLine(QStringLiteral("[CACHE] не удалось сохранить: %1").arg(file.errorString()));
        return;
    }
    if (file.write(body) != body.size() || !file.commit()) {
        emit logLine(QStringLiteral("[CACHE] не удалось сохранить: %1").arg(file.errorString()));
        return;
    }
    emit logLine(QStringLiteral("[CACHE] ответ сохранён: %1 байт").arg(body.size()));
}

bool HolidayClient::loadCached(QJsonObject *payload, QDateTime *savedAt, QString *error)
{
    const QByteArray body = readCacheFile();
    if (body.isEmpty()) {
        if (error)
            *error = QStringLiteral("Сохранённых данных о праздниках нет");
        return false;
    }

    QString problem;
    QJsonObject parsed = parseHolidays(body, &problem);
    if (parsed.isEmpty()) {
        if (error)
            *error = QStringLiteral("Кэш повреждён: %1").arg(problem);
        return false;
    }

    QFile file(cachePath());
    if (file.open(QIODevice::ReadOnly)) {
        const QDateTime timestamp = file.fileTime(QFileDevice::FileModificationTime);
        parsed["fetchedAt"] = timestamp.toString(Qt::ISODate);
        if (savedAt)
            *savedAt = timestamp;
    }

    if (payload)
        *payload = parsed;
    emit logLine(QStringLiteral("[CACHE] прочитаны сохранённые праздники"));
    return true;
}
