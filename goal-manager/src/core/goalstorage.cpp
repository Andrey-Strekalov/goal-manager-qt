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
    const QJsonValue valueGoals = root.value(QStringLiteral("goals"));
    if (!valueGoals.isArray()) {
        if (error)
            *error = QStringLiteral("В файле отсутствует массив целей");
        return false;
    }
    const QJsonArray array = valueGoals.toArray();
    qsizetype goalNumber = 0;
    for (const QJsonValue &value : array) {
        ++goalNumber;
        const QJsonObject object = value.toObject();
        StoredGoal goal;
        goal.title = object.value(QStringLiteral("title")).toString().trimmed();
        goal.deadline = QDate::fromString(
            object.value(QStringLiteral("deadline")).toString(), Qt::ISODate);
        const QJsonValue steps = object.value(QStringLiteral("steps"));
        // В ранних файлах формата 1 поля steps не было.
        if (!value.isObject() || goal.title.isEmpty() || !goal.deadline.isValid()
            || (!steps.isUndefined() && !steps.isArray())) {
            if (error)
                *error = QStringLiteral("Некорректная цель №%1").arg(goalNumber);
            return false;
        }
        goal.steps = steps.toArray();
        qsizetype stepNumber = 0;
        for (const QJsonValue &step : goal.steps) {
            ++stepNumber;
            const QJsonObject item = step.toObject();
            if (!step.isObject() || item.value(QStringLiteral("title")).toString().trimmed().isEmpty()
                || !item.value(QStringLiteral("done")).isBool()) {
                if (error)
                    *error = QStringLiteral("Некорректный шаг №%1 в цели №%2")
                                 .arg(stepNumber).arg(goalNumber);
                return false;
            }
        }
        loaded.append(goal);
    }

    if (goals)
        *goals = loaded;
    return true;
}
