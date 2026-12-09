#include "logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMutex>
#include <QMutexLocker>
#include <QStandardPaths>

#include <cstdio>

namespace {
QMutex g_mutex;
QFile *g_file = nullptr;

const char *levelName(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return "DEBUG";
    case QtInfoMsg:
        return "INFO";
    case QtWarningMsg:
        return "WARN";
    case QtCriticalMsg:
        return "CRIT";
    case QtFatalMsg:
        return "FATAL";
    }
    return "?";
}
}

QString Logger::logPath()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        return QString();
    return QDir(directory).filePath(QStringLiteral("log.txt"));
}

bool Logger::install()
{
    const QString path = logPath();
    if (path.isEmpty())
        return false;

    QDir().mkpath(QFileInfo(path).absolutePath());
    g_file = new QFile(path);
    if (!g_file->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        delete g_file;
        g_file = nullptr;
        return false;
    }

    qInstallMessageHandler(handler);
    return true;
}

void Logger::shutdown()
{
    qInstallMessageHandler(nullptr);
    QMutexLocker lock(&g_mutex);
    if (g_file) {
        g_file->close();
        delete g_file;
        g_file = nullptr;
    }
}

void Logger::handler(QtMsgType type, const QMessageLogContext &context, const QString &message)
{
    const QString line = QStringLiteral("%1 [%2] %3 (%4:%5)")
        .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz")),
             QString::fromLatin1(levelName(type)),
             message,
             QString::fromLatin1(context.file ? context.file : "?"))
        .arg(context.line);

    {
        QMutexLocker lock(&g_mutex);
        if (g_file && g_file->isOpen()) {
            g_file->write(line.toUtf8());
            g_file->write("\n");
            g_file->flush();
        }
    }

    // Дублируем в консоль: так проще смотреть отладку при запуске из IDE.
    fprintf(stderr, "%s\n", line.toLocal8Bit().constData());
    fflush(stderr);

    if (type == QtFatalMsg)
        abort();
}
