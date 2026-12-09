#include "projectio.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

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
