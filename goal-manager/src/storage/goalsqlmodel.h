#pragma once

#include <QDate>
#include <QSqlTableModel>

class GoalSqlModel final : public QSqlTableModel
{
public:
    using QSqlTableModel::QSqlTableModel;

    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override
    {
        if (index.isValid() && index.column() == fieldIndex("deadline") && role == Qt::EditRole) {
            const QString text = value.toString();
            const auto deadline = QDate::fromString(text, Qt::ISODate);
            if (!deadline.isValid() || deadline.toString(Qt::ISODate) != text)
                return false;
        }
        return QSqlTableModel::setData(index, value, role);
    }
};
