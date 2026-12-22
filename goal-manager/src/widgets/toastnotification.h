#pragma once

#include <QWidget>

class QLabel;
class QGraphicsOpacityEffect;
class QSequentialAnimationGroup;

// Всплывающее уведомление: выезд сбоку, пауза, затухание и скрытие.
class ToastNotification : public QWidget
{
    Q_OBJECT

public:
    explicit ToastNotification(QWidget *parent);

    static constexpr int DEFAULT_HOLD_MS = 1800;
    void showMessage(const QString &text, int holdMs = DEFAULT_HOLD_MS);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QLabel *m_label = nullptr;
    QGraphicsOpacityEffect *m_effect = nullptr;
    QSequentialAnimationGroup *m_group = nullptr;
};
