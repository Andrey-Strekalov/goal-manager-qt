#pragma once

#include <QDate>
#include <QDialog>

class QDateEdit;
class QLineEdit;

// Собирает и проверяет данные новой цели.
class AddDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AddDialog(QWidget *parent);
    QString title() const;
    QDate deadline() const;

protected:
    AddDialog(const QString &initialTitle, const QDate &initialDeadline, bool editing, QWidget *parent);
    void showEvent(QShowEvent *event) override;
    void accept() override;

private:
    QLineEdit *m_title;
    QDateEdit *m_deadline;
    bool m_editing;
};
