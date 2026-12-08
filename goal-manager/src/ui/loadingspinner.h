#pragma once

#include <QWidget>

// Индикатор загрузки: вращающиеся точки вокруг центра.
class LoadingSpinner : public QWidget
{
    Q_OBJECT

public:
    explicit LoadingSpinner(QWidget *parent = nullptr);

    int angle() const { return m_angle; }
    void setAngle(int value);

    void start();
    void stop();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_angle = 0;
    bool m_running = false;
};
