#pragma once

#include <QDate>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QString>

// Одна цель, прочитанная из файла импорта.
struct ImportedGoal
{
    QString title;
    QDate deadline;
};

// Рабочий объект: разбирает большой файл в отдельном потоке.
// Наследуется от QObject, а не от QThread, и переносится через moveToThread.
class GoalImporter : public QObject
{
    Q_OBJECT

public:
    explicit GoalImporter(QObject *parent = nullptr);

    // Потокобезопасный снимок накопленных целей.
    QList<ImportedGoal> results() const;

    // Сброс перед постановкой нового разбора в очередь рабочего потока.
    void prepare();
    // Потокобезопасная просьба остановиться: вызывается из потока интерфейса.
    void cancel();

public slots:
    void parse(const QString &path);

signals:
    void progressChanged(int percent);
    void finished(int accepted, int skipped);
    void errorOccurred(const QString &message);

private:
    mutable QMutex m_mutex;             // защищает результаты и флаг отмены
    QList<ImportedGoal> m_results;
    bool m_cancelRequested = false;
};
