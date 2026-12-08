#pragma once

#include <QDate>
#include <QList>
#include <QString>

// Одна цель в файле проекта.
struct StoredGoal
{
    QString title;
    QDate deadline;
};

// Сохранение и загрузка списка целей в JSON.
class GoalStorage
{
public:
    // Каталог данных приложения: путь зависит от системы, код не меняется.
    static QString defaultFilePath();

    static bool save(const QList<StoredGoal> &goals, const QString &path, QString *error);
    static bool load(const QString &path, QList<StoredGoal> *goals, QString *error);
};
