#pragma once

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "goalstorage.h"

// Слой доступа к базе проекта: подключение и путь к файлу.
class GoalDatabase
{
public:
    explicit GoalDatabase(const QString &connectionName = QStringLiteral("goalsdb"));
    ~GoalDatabase();

    bool open(QString *error);

    QSqlDatabase connection() const;
    QString path() const { return m_path; }

    // Каталог данных приложения, одинаковый на Windows и Linux.
    static QString databasePath();

private:
    Q_DISABLE_COPY(GoalDatabase)
    QString m_name;      // имя соединения, а не сам объект базы
    QString m_path;
};
