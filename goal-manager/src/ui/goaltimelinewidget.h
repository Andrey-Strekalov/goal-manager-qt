#pragma once

#include <QDate>
#include <QWidget>

class QAbstractItemModel;
class QEvent;
class QMouseEvent;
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

    int selectedRow() const { return m_selectedRow; }
    void setSelectedRow(int row);

signals:
    void goalSelected(int row);

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void leaveEvent(QEvent *event) override;

private:
    int rowCount() const;
    QString titleAt(int row) const;
    QDate deadlineAt(int row) const;
    QRect rowRect(int row) const;
    int rowAt(const QPoint &pos) const;

    QDate rangeStart() const;
    QDate rangeEnd() const;
    qreal xForDate(const QRect &plot, const QDate &date) const;
    QColor colorForDeadline(const QDate &deadline) const;

    void refresh();

    QAbstractItemModel *m_model = nullptr;
    int m_selectedRow = -1;
    int m_hoverRow = -1;
    int m_pressedRow = -1;
};
