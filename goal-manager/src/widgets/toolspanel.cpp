#include "toolspanel.h"

#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QResizeEvent>
#include <QStackedWidget>
#include <QScrollArea>
#include <QVBoxLayout>

namespace {
constexpr int SLIDE_DURATION_MS = 220;
}

ToolsPanel::ToolsPanel(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_NoSystemBackground);
    setAttribute(Qt::WA_TransparentForMouseEvents, false);
    setFocusPolicy(Qt::StrongFocus);
    hide();

    m_card = new QFrame(this);
    m_card->setObjectName(QStringLiteral("panelCard"));
    m_card->setAttribute(Qt::WA_StyledBackground, true);

    auto *layout = new QVBoxLayout(m_card);
    layout->setContentsMargins(18, 16, 18, 18);
    layout->setSpacing(12);

    auto *header = new QHBoxLayout();
    m_title = new QLabel(m_card);
    m_title->setObjectName(QStringLiteral("panelTitle"));
    auto *closeButton = new QPushButton(QStringLiteral("Закрыть"), m_card);
    closeButton->setObjectName(QStringLiteral("panelClose"));
    closeButton->setCursor(Qt::PointingHandCursor);
    header->addWidget(m_title, 1);
    header->addWidget(closeButton, 0, Qt::AlignTop);
    layout->addLayout(header);

    m_stack = new QStackedWidget(m_card);
    auto *scroll = new QScrollArea(m_card);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    scroll->setWidget(m_stack);
    layout->addWidget(scroll,1);

    connect(closeButton, &QPushButton::clicked, this, &ToolsPanel::closePanel);

    m_animation = new QPropertyAnimation(m_card, "pos", this);
    m_animation->setDuration(SLIDE_DURATION_MS);
    m_animation->setEasingCurve(QEasingCurve::OutCubic);
}

int ToolsPanel::cardWidth() const
{
    return qMin(660, width());
}

void ToolsPanel::addPage(const QString &title, QWidget *page)
{
    page->setParent(m_stack);
    page->setProperty("pageTitle", title);
    m_stack->addWidget(page);
}

void ToolsPanel::openPage(int index)
{
    if (index < 0 || index >= m_stack->count())
        return;

    m_stack->setCurrentIndex(index);
    m_title->setText(m_stack->currentWidget()->property("pageTitle").toString());

    if (!m_open) {
        m_open = true;
        show();
        raise();
        m_card->setGeometry(width(), 0, cardWidth(), height());
    }
    setFocus(Qt::OtherFocusReason);
    slideTo(width() - cardWidth());
}

void ToolsPanel::closePanel()
{
    if (!m_open)
        return;
    m_open = false;
    slideTo(width());
    emit closed();
}

void ToolsPanel::slideTo(int x)
{
    m_animation->stop();
    m_animation->setStartValue(m_card->pos());
    m_animation->setEndValue(QPoint(x, 0));
    if (x >= width()) {
        connect(m_animation, &QPropertyAnimation::finished, this, [this] {
            if (!m_open)
                hide();
        }, Qt::SingleShotConnection);
    }
    m_animation->start();
}

void ToolsPanel::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event)
    QPainter painter(this);
    painter.fillRect(rect(), QColor(15, 23, 42, 90));
}

void ToolsPanel::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int w = cardWidth();
    if (m_open) {
        m_card->setGeometry(width() - w, 0, w, height());
    } else {
        m_card->setGeometry(width(), 0, w, height());
    }
}

void ToolsPanel::mousePressEvent(QMouseEvent *event)
{
    // Клик по затемнению закрывает панель.
    if (!m_card->geometry().contains(event->pos()))
        closePanel();
    QWidget::mousePressEvent(event);
}

void ToolsPanel::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape) {
        closePanel();
        return;
    }
    QWidget::keyPressEvent(event);
}
