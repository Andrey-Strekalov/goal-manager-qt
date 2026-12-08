#include "loadingspinner.h"

#include <QPainter>

LoadingSpinner::LoadingSpinner(QWidget *parent)
    : QWidget(parent)
{
    setFixedSize(96, 96);
    setAttribute(Qt::WA_TransparentForMouseEvents);
}

void LoadingSpinner::setAngle(int value)
{
    if (m_angle == value)
        return;
    m_angle = value;
    update();               // без перерисовки свойство менялось бы незаметно
}

void LoadingSpinner::start()
{
    m_running = true;
}

void LoadingSpinner::stop()
{
    m_running = false;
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
