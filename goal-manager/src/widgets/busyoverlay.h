#pragma once

#include <QWidget>

class QGraphicsOpacityEffect;
class QLabel;
class QParallelAnimationGroup;
class LoadingSpinner;

// Полупрозрачное наложение поверх окна: спиннер и подпись.
// Появление анимируется параллельно: прозрачность слоя и размер спиннера.
class BusyOverlay : public QWidget
{
    Q_OBJECT

public:
    explicit BusyOverlay(QWidget *parent);

    void showBusy(const QString &text);
    void hideBusy();

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void layoutChildren();

    LoadingSpinner *m_spinner = nullptr;
    QLabel *m_label = nullptr;
    QGraphicsOpacityEffect *m_effect = nullptr;
    QParallelAnimationGroup *m_group = nullptr;
};
