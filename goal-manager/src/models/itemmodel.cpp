#include "itemmodel.h"

#include "../core/goalcalculator.h"
#include <QJsonObject>

int ItemModel::rowCount(const QModelIndex &parent) const
{
    if (!parent.isValid())
        return m_goals.size();
    return parent.internalId() == 0 && parent.column() == 0
        ? m_goals.at(parent.row()).steps.size() : 0;
}

int ItemModel::columnCount(const QModelIndex &) const
{
    return 3;
}

QModelIndex ItemModel::index(int row, int column, const QModelIndex &parent) const
{
    if (!hasIndex(row, column, parent))
        return {};
    // Ноль обозначает цель, для шага храним строку родителя плюс один.
    return createIndex(row, column, parent.isValid() ? quintptr(parent.row() + 1) : quintptr(0));
}

QModelIndex ItemModel::parent(const QModelIndex &child) const
{
    if (!child.isValid() || child.internalId() == 0)
        return {};
    // Восстанавливаем строку цели из идентификатора дочернего индекса.
    return createIndex(int(child.internalId() - 1), 0);
}

Qt::ItemFlags ItemModel::flags(const QModelIndex &index) const
{
    auto result = QAbstractItemModel::flags(index);
    if (index.isValid() && index.internalId() && index.column() == 0)
        result |= Qt::ItemIsUserCheckable;
    return result;
}

bool ItemModel::setData(const QModelIndex &index, const QVariant &value, int role)
{
    if (!index.isValid() || !index.internalId() || index.column() != 0 || role != Qt::CheckStateRole)
        return false;
    // Обработчик применяет отметку синхронно после записи в SQLite. При отказе читается старое значение.
    emit stepToggled(int(index.internalId() - 1), index.row(), value.toInt() == Qt::Checked);
    return data(index, role).toInt() == value.toInt();
}

QVariant ItemModel::data(const QModelIndex &index, int role) const
{
    if (!checkIndex(index, CheckIndexOption::IndexIsValid))
        return {};
    if (index.internalId()) {
        if (index.column() != 0)
            return {};
        const auto step = m_goals.at(index.internalId() - 1).steps.at(index.row()).toObject();
        if (role == Qt::DisplayRole)
            return step.value("title").toString();
        if (role == Qt::CheckStateRole)
            return step.value("done").toBool() ? Qt::Checked : Qt::Unchecked;
        return {};
    }
    const auto &goal = m_goals.at(index.row());
    if (role == DeadlineRole)
        return goal.deadline;
    if (role == StepsRole)
        return goal.steps;
    if (role == Qt::DisplayRole && index.column() == 0)
        return goal.title;

    if (role != Qt::DisplayRole && role != StatusRole
        && (role != Qt::UserRole || index.column() != 2))
        return {};

    qsizetype completed = 0;
    for (const auto &step : goal.steps)
        completed += step.toObject().value("done").toBool();
    const int status = !goal.steps.isEmpty() && completed == goal.steps.size() ? 3 :
                       GoalCalculator::isOverdue(goal.deadline) ? 2 : 1;
    if (role == StatusRole)
        return status;
    const int percent = goal.steps.isEmpty() ? -1 :
        GoalCalculator::calculateProgress(completed, goal.steps.size());
    if (role == Qt::UserRole && index.column() == 2)
        return percent;
    if (role != Qt::DisplayRole)
        return {};
    if (index.column() == 1)
        return goal.deadline.toString("dd.MM.yyyy") + (status == 2 ? tr(" · Просрочено") : QString());
    return percent < 0 ? tr("Нет шагов") : QString::number(percent) + "%";
}

QVariant ItemModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation == Qt::Horizontal && role == Qt::DisplayRole) {
        const QStringList labels{tr("ЦЕЛЬ"), tr("СРОК"), tr("ПРОГРЕСС")};
        return labels.value(section);
    }
    return {};
}

void ItemModel::replaceGoals(QList<StoredGoal> goals)
{
    beginResetModel();
    m_goals = std::move(goals);
    endResetModel();
}

void ItemModel::updateSteps(int row, const QJsonArray &steps)
{
    const auto goal = index(row, 0);
    const int oldCount = m_goals.at(row).steps.size();
    // Добавление сообщает представлению о новых строках, переключение отметки меняет только данные.
    if (steps.size() > oldCount) {
        beginInsertRows(goal, oldCount, steps.size() - 1);
        m_goals[row].steps = steps;
        endInsertRows();
    } else {
        m_goals[row].steps = steps;
        if (!steps.isEmpty())
            emit dataChanged(index(0, 0, goal), index(steps.size() - 1, 0, goal), {Qt::CheckStateRole});
    }
    emit dataChanged(goal, index(row, 2));
}
