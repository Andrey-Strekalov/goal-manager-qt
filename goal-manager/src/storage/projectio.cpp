#include "projectio.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QJsonObject>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace {
constexpr int FORMAT_VERSION = 1;
}

QString ProjectIO::defaultDirectory()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (directory.isEmpty())
        return QDir::homePath();
    return directory;
}

IoResult ProjectIO::exportJson(const QList<StoredGoal> &goals, const QString &path)
{
    IoResult result;
    QElapsedTimer timer;
    timer.start();

    QString problem;
    if (!GoalStorage::save(goals, path, &problem)) {
        result.error = problem;
        return result;
    }

    result.milliseconds = timer.elapsed();
    result.bytes = QFileInfo(path).size();
    result.ok = true;
    return result;
}

IoResult ProjectIO::importJson(const QString &path, QList<StoredGoal> *goals)
{
    IoResult result;
    QElapsedTimer timer;
    timer.start();

    if (!QFileInfo::exists(path)) {
        result.error = QStringLiteral("Файл не найден: %1").arg(path);
        return result;
    }

    QString problem;
    if (!GoalStorage::load(path, goals, &problem)) {
        result.error = problem;
        return result;
    }

    result.milliseconds = timer.elapsed();
    result.bytes = QFileInfo(path).size();
    result.ok = true;
    return result;
}

IoResult ProjectIO::exportXml(const QList<StoredGoal> &goals, const QString &path)
{
    IoResult result;
    QElapsedTimer timer;
    timer.start();

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        result.error = QStringLiteral("Не удалось открыть файл для записи: %1")
                           .arg(file.errorString());
        return result;
    }

    // Потоковая запись: узлы выводятся по одному, без построения дерева в памяти.
    QXmlStreamWriter writer(&file);
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
    writer.writeStartElement(QStringLiteral("project"));
    writer.writeAttribute(QStringLiteral("version"), QString::number(FORMAT_VERSION));
    writer.writeAttribute(QStringLiteral("savedAt"),
                          QDateTime::currentDateTime().toString(Qt::ISODate));
    writer.writeStartElement(QStringLiteral("goals"));
    for (const StoredGoal &goal : goals) {
        writer.writeStartElement(QStringLiteral("goal"));
        writer.writeTextElement(QStringLiteral("title"), goal.title);
        writer.writeTextElement(QStringLiteral("deadline"), goal.deadline.toString(Qt::ISODate));
        for (const auto &step : goal.steps) {
            writer.writeStartElement("step");
            writer.writeAttribute("done", step.toObject()["done"].toBool() ? "1" : "0");
            writer.writeCharacters(step.toObject()["title"].toString());
            writer.writeEndElement();
        }
        writer.writeEndElement();
    }
    writer.writeEndElement();
    writer.writeEndElement();
    writer.writeEndDocument();

    if (writer.hasError() || !file.commit()) {
        result.error = QStringLiteral("Запись не завершена: %1").arg(file.errorString());
        return result;
    }

    result.milliseconds = timer.elapsed();
    result.bytes = QFileInfo(path).size();
    result.ok = true;
    return result;
}

IoResult ProjectIO::importXml(const QString &path, QList<StoredGoal> *goals)
{
    IoResult result;
    QElapsedTimer timer;
    timer.start();

    QFile file(path);
    if (!file.exists()) {
        result.error = QStringLiteral("Файл не найден: %1").arg(path);
        return result;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        result.error = QStringLiteral("Не удалось открыть файл: %1").arg(file.errorString());
        return result;
    }

    QList<StoredGoal> loaded;
    QXmlStreamReader reader(&file);
    if (!reader.readNextStartElement() || reader.name() != QLatin1String("project")
        || reader.attributes().value(QLatin1String("version")) != QLatin1String("1")) {
        result.error = QStringLiteral("Неподдерживаемый формат XML проекта");
        return result;
    }
    if (!reader.readNextStartElement() || reader.name() != QLatin1String("goals")) {
        result.error = QStringLiteral("В XML отсутствует список целей");
        return result;
    }

    while (reader.readNextStartElement()) {
        if (reader.name() != QLatin1String("goal")) {
            reader.raiseError(QStringLiteral("Ожидался элемент goal"));
            break;
        }
        StoredGoal current;
        while (reader.readNextStartElement()) {
            if (reader.name() == QLatin1String("title")) {
                current.title = reader.readElementText().trimmed();
            } else if (reader.name() == QLatin1String("step")) {
                const auto done = reader.attributes().value(QLatin1String("done"));
                if (done != QLatin1String("0") && done != QLatin1String("1")) {
                    reader.raiseError(QStringLiteral("Некорректный статус шага"));
                    break;
                }
                const bool completed = done == QLatin1String("1");
                const QString title = reader.readElementText();
                if (title.trimmed().isEmpty()) {
                    reader.raiseError(QStringLiteral("Шаг без названия"));
                    break;
                }
                current.steps.append(QJsonObject{{"title", title}, {"done", completed}});
            } else if (reader.name() == QLatin1String("deadline")) {
                current.deadline = QDate::fromString(reader.readElementText(), Qt::ISODate);
            } else {
                reader.skipCurrentElement();
            }
        }
        if (current.title.isEmpty() || !current.deadline.isValid()) {
            reader.raiseError(QStringLiteral("Цель без названия или с некорректной датой"));
            break;
        }
        loaded.append(current);
    }

    if (!reader.hasError() && reader.readNextStartElement())
        reader.raiseError(QStringLiteral("Неожиданный элемент после списка целей"));
    while (!reader.atEnd())
        reader.readNext();
    if (reader.hasError()) {
        result.error = QStringLiteral("XML повреждён: %1").arg(reader.errorString());
        return result;
    }

    if (goals)
        *goals = loaded;
    result.milliseconds = timer.elapsed();
    result.bytes = QFileInfo(path).size();
    result.ok = true;
    return result;
}
