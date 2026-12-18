#pragma once

#include "adddialog.h"

// Заполняет форму текущими значениями редактируемой цели.
class EditDialog final : public AddDialog
{
public:
    EditDialog(const QString &title, const QDate &deadline, QWidget *parent);
};
