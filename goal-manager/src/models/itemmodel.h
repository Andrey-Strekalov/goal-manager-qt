#pragma once

#include <QAbstractItemModel>
#include "../storage/goalstorage.h"

// Представляет цели и вложенные шаги в дереве Qt.
class ItemModel final : public QAbstractItemModel
{
    Q_OBJECT

public:
    enum Role { DeadlineRole = Qt::UserRole + 1, StepsRole, StatusRole };
    using QAbstractItemModel::QAbstractItemModel;

    int rowCount(const QModelIndex &parent = {}) const override;
    int columnCount(const QModelIndex &parent = {}) const override;
    QModelIndex index(int row, int column, const QModelIndex &parent = {}) const override;
    QModelIndex parent(const QModelIndex &index) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    bool setData(const QModelIndex &index, const QVariant &value, int role) override;
    QVariant data(const QModelIndex &index, int role) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role) const override;
    void replaceGoals(QList<StoredGoal> goals);
    void updateSteps(int row, const QJsonArray &steps);
    QList<StoredGoal> goals() const { return m_goals; }

signals:
    void stepToggled(int goalRow, int stepRow, bool completed);

private:
    QList<StoredGoal> m_goals;
};
