#include "editdialog.h"

EditDialog::EditDialog(const QString &title, const QDate &deadline, QWidget *parent)
    : AddDialog(title, deadline, true, parent)
{
}
