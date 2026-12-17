#pragma once

#include "adddialog.h"

class EditDialog final : public AddDialog
{
public:
    EditDialog(const QString &title, const QDate &deadline, QWidget *parent);
};
