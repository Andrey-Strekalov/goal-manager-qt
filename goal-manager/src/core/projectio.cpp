#include "projectio.h"

#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QJsonObject>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

namespace {
constexpr int kFormatVersion = 1;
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

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        result.error = QStringLiteral("Не удалось открыть файл для записи: %1")
                           .arg(file.errorString());
        return result;
    }

    // Потоковая запись: узлы выводятся по одному, без построения дерева в памяти.
    QXmlStreamWriter writer(&file);
    writer.setAutoFormatting(true);
    writer.writeStartDocument();
    writer.writeStartElement(QStringLiteral("project"));
    writer.writeAttribute(QStringLiteral("version"), QString::number(kFormatVersion));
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

    file.close();
    if (file.error() != QFileDevice::NoError) {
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
    StoredGoal current;
    bool insideGoal = false;

    // Один проход: цель добавляется, когда прочитаны оба поля.
    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isEndElement() && reader.name() == QLatin1String("goal")) {
            if (!current.title.isEmpty() && current.deadline.isValid())
                loaded.append(current);
            insideGoal = false;
            continue;
        }
        if (!reader.isStartElement())
            continue;

        const QString name = reader.name().toString();
        if (name == QLatin1String("goal")) {
            current = StoredGoal();
            insideGoal = true;
        } else if (insideGoal && name == QLatin1String("title")) {
            current.title = reader.readElementText().trimmed();
        } else if (insideGoal && name == "step") {
            const bool done = reader.attributes().value("done") == QLatin1String("1");
            current.steps.append(QJsonObject{{"title", reader.readElementText()}, {"done", done}});
        } else if (insideGoal && name == QLatin1String("deadline")) {
            current.deadline = QDate::fromString(reader.readElementText(), Qt::ISODate);
        }
    }

    if (reader.hasError()) {
        result.error = QStringLiteral("XML повреждён: %1").arg(reader.errorString());
        return result;
    }
    if (loaded.isEmpty()) {
        result.error = QStringLiteral("В файле нет ни одной цели");
        return result;
    }

    if (goals)
        *goals = loaded;
    result.milliseconds = timer.elapsed();
    result.bytes = QFileInfo(path).size();
    result.ok = true;
    return result;
}
