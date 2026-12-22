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

namespace {
constexpr int OPEN_FADE_DURATION_MS = 180;
constexpr int DEFAULT_DEADLINE_OFFSET_DAYS = 7;
constexpr int MAX_TITLE_LENGTH_CHARS = 200;
}

AddDialog::AddDialog(QWidget *parent)
    : AddDialog({}, QDate::currentDate().addDays(DEFAULT_DEADLINE_OFFSET_DAYS), false, parent)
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
    m_title->setMaxLength(MAX_TITLE_LENGTH_CHARS);
    m_title->setPlaceholderText(tr("Название цели"));
    m_deadline->setCalendarPopup(true);
    if (!editing)
        m_deadline->setMinimumDate(QDate::currentDate());
    m_deadline->calendarWidget()->setMinimumSize(330, 260);
    m_deadline->setDisplayFormat("dd.MM.yyyy");
    form->addRow(tr("Название"), m_title);
    auto *titleError = new QLabel(this);
    titleError->setObjectName("goalTitleError");
    titleError->setWordWrap(true);
    form->addRow(titleError);
    form->addRow(tr("Срок"), m_deadline);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    auto *submit = buttons->button(QDialogButtonBox::Ok);
    submit->setText(editing ? tr("Сохранить") : tr("Создать цель"));
    submit->setObjectName("primaryAction");
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("Отмена"));
    form->addRow(buttons);
    const auto validateTitle = [this, submit, titleError] {
        const auto validation = GoalValidator::validateGoal(title(), deadline(), m_editing);
        const bool empty = title().isEmpty();
        submit->setEnabled(!empty);
        titleError->setText(empty ? validation.second : QString());
        titleError->setVisible(empty);
    };
    connect(m_title, &QLineEdit::textChanged, this, validateTitle);
    validateTitle();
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
    fade->setDuration(OPEN_FADE_DURATION_MS);
    fade->setStartValue(0.0);
    fade->setEndValue(1.0);
    fade->start(QAbstractAnimation::DeleteWhenStopped);
}
