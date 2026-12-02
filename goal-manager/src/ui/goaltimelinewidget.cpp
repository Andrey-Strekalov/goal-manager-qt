#include "goaltimelinewidget.h"

#include <QAbstractItemModel>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>

namespace {
constexpr int kSideMargin = 12;     // поля виджета слева и справа
constexpr int kTopMargin = 10;
constexpr int kHeaderHeight = 22;   // строка заголовка
constexpr int kRowHeight = 30;      // высота строки одной цели
constexpr int kBarHeight = 14;      // толщина полосы
constexpr int kLabelWidth = 190;    // ширина колонки с названием цели
constexpr int kBottomMargin = 20;   // место под подписи начала и конца периода
constexpr int kTextGap = 6;
} // namespace

GoalTimelineWidget::GoalTimelineWidget(QWidget *parent)
    : QWidget(parent)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    // Без этого mouseMoveEvent приходит только при зажатой кнопке,
    // а подсветка под курсором требует движения и без нажатия.
    setMouseTracking(true);
    refresh();
}

void GoalTimelineWidget::setModel(QAbstractItemModel *model)
{
    if (m_model == model)
        return;

    if (m_model)
        m_model->disconnect(this);

    m_model = model;
    m_selectedRow = -1;
    m_hoverRow = -1;
    m_pressedRow = -1;

    if (m_model) {
        connect(m_model, &QAbstractItemModel::rowsInserted, this, [this] { refresh(); });
        connect(m_model, &QAbstractItemModel::rowsRemoved, this, [this] { refresh(); });
        connect(m_model, &QAbstractItemModel::modelReset, this, [this] { refresh(); });
        connect(m_model, &QAbstractItemModel::dataChanged, this, [this] { refresh(); });
        connect(m_model, &QAbstractItemModel::layoutChanged, this, [this] { refresh(); });
    }

    refresh();
}

void GoalTimelineWidget::setSelectedRow(int row)
{
    if (row >= rowCount())
        row = -1;
    if (m_selectedRow == row)
        return;

    m_selectedRow = row;
    update();
}

int GoalTimelineWidget::rowCount() const
{
    return m_model ? m_model->rowCount() : 0;
}

QString GoalTimelineWidget::titleAt(int row) const
{
    if (!m_model)
        return {};
    return m_model->index(row, 0).data(Qt::DisplayRole).toString();
}

QDate GoalTimelineWidget::deadlineAt(int row) const
{
    if (!m_model)
        return {};
    return m_model->index(row, 0).data(DeadlineRole).toDate();
}

QRect GoalTimelineWidget::rowRect(int row) const
{
    const int y = kTopMargin + kHeaderHeight + row * kRowHeight;
    return QRect(kSideMargin, y, qMax(0, width() - 2 * kSideMargin), kRowHeight);
}

int GoalTimelineWidget::rowAt(const QPoint &pos) const
{
    if (!rect().contains(pos))
        return -1;

    for (int row = 0; row < rowCount(); ++row) {
        if (rowRect(row).contains(pos))
            return row;
    }
    return -1;
}

QDate GoalTimelineWidget::rangeStart() const
{
    QDate start = QDate::currentDate();
    for (int row = 0; row < rowCount(); ++row) {
        const QDate deadline = deadlineAt(row);
        if (deadline.isValid() && deadline < start)
            start = deadline;
    }
    return start;
}

QDate GoalTimelineWidget::rangeEnd() const
{
    QDate end = QDate::currentDate().addDays(1);
    for (int row = 0; row < rowCount(); ++row) {
        const QDate deadline = deadlineAt(row);
        if (deadline.isValid() && deadline > end)
            end = deadline;
    }
    return end;
}

qreal GoalTimelineWidget::xForDate(const QRect &plot, const QDate &date) const
{
    const QDate start = rangeStart();
    const int span = qMax(1, int(start.daysTo(rangeEnd())));
    const qreal ratio = qBound<qreal>(0.0, qreal(start.daysTo(date)) / span, 1.0);
    return plot.left() + ratio * plot.width();
}

QColor GoalTimelineWidget::colorForDeadline(const QDate &deadline) const
{
    if (!deadline.isValid())
        return QColor("#95a5a6");

    const int daysLeft = QDate::currentDate().daysTo(deadline);
    if (daysLeft < 0)
        return QColor("#e74c3c");   // просрочено
    if (daysLeft <= 3)
        return QColor("#f39c12");   // срок подходит
    return QColor("#3498db");
}

void GoalTimelineWidget::refresh()
{
    if (m_selectedRow >= rowCount())
        m_selectedRow = -1;
    if (m_hoverRow >= rowCount())
        m_hoverRow = -1;
    if (m_pressedRow >= rowCount())
        m_pressedRow = -1;

    // Высота зависит от количества целей: список может расти и сокращаться.
    setMinimumHeight(kTopMargin + kHeaderHeight + qMax(1, rowCount()) * kRowHeight
                     + kBottomMargin);
    update();
}

void GoalTimelineWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(rect(), palette().base());

    QFont headerFont = font();
    headerFont.setBold(true);
    painter.setFont(headerFont);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(QRect(kSideMargin, kTopMargin, qMax(0, width() - 2 * kSideMargin),
                           kHeaderHeight),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("Дедлайны целей"));
    painter.setFont(font());

    if (rowCount() == 0) {
        painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));
        painter.drawText(rect().adjusted(kSideMargin, kHeaderHeight, -kSideMargin, -kBottomMargin),
                         Qt::AlignCenter, QStringLiteral("Список целей пуст"));
        return;
    }

    const QDate start = rangeStart();
    const QDate end = rangeEnd();
    const QRect plot(kSideMargin + kLabelWidth, kTopMargin + kHeaderHeight,
                     qMax(80, width() - 2 * kSideMargin - kLabelWidth),
                     qMax(kRowHeight, rowCount() * kRowHeight));

    // Цвета сетки, дорожек и подсветки выводим из палитры, иначе на тёмной теме
    // полупрозрачный чёрный сливается с фоном и элементы просто не видны.
    const QColor textColor = palette().color(QPalette::WindowText);

    QColor gridColor = textColor;
    gridColor.setAlpha(45);

    QColor trackColor = textColor;
    trackColor.setAlpha(35);

    QColor selectionColor = palette().color(QPalette::Highlight);
    selectionColor.setAlpha(48);

    // Сетка по датам: около четырёх делений на весь период.
    const int span = qMax(1, int(start.daysTo(end)));
    const int step = qMax(1, span / 4);
    painter.setPen(QPen(gridColor, 1, Qt::DashLine));
    for (int day = 0; day <= span; day += step) {
        const qreal x = xForDate(plot, start.addDays(day));
        painter.drawLine(QPointF(x, plot.top()), QPointF(x, plot.bottom()));
    }

    const QFontMetrics metrics(font());
    const qreal todayX = xForDate(plot, QDate::currentDate());

    for (int row = 0; row < rowCount(); ++row) {
        const QRect rowGeometry = rowRect(row);
        const QDate deadline = deadlineAt(row);

        // Подсветка строки, выбранной мышью.
        if (row == m_selectedRow) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(selectionColor);
            painter.drawRoundedRect(rowGeometry.adjusted(0, 2, 0, -2), 6, 6);
        }

        // Название цели в левой колонке.
        const QRect labelRect(rowGeometry.left(), rowGeometry.top(),
                              kLabelWidth - 2 * kTextGap, rowGeometry.height());
        painter.setPen(palette().color(QPalette::WindowText));
        painter.drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter,
                         metrics.elidedText(titleAt(row), Qt::ElideRight, labelRect.width()));

        // Дорожка, по которой движется полоса до дедлайна.
        const int barTop = rowGeometry.top() + (rowGeometry.height() - kBarHeight) / 2;
        const QRect track(plot.left(), barTop, plot.width(), kBarHeight);
        painter.setPen(Qt::NoPen);
        painter.setBrush(trackColor);
        painter.drawRoundedRect(track, 4, 4);

        // Полоса от сегодняшнего дня до дедлайна.
        const qreal from = qBound<qreal>(plot.left(), todayX, plot.right());
        const qreal to = deadline.isValid()
                             ? qBound<qreal>(plot.left(), xForDate(plot, deadline), plot.right())
                             : plot.right();
        const QRectF bar(from, barTop, qMax<qreal>(4.0, to - from), kBarHeight);

        QColor color = colorForDeadline(deadline);
        if (row == m_hoverRow && row != m_selectedRow)
            color = color.lighter(112);
        if (row == m_selectedRow)
            color = color.darker(108);

        painter.setPen(QPen(color.darker(130), row == m_selectedRow ? 2.0 : 1.0));
        painter.setBrush(QBrush(color));
        painter.drawRoundedRect(bar, 4, 4);

        // Дата дедлайна справа от полосы, а если места нет — слева от неё.
        if (deadline.isValid()) {
            const QString dateText = deadline.toString(QStringLiteral("dd.MM.yy"));
            const int textWidth = metrics.horizontalAdvance(dateText) + kTextGap;
            qreal textX = to + kTextGap;
            if (textX + textWidth > plot.right())
                textX = from - textWidth - kTextGap;
            textX = qBound<qreal>(qreal(plot.left()), textX,
                                  qreal(qMax(plot.left(), plot.right() - textWidth)));
            painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));
            painter.drawText(QRectF(textX, rowGeometry.top(), textWidth, rowGeometry.height()),
                             Qt::AlignLeft | Qt::AlignVCenter, dateText);
        }
    }

    // Линия «сегодня» поверх дорожек.
    painter.setPen(QPen(palette().color(QPalette::Highlight), 1.5, Qt::DashLine));
    painter.drawLine(QPointF(todayX, plot.top()), QPointF(todayX, plot.bottom()));

    // Границы периода под дорожкой.
    painter.setPen(palette().color(QPalette::Disabled, QPalette::WindowText));
    painter.drawText(QRect(plot.left(), plot.bottom() + 2, 120, kBottomMargin - 2),
                     Qt::AlignLeft | Qt::AlignVCenter,
                     start.toString(QStringLiteral("dd.MM.yyyy")));
    painter.drawText(QRect(plot.right() - 120, plot.bottom() + 2, 120, kBottomMargin - 2),
                     Qt::AlignRight | Qt::AlignVCenter,
                     end.toString(QStringLiteral("dd.MM.yyyy")));
}

void GoalTimelineWidget::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }

    const int row = rowAt(event->position().toPoint());
    m_pressedRow = row;

    if (row >= 0) {
        setSelectedRow(row);
        emit goalSelected(row);
    }

    QWidget::mousePressEvent(event);
}

void GoalTimelineWidget::mouseMoveEvent(QMouseEvent *event)
{
    const int row = rowAt(event->position().toPoint());

    if (row != m_hoverRow) {
        m_hoverRow = row;
        update();
    }

    // Протяжка с зажатой кнопкой переносит выделение на соседние цели.
    if (m_pressedRow >= 0 && (event->buttons() & Qt::LeftButton) && row >= 0
        && row != m_selectedRow) {
        setSelectedRow(row);
        emit goalSelected(row);
    }

    QWidget::mouseMoveEvent(event);
}

void GoalTimelineWidget::mouseReleaseEvent(QMouseEvent *event)
{
    m_pressedRow = -1;
    QWidget::mouseReleaseEvent(event);
}

void GoalTimelineWidget::leaveEvent(QEvent *event)
{
    if (m_hoverRow != -1) {
        m_hoverRow = -1;
        update();
    }

    QWidget::leaveEvent(event);
}
