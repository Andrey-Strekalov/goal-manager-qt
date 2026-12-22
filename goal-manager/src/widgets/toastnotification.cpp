#include "toastnotification.h"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QPauseAnimation>
#include <QPropertyAnimation>
#include <QSequentialAnimationGroup>
#include <QVBoxLayout>

namespace {
constexpr int TOAST_TRANSITION_MS = 320;
}

ToastNotification::ToastNotification(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 10, 16, 10);

    m_label = new QLabel(this);
    m_label->setTextFormat(Qt::PlainText);
    m_label->setWordWrap(true);
    layout->addWidget(m_label);

    m_effect = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_effect);
    m_effect->setOpacity(0.0);

    m_group = new QSequentialAnimationGroup(this);
    connect(m_group, &QSequentialAnimationGroup::finished, this, [this] { hide(); });

    hide();
}

void ToastNotification::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#245BC0"));
    painter.drawRoundedRect(rect(), 10, 10);
}

void ToastNotification::showMessage(const QString &text, int holdMs)
{
    if (!parentWidget())
        return;

    m_group->stop();
    m_group->clear();
    m_label->setText(text);
    m_label->setStyleSheet(QStringLiteral("color: white; background: transparent;"));

    adjustSize();
    const int toastWidth = qMin(360, parentWidget()->width() - 40);
    resize(toastWidth, sizeHint().height());

    // Старт за правой границей родителя, финиш — у правого края с отступом.
    const QRect target(parentWidget()->width() - toastWidth - 20, 20, toastWidth, height());
    const QRect offscreen(parentWidget()->width(), 20, toastWidth, height());

    setGeometry(offscreen);
    m_effect->setOpacity(1.0);
    raise();
    show();

    auto *slide = new QPropertyAnimation(this, "geometry", this);
    slide->setDuration(TOAST_TRANSITION_MS);
    slide->setStartValue(offscreen);
    slide->setEndValue(target);
    slide->setEasingCurve(QEasingCurve::OutCubic);

    auto *pause = new QPauseAnimation(holdMs, this);

    auto *fade = new QPropertyAnimation(m_effect, "opacity", this);
    fade->setDuration(TOAST_TRANSITION_MS);
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    fade->setEasingCurve(QEasingCurve::InQuad);

    m_group->addAnimation(slide);
    m_group->addAnimation(pause);
    m_group->addAnimation(fade);
    m_group->start();
}
