#include "fadedialog.h"

#include <QEasingCurve>
#include <QIcon>
#include <QLabel>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
constexpr int OPEN_FADE_DURATION_MS = 320;
constexpr int CLOSE_FADE_DURATION_MS = 260;
}

FadeDialog::FadeDialog(QWidget *parent)
    : QDialog(parent)
{
    setObjectName("aboutDialog");
    setWindowTitle(tr("О программе"));
    resize(520, 345);
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(26, 22, 26, 22);
    layout->setSpacing(10);
    auto *logo = new QLabel(this);
    logo->setPixmap(QIcon(QStringLiteral(":/app/goal-manager.png")).pixmap(64));
    auto *title = new QLabel(tr("Менеджер целей"), this);
    title->setObjectName("dialogTitle");
    auto *version = new QLabel(tr("Версия %1 · Qt %2")
                                  .arg(QStringLiteral(GOAL_MANAGER_VERSION), QString::fromLatin1(qVersion())), this);
    auto *description = new QLabel(tr("Настольное приложение для планирования целей, "
                                      "отметки шагов и контроля сроков. Данные хранятся на этом компьютере."), this);
    description->setWordWrap(true);
    auto *author = new QLabel(tr("Автор — Андрей Стрекалов"), this);
    auto *link = new QLabel(tr("<a href='https://github.com/Andrey-Strekalov/goal-manager-qt'>Репозиторий и документация</a>"), this);
    link->setOpenExternalLinks(true);
    link->setTextInteractionFlags(Qt::TextBrowserInteraction);
    auto *close = new QPushButton(tr("Закрыть"), this);
    layout->addWidget(logo);
    layout->addWidget(title);
    layout->addWidget(version);
    layout->addWidget(description);
    layout->addWidget(author);
    layout->addWidget(link);
    layout->addStretch();
    layout->addWidget(close, 0, Qt::AlignRight);
    connect(close, &QPushButton::clicked, this, &FadeDialog::fadeOutAndClose);
}

void FadeDialog::showAnimated()
{
    setWindowOpacity(0.0);
    show();

    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(OPEN_FADE_DURATION_MS);
    animation->setStartValue(0.0);
    animation->setEndValue(1.0);
    animation->setEasingCurve(QEasingCurve::InOutQuad);
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}

void FadeDialog::fadeOutAndClose()
{
    auto *animation = new QPropertyAnimation(this, "windowOpacity", this);
    animation->setDuration(CLOSE_FADE_DURATION_MS);
    animation->setStartValue(windowOpacity());
    animation->setEndValue(0.0);
    animation->setEasingCurve(QEasingCurve::OutQuad);
    connect(animation, &QPropertyAnimation::finished, this, [this] {
        close();
        setWindowOpacity(1.0);
    });
    animation->start(QAbstractAnimation::DeleteWhenStopped);
}
