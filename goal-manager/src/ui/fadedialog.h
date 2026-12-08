#pragma once

#include <QDialog>

// Диалог с плавным появлением и закрытием через свойство окна windowOpacity.
class FadeDialog : public QDialog
{
    Q_OBJECT

public:
    explicit FadeDialog(QWidget *parent = nullptr);

    void showAnimated();
    void fadeOutAndClose();
};
