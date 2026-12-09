#pragma once

#include <QString>

// Перехват сообщений Qt и запись их в файл журнала.
class Logger
{
public:
    static bool install();
    static void shutdown();
    static QString logPath();

private:
    static void handler(QtMsgType type, const QMessageLogContext &context,
                        const QString &message);
};
