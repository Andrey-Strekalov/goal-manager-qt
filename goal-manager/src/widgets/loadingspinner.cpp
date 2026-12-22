#include "loadingspinner.h"

#include <QPainter>
#include <QPropertyAnimation>

namespace {
constexpr int SPIN_PERIOD_MS = 1100;
}

LoadingSpinner::LoadingSpinner(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(96, 96);
    setAttribute(Qt::WA_TransparentForMouseEvents);

    // Бесконечное равномерное вращение: анимируется собственное свойство angle.
    m_animation = new QPropertyAnimation(this, "angle", this);
    m_animation->setStartValue(0);
    m_animation->setEndValue(360);
    m_animation->setDuration(SPIN_PERIOD_MS);
    m_animation->setLoopCount(-1);
}

void LoadingSpinner::setAngle(int value)
{
    if (m_angle == value)
        return;
    m_angle = value;
    update();               // без перерисовки свойство менялось бы незаметно
    emit angleChanged(m_angle);
}

void LoadingSpinner::start()
{
    if (m_animation->state() != QAbstractAnimation::Running)
        m_animation->start();
}

void LoadingSpinner::stop()
{
    m_animation->stop();
}

bool LoadingSpinner::isSpinning() const
{
    return m_animation->state() == QAbstractAnimation::Running;
}

void LoadingSpinner::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.save();
    painter.translate(rect().center());
    painter.rotate(m_angle);

    const int radius = 32;
    const int dot = 9;
    for (int i = 0; i < 12; ++i) {
        painter.save();
        painter.rotate(i * 30);
        QColor color = palette().color(QPalette::Highlight);
        color.setAlpha(40 + (215 * i) / 11);
        painter.setPen(Qt::NoPen);
        painter.setBrush(color);
        painter.drawEllipse(QRect(-dot / 2, -radius - dot / 2, dot, dot));
        painter.restore();
    }

    painter.restore();
}
