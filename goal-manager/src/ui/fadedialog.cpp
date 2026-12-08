#include "fadedialog.h"

#include <QEasingCurve>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QVBoxLayout>

FadeDialog::FadeDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("О приложении"));
    auto *layout = new QVBoxLayout(this);
    auto *label = new QLabel(QStringLiteral(
                                 "Менеджер целей: список целей, таймлайн дедлайнов\n"
                                 "и сохранение в файл.\n\n"
                                 "Диалог появляется и закрывается через анимацию прозрачности."),
                             this);
    label->setWordWrap(true);
    auto *close = new QPushButton(QStringLiteral("Закрыть"), this);
    layout->addWidget(label);
    layout->addWidget(close);
    connect(close, &QPushButton::clicked, this, &FadeDialog::fadeOutAndClose);
}

void FadeDialog::showAnimated()
{
    setWindowOpacity(0.0);
    show();

    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(320);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void FadeDialog::fadeOutAndClose()
{
    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(260);
    animation->setStartValue(windowOpacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    connect(animation, &QPropertyAnimation::finished, this, [this] {
        close();
        setWindowOpacity(1.0);
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}
