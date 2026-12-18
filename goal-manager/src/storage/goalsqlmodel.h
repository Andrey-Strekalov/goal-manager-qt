#pragma once

#include "../core/goalvalidator.h"
#include <QDate>
#include <QSqlTableModel>

// Проверяет изменения перед передачей табличной модели SQLite.
class GoalSqlModel final : public QSqlTableModel
{
    Q_OBJECT
signals:
    void validationFailed(const QString &message);
public:
    using QSqlTableModel::QSqlTableModel;

    bool setData(const QModelIndex &index, const QVariant &value, int role = Qt::EditRole) override
    {
        if (index.isValid() && index.column() == fieldIndex("title") && role == Qt::EditRole) {
            const QString title = value.toString().trimmed();
            const auto checked = GoalValidator::validateGoal(title,
                index.siblingAtColumn(fieldIndex("deadline")).data(Qt::EditRole).toDate(), true);
            if (!checked.first) {
                emit validationFailed(checked.second);
                return false;
            }
            return QSqlTableModel::setData(index, title, role);
        }
        if (index.isValid() && index.column() == fieldIndex("deadline") && role == Qt::EditRole) {
            const QString text = value.toString();
            const auto deadline = QDate::fromString(text, Qt::ISODate);
            if (!deadline.isValid() || deadline.toString(Qt::ISODate) != text) {
                emit validationFailed(tr("Введите действительную дату в формате ГГГГ-ММ-ДД."));
                return false;
            }
        }
        return QSqlTableModel::setData(index, value, role);
    }
};
