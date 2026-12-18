#include "goaldatabase.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QJsonDocument>
#include <QSqlRecord>
#include <QVariant>

GoalDatabase::GoalDatabase(const QString &connectionName, const QString &path)
    : m_name(connectionName), m_path(path)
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

    if (m_path.isEmpty())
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

bool GoalDatabase::ensureSchema(QString *error)
{
    QSqlQuery query(connection());

    // Читающий курсор таблицы не должен блокировать commit рабочего потока.
    if (!query.exec("PRAGMA journal_mode=WAL")) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    query.finish();

    const QString createTable = QStringLiteral(
        "CREATE TABLE IF NOT EXISTS goals ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "title TEXT NOT NULL UNIQUE,"
        "deadline TEXT NOT NULL)");

    if (!query.exec(createTable)) {
        if (error)
            *error = QStringLiteral("Не удалось создать таблицу: %1")
                         .arg(query.lastError().text());
        return false;
    }

    if (!connection().record("goals").contains("steps") &&
        !query.exec("ALTER TABLE goals ADD COLUMN steps TEXT NOT NULL DEFAULT '[]'")) {
        if (error) *error = query.lastError().text();
        return false;
    }
    const QString createIndex = QStringLiteral(
        "CREATE INDEX IF NOT EXISTS idx_goals_title ON goals(title)");
    if (!query.exec(createIndex)) {
        if (error)
            *error = QStringLiteral("Не удалось создать индекс: %1")
                         .arg(query.lastError().text());
        return false;
    }
    return true;
}

int GoalDatabase::goalCount() const
{
    QSqlQuery query(connection());
    if (query.exec(QStringLiteral("SELECT COUNT(*) FROM goals")) && query.next())
        return query.value(0).toInt();
    return -1;
}

bool GoalDatabase::insertGoal(const StoredGoal &goal, QString *error)
{
    Q_ASSERT(connection().isValid());
    QSqlQuery query(connection());
    if (!query.prepare(QStringLiteral(
            "INSERT INTO goals (title, deadline, steps) VALUES (?, ?, ?)"))) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    query.bindValue(0, goal.title);
    query.bindValue(1, goal.deadline.toString(Qt::ISODate));
    query.bindValue(2, QString::fromUtf8(QJsonDocument(goal.steps).toJson(QJsonDocument::Compact)));
    if (!query.exec()) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    return true;
}

bool GoalDatabase::updateSteps(const QString &title, const QJsonArray &steps, QString *error)
{
    QSqlQuery query(connection());
    query.prepare("UPDATE goals SET steps=? WHERE title=?");
    query.addBindValue(QString::fromUtf8(QJsonDocument(steps).toJson(QJsonDocument::Compact)));
    query.addBindValue(title);
    if (!query.exec() || query.numRowsAffected() != 1) {
        if (error)
            *error = query.lastError().isValid() ? query.lastError().text() : QStringLiteral("Цель больше не существует.");
        return false;
    }
    return true;
}

bool GoalDatabase::removeGoal(const QString &title, QString *error)
{
    QSqlQuery query(connection());
    if (!query.prepare(QStringLiteral("DELETE FROM goals WHERE title = ?"))) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    query.bindValue(0, title);
    if (!query.exec()) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    return true;
}

bool GoalDatabase::clearGoals(QString *error)
{
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral("DELETE FROM goals"))) {
        if (error)
            *error = query.lastError().text();
        return false;
    }
    return true;
}

QList<StoredGoal> GoalDatabase::allGoals(QString *error) const
{
    QList<StoredGoal> goals;
    QSqlQuery query(connection());
    if (!query.exec(QStringLiteral("SELECT title, deadline, steps FROM goals ORDER BY deadline, title"))) {
        if (error)
            *error = query.lastError().text();
        return goals;
    }

    while (query.next()) {
        StoredGoal goal;
        goal.steps = QJsonDocument::fromJson(query.value(2).toByteArray()).array();
        goal.title = query.value(0).toString();
        goal.deadline = QDate::fromString(query.value(1).toString(), Qt::ISODate);
        if (goal.title.isEmpty() || !goal.deadline.isValid())
            continue;
        goals.append(goal);
    }
    return goals;
}

// Очистка и вставка входят в одну транзакцию: ошибка восстанавливает прежний набор.
bool GoalDatabase::replaceAll(const QList<StoredGoal> &goals, QString *error)
{
    QSqlDatabase db = connection();
    Q_ASSERT(db.isValid());
    if (!db.isOpen()) {
        if (error)
            *error = QStringLiteral("База не открыта");
        return false;
    }
    if (!db.transaction()) {
        if (error)
            *error = QStringLiteral("Не удалось начать транзакцию: %1")
                         .arg(db.lastError().text());
        return false;
    }

    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("DELETE FROM goals"))) {
        const QString message = query.lastError().text();
        db.rollback();
        if (error)
            *error = message;
        return false;
    }
    if (!query.prepare(QStringLiteral("INSERT INTO goals (title, deadline, steps) VALUES (?, ?, ?)"))) {
        const QString message = query.lastError().text();
        db.rollback();
        if (error)
            *error = message;
        return false;
    }
    for (const StoredGoal &goal : goals) {
        query.bindValue(0, goal.title);
        query.bindValue(1, goal.deadline.toString(Qt::ISODate));
        query.bindValue(2, QString::fromUtf8(QJsonDocument(goal.steps).toJson(QJsonDocument::Compact)));
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();
            if (error)
                *error = QStringLiteral("Откат замены: %1").arg(message);
            return false;
        }
    }
    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        if (error)
            *error = QStringLiteral("Не удалось зафиксировать замену: %1").arg(message);
        return false;
    }
    return true;
}

bool GoalDatabase::bulkInsert(const QList<StoredGoal> &goals, QString *error)
{
    QSqlDatabase db = connection();
    Q_ASSERT(db.isValid());
    if (!db.isOpen()) {
        if (error)
            *error = QStringLiteral("База не открыта");
        return false;
    }
    if (!db.transaction()) {
        if (error)
            *error = QStringLiteral("Не удалось начать транзакцию: %1")
                         .arg(db.lastError().text());
        return false;
    }

    QSqlQuery query(db);
    if (!query.prepare(QStringLiteral(
            "INSERT INTO goals (title, deadline, steps) VALUES (?, ?, ?)"))) {
        const QString message = query.lastError().text();
        db.rollback();
        if (error)
            *error = message;
        return false;
    }

    for (const StoredGoal &goal : goals) {
        query.bindValue(0, goal.title);
        query.bindValue(1, goal.deadline.toString(Qt::ISODate));
        query.bindValue(2, QString::fromUtf8(QJsonDocument(goal.steps).toJson(QJsonDocument::Compact)));
        if (!query.exec()) {
            const QString message = query.lastError().text();
            db.rollback();                    // откатываем весь пакет
            if (error)
                *error = QStringLiteral("Откат пакета: %1").arg(message);
            return false;
        }
    }

    if (!db.commit()) {
        const QString message = db.lastError().text();
        db.rollback();
        if (error)
            *error = QStringLiteral("Не удалось зафиксировать транзакцию: %1").arg(message);
        return false;
    }
    return true;
}
