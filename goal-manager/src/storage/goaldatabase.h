#pragma once

#include <QList>
#include <QSqlDatabase>
#include <QString>

#include "goalstorage.h"

// Слой доступа к базе проекта: подключение, схема, массовая вставка.
class GoalDatabase
{
public:
    explicit GoalDatabase(const QString &connectionName = QStringLiteral("goalsdb"),
                          const QString &path = {});
    ~GoalDatabase();

    bool open(QString *error);
    bool ensureSchema(QString *error);

    // Массовая вставка в одной транзакции: либо все строки, либо ни одной.
    bool bulkInsert(const QList<StoredGoal> &goals, QString *error);

    // Замена всего содержимого таблицы одной транзакцией.
    bool replaceAll(const QList<StoredGoal> &goals, QString *error);

    QList<StoredGoal> allGoals(QString *error) const;
    bool insertGoal(const StoredGoal &goal, QString *error);
    bool updateSteps(const QString &title, const QJsonArray &steps, QString *error);
    bool removeGoal(const QString &title, QString *error);
    bool clearGoals(QString *error);

    int goalCount() const;
    QSqlDatabase connection() const;
    QString path() const { return m_path; }

    // Каталог данных приложения, одинаковый на Windows и Linux.
    static QString databasePath();

private:
    Q_DISABLE_COPY(GoalDatabase)
    QString m_name;      // имя соединения, а не сам объект базы
    QString m_path;
};
