#include "goalimporter.h"

#include <QDebug>
#include <QFile>
#include <QFileInfo>
#include <QMutexLocker>
#include <QTextStream>
#include <QThread>

GoalImporter::GoalImporter(QObject *parent)
    : QObject(parent)
{
    qDebug() << "[IMPORT] рабочий объект создан в потоке" << QThread::currentThread();
}

QList<ImportedGoal> GoalImporter::results() const
{
    QMutexLocker locker(&m_mutex);
    return m_results;
}

void GoalImporter::cancel()
{
    QMutexLocker locker(&m_mutex);
    m_cancelRequested = true;
    qDebug() << "[IMPORT] запрошена отмена из потока" << QThread::currentThread();
}

void GoalImporter::parse(const QString &path)
{
    qDebug() << "[IMPORT] разбор начат в потоке" << QThread::currentThread() << path;

    {
        QMutexLocker locker(&m_mutex);
        m_results.clear();
        m_cancelRequested = false;
    }

    // --- Отказы до чтения: их причина известна сразу ---
    const QFileInfo info(path);
    if (!info.exists()) {
        emit errorOccurred(QStringLiteral("Файл не найден: %1").arg(path));
        return;
    }
    if (!info.isFile()) {
        emit errorOccurred(QStringLiteral("Указанный путь не является файлом: %1").arg(path));
        return;
    }
    if (!info.isReadable()) {
        emit errorOccurred(QStringLiteral("Нет прав на чтение файла: %1").arg(path));
        return;
    }

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        emit errorOccurred(QStringLiteral("Не удалось открыть файл (%1): %2")
                               .arg(path, file.errorString()));
        return;
    }

    const qint64 total = file.size();
    if (total <= 0) {
        emit errorOccurred(QStringLiteral("Файл пуст: %1").arg(path));
        return;
    }

    QTextStream in(&file);
    in.setEncoding(QStringConverter::Utf8);

    QList<ImportedGoal> local;      // локальный накопитель: мьютекс не на каждой строке
    qint64 readBytes = 0;
    int accepted = 0;
    int skipped = 0;
    int lastPercent = -1;
    int lineNumber = 0;
    bool stop = false;

    while (!in.atEnd()) {
        const QString line = in.readLine();
        readBytes += line.toUtf8().size() + 1;   // приблизительно, для прогресса
        ++lineNumber;

        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#')))
            continue;

        // Формат строки: «название;ГГГГ-ММ-ДД».
        const QStringList fields = trimmed.split(QLatin1Char(';'));
        if (fields.size() != 2) {
            ++skipped;
            continue;
        }

        ImportedGoal goal;
        goal.title = fields.at(0).trimmed();
        goal.deadline = QDate::fromString(fields.at(1).trimmed(), Qt::ISODate);
        if (goal.title.isEmpty() || !goal.deadline.isValid()) {
            ++skipped;
            continue;
        }

        local.append(goal);
        ++accepted;

        // Раз в 512 строк: отдаём накопленное и проверяем отмену.
        if (lineNumber % 512 == 0) {
            {
                QMutexLocker locker(&m_mutex);
                m_results.append(local);
                local.clear();
                stop = m_cancelRequested;
            }
            if (stop) {
                qDebug() << "[IMPORT] отмена на строке" << lineNumber;
                emit finished(accepted, skipped);
                return;
            }
        }

        if (total > 0) {
            const int percent = int(qMin<qint64>(100, readBytes * 100 / total));
            if (percent != lastPercent) {
                lastPercent = percent;
                emit progressChanged(percent);
            }
        }
    }

    if (accepted == 0 && skipped > 0) {
        emit errorOccurred(QStringLiteral(
            "Неверный формат файла: не найдено ни одной строки вида «название;ГГГГ-ММ-ДД»"));
        return;
    }

    {
        QMutexLocker locker(&m_mutex);
        m_results.append(local);
        if (m_cancelRequested) {
            // Отмена пришла в самом конце: частичный результат отдаём как есть.
            qDebug() << "[IMPORT] отмена после чтения";
        }
    }

    emit progressChanged(100);
    qDebug() << "[IMPORT] готово: принято" << accepted << "пропущено" << skipped;
    emit finished(accepted, skipped);
}
