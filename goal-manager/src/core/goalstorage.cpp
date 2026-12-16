#include "goalstorage.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr int kFormatVersion = 1;
}

QString GoalStorage::defaultFilePath()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("goals.json"));
}

bool GoalStorage::save(const QList<StoredGoal> &goals, const QString &path, QString *error)
{
    QJsonArray array;
    for (const StoredGoal &goal : goals) {
        QJsonObject object;
        object[QStringLiteral("title")] = goal.title;
        object["steps"] = goal.steps;
        object[QStringLiteral("deadline")] = goal.deadline.toString(Qt::ISODate);
        array.append(object);
    }

    QJsonObject root;
    root[QStringLiteral("formatVersion")] = kFormatVersion;
    root[QStringLiteral("savedAt")] = QDateTime::currentDateTime().toString(Qt::ISODate);
    root[QStringLiteral("goals")] = array;

    // Атомарная запись: при сбое прежний файл остаётся целым.
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть файл для записи: %1")
                         .arg(file.errorString());
        return false;
    }
    const QByteArray bytes = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(bytes) != bytes.size()) {
        if (error)
            *error = QStringLiteral("Запись не завершена: %1").arg(file.errorString());
        return false;
    }
    if (!file.commit()) {
        if (error)
            *error = QStringLiteral("Не удалось сохранить файл (место или права): %1")
                         .arg(file.errorString());
        return false;
    }
    return true;
}

bool GoalStorage::load(const QString &path, QList<StoredGoal> *goals, QString *error)
{
    QFile file(path);
    if (!file.exists()) {
        if (error)
            *error = QStringLiteral("Файл данных не найден: %1").arg(path);
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        if (error)
            *error = QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString());
        return false;
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = QStringLiteral("Повреждённый JSON: %1").arg(parseError.errorString());
        return false;
    }
    if (!document.isObject()) {
        if (error)
            *error = QStringLiteral("Ожидался JSON-объект верхнего уровня");
        return false;
    }

    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("formatVersion")).toInt() != kFormatVersion) {
        if (error)
            *error = QStringLiteral("Неподдерживаемая версия формата");
        return false;
    }

    QList<StoredGoal> loaded;
    int skipped = 0;
    const QJsonValue valueGoals = root.value(QStringLiteral("goals"));
    if (!valueGoals.isArray()) {
        if (error)
            *error = QStringLiteral("В файле отсутствует массив целей");
        return false;
    }
    const QJsonArray array = valueGoals.toArray();
    for (const QJsonValue &value : array) {
        const QJsonObject object = value.toObject();
        StoredGoal goal;
        goal.title = object.value(QStringLiteral("title")).toString().trimmed();
        goal.steps = object.value("steps").toArray();
        goal.deadline = QDate::fromString(
            object.value(QStringLiteral("deadline")).toString(), Qt::ISODate);
        if (goal.title.isEmpty() || !goal.deadline.isValid()) {
            ++skipped;
            continue;
        }
        loaded.append(goal);
    }

    if (loaded.isEmpty() && skipped > 0) {
        if (error)
            *error = QStringLiteral("В файле нет ни одной пригодной записи");
        return false;
    }

    if (goals)
        *goals = loaded;
    if (skipped > 0)
        qWarning() << "Пропущено повреждённых записей:" << skipped;
    return true;
}
