#pragma once

#include "../core/goalvalidator.h"
#include "goaldatabase.h"
#include <QDate>
#include <QSqlError>
#include <QSqlTableModel>

// Проверяет изменения перед передачей табличной модели SQLite.
class GoalSqlModel final : public QSqlTableModel
{
    Q_OBJECT
signals:
    void validationFailed(const QString &message);
public:
    using QSqlTableModel::QSqlTableModel;

    void reportInvalidDeadline(const QString &format)
    {
        emit validationFailed(tr("Введите действительную дату в формате %1.").arg(format));
    }

    // OnManualSubmit может записать часть строк до ошибки. Оборачиваем пакет в
    // транзакцию и перечитываем базу после отката, чтобы убрать частичные правки из модели.
    bool saveChanges(QString *error)
    {
        QSqlDatabase db = database();
        if (!db.transaction()) {
            *error = GoalDatabase::writeErrorMessage(db.lastError());
            return false;
        }
        if (submitAll()) {
            if (db.commit())
                return true;
            *error = GoalDatabase::writeErrorMessage(db.lastError());
        } else {
            *error = GoalDatabase::writeErrorMessage(lastError());
        }
        db.rollback();
        select();
        return false;
    }

    // Проверяем значение до записи в буфер, чтобы редактор мог сохранить прежнюю ячейку.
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
                reportInvalidDeadline(tr("ГГГГ-ММ-ДД"));
                return false;
            }
        }
        return QSqlTableModel::setData(index, value, role);
    }
};
