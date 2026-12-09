#pragma once

#include <QList>
#include <QString>

#include "goalstorage.h"

// Сведения о выполненной операции обмена: объём и время.
struct IoResult
{
    bool ok = false;
    qint64 bytes = 0;
    qint64 milliseconds = 0;
    QString error;
};

// Экспорт и импорт проекта в JSON и XML с измерением размеров и времени.
class ProjectIO
{
public:
    static IoResult exportJson(const QList<StoredGoal> &goals, const QString &path);
    static IoResult importJson(const QString &path, QList<StoredGoal> *goals);

    static IoResult exportXml(const QList<StoredGoal> &goals, const QString &path);
    static IoResult importXml(const QString &path, QList<StoredGoal> *goals);

    static QString defaultDirectory();
};
