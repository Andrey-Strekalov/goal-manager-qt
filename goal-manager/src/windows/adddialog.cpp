#include "adddialog.h"
#include "../core/goalvalidator.h"

#include <QCalendarWidget>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QPushButton>

AddDialog::AddDialog(QWidget *parent)
    : AddDialog({}, QDate::currentDate().addDays(7), false, parent)
{
}

AddDialog::AddDialog(const QString &initialTitle, const QDate &initialDeadline,
                     bool editing, QWidget *parent)
    : QDialog(parent), m_title(new QLineEdit(initialTitle, this)),
      m_deadline(new QDateEdit(initialDeadline, this)), m_editing(editing)
{
    setWindowTitle(editing ? tr("Редактировать цель") : tr("Новая цель"));
    resize(510, 290);
    auto *form = new QFormLayout(this);
    form->setContentsMargins(26, 22, 26, 22);
    form->setVerticalSpacing(12);
    form->setRowWrapPolicy(QFormLayout::WrapAllRows);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    auto *heading = new QLabel(windowTitle(), this);
    heading->setObjectName("dialogTitle");
    form->addRow(heading);
    m_title->setMaxLength(200);
    m_title->setPlaceholderText(tr("Название цели"));
    m_deadline->setCalendarPopup(true);
    if (!editing)
        m_deadline->setMinimumDate(QDate::currentDate());
    m_deadline->calendarWidget()->setMinimumSize(330, 260);
    m_deadline->setDisplayFormat("dd.MM.yyyy");
    form->addRow(tr("Название"), m_title);
    form->addRow(tr("Срок"), m_deadline);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *submit = buttons->button(QDialogButtonBox::Ok);
    submit->setText(editing ? tr("Сохранить") : tr("Создать цель"));
    submit->setObjectName("primaryAction");
    submit->setEnabled(!title().isEmpty());
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
    form->addRow(buttons);
    connect(m_title, &QLineEdit::textChanged, this, [this, submit] { submit->setEnabled(!title().isEmpty()); });
    connect(buttons, &QDialogButtonBox::accepted, this, &AddDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString AddDialog::title() const { return m_title->text().trimmed(); }
QDate AddDialog::deadline() const { return m_deadline->date(); }

void AddDialog::accept()
{
    const auto validation = GoalValidator::validateGoal(title(), deadline(), m_editing);
    if (!validation.first) {
        QMessageBox::warning(this, windowTitle(), validation.second);
        return;
    }
    QDialog::accept();
}

void AddDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    auto *fade = new QPropertyAnimation(this, "windowOpacity", this);
    fade->setDuration(180);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}
