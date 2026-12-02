#pragma once

#include <QDate>
#include <QWidget>

class QAbstractItemModel;
class QPaintEvent;

// Таймлайн целей: показывает, сколько времени осталось до дедлайна каждой цели.
class GoalTimelineWidget : public QWidget
{
    Q_OBJECT

public:
    // Роль, в которой модель хранит дедлайн цели (QDate).
    static constexpr int DeadlineRole = Qt::UserRole + 1;

    explicit GoalTimelineWidget(QWidget *parent = nullptr);

    void setModel(QAbstractItemModel *model);
    QAbstractItemModel *model() const { return m_model; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int rowCount() const;
    QString titleAt(int row) const;
    QDate deadlineAt(int row) const;

    QDate rangeStart() const;
    QDate rangeEnd() const;
    qreal xForDate(const QRect &plot, const QDate &date) const;
    QColor colorForDeadline(const QDate &deadline) const;

    void refresh();

    QAbstractItemModel *m_model = nullptr;
};
