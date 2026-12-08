#include "goaldatabase.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

GoalDatabase::GoalDatabase(const QString &connectionName)
    : m_name(connectionName)
{
}

GoalDatabase::~GoalDatabase()
{
    {
        QSqlDatabase db = QSqlDatabase::database(m_name, false);
        if (db.isOpen())
            db.close();
    }   // локальная копия уничтожена, ссылка на соединение освобождена
    QSqlDatabase::removeDatabase(m_name);
    qDebug() << "[DB] соединение закрыто и удалено:" << m_name;
}

QString GoalDatabase::databasePath()
{
    const QString directory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(directory);
    return QDir(directory).filePath(QStringLiteral("goals.db"));
}

QSqlDatabase GoalDatabase::connection() const
{
    return QSqlDatabase::database(m_name);
}

bool GoalDatabase::open(QString *error)
{
    if (!QSqlDatabase::isDriverAvailable(QStringLiteral("QSQLITE"))) {
        if (error)
            *error = QStringLiteral("Драйвер QSQLITE недоступен. Доступные: %1")
                         .arg(QSqlDatabase::drivers().join(QStringLiteral(", ")));
        return false;
    }

    m_path = databasePath();
    const QString directory = QFileInfo(m_path).absolutePath();
    if (!QDir().mkpath(directory)) {
        if (error)
            *error = QStringLiteral("Не удалось создать каталог данных: %1").arg(directory);
        return false;
    }

    QSqlDatabase db = QSqlDatabase::contains(m_name)
        ? QSqlDatabase::database(m_name)
        : QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_name);
    db.setDatabaseName(m_path);

    if (!db.open()) {
        if (error)
            *error = QStringLiteral("Не удалось открыть базу: %1").arg(db.lastError().text());
        return false;
    }

    qDebug() << "[DB] база открыта:" << m_path;
    return true;
}
