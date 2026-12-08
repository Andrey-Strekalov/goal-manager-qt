#pragma once

#include <QWidget>

class QPropertyAnimation;

// Индикатор загрузки: вращающиеся точки, угол поворота — анимируемое свойство.
class LoadingSpinner : public QWidget
{
    Q_OBJECT
    Q_PROPERTY(int angle READ angle WRITE setAngle NOTIFY angleChanged)

public:
    explicit LoadingSpinner(QWidget *parent = nullptr);

    int angle() const { return m_angle; }
    void setAngle(int value);

    void start();
    void stop();
    bool isSpinning() const;

signals:
    void angleChanged(int angle);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
    QPropertyAnimation *m_animation = nullptr;
};
