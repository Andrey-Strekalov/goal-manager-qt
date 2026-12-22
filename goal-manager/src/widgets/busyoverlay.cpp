#include "busyoverlay.h"

#include "loadingspinner.h"

#include <QEasingCurve>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QResizeEvent>

namespace {
constexpr int BUSY_FADE_IN_MS = 220;
constexpr int BUSY_GROW_MS = 260;
constexpr int BUSY_FADE_OUT_MS = 180;
}

BusyOverlay::BusyOverlay(QWidget *parent)
    : QWidget(parent)
{
    setAttribute(Qt::WA_TransparentForMouseEvents);

    m_effect = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(m_effect);
    m_effect->setOpacity(0.0);

    m_spinner = new LoadingSpinner(this);
    m_label = new QLabel(this);
    m_label->setAlignment(Qt::AlignCenter);

    m_group = new QParallelAnimationGroup(this);
    hide();
}

void BusyOverlay::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QColor veil = palette().color(QPalette::Window);
    veil.setAlpha(200);
    painter.fillRect(rect(), veil);
}

void BusyOverlay::layoutChildren()
{
    const QSize spinnerSize = m_spinner->size();
    m_spinner->move((width() - spinnerSize.width()) / 2,
                    (height() - spinnerSize.height()) / 2 - 16);

    m_label->setGeometry(0, (height() + spinnerSize.height()) / 2, width(), 32);
}

void BusyOverlay::showBusy(const QString &text)
{
    m_label->setText(text);
    layoutChildren();

    m_group->clear();

    auto *fade = new QPropertyAnimation(m_effect, "opacity", this);
    fade->setDuration(BUSY_FADE_IN_MS);
    fade->setStartValue(m_effect->opacity());
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutCubic);

    // Вторая анимация той же группы: спиннер подрастает, пока слои проявляется.
    const QSize finalSize = m_spinner->size();
    auto *grow = new QPropertyAnimation(m_spinner, "size", this);
    grow->setDuration(BUSY_GROW_MS);
    grow->setStartValue(QSize(finalSize.width() / 2, finalSize.height() / 2));
    grow->setEndValue(finalSize);
    grow->setEasingCurve(QEasingCurve::OutBack);

    m_group->addAnimation(fade);
    m_group->addAnimation(grow);

    raise();
    show();
    layoutChildren();
    m_spinner->start();
    m_group->start();
}

void BusyOverlay::hideBusy()
{
    m_group->clear();
    m_spinner->stop();

    auto *fade = new QPropertyAnimation(m_effect, "opacity", this);
    fade->setDuration(BUSY_FADE_OUT_MS);
    fade->setStartValue(m_effect->opacity());
    fade->setEndValue(0.0);
    fade->setEasingCurve(QEasingCurve::InCubic);
    connect(fade, &QPropertyAnimation::finished, this, [this] { hide(); });
    m_group->addAnimation(fade);
    m_group->start();
}
