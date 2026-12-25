#include "TaskListModel.h"

#include <algorithm>
#include <utility>

TaskListModel::TaskListModel(QObject *parent) : QAbstractListModel(parent) {}

int TaskListModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : rows_.size();
}

QVariant TaskListModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &row = rows_.at(index.row());
    switch (role) {
    case IdRole: return row.id;
    case TitleRole: return row.title;
    case IncompleteRole: return row.incomplete;
    default: return {};
    }
}

QHash<int, QByteArray> TaskListModel::roleNames() const
{
    return {{IdRole, "listId"}, {TitleRole, "listTitle"}, {IncompleteRole, "incompleteCount"}};
}

void TaskListModel::setRows(QVector<TaskListRow> rows)
{
    const bool sameLists = rows.size() == rows_.size() &&
        std::equal(rows.cbegin(), rows.cend(), rows_.cbegin(),
                   [](const TaskListRow &a, const TaskListRow &b) { return a.id == b.id; });
    if (sameLists) {
        for (int i = 0; i < rows.size(); ++i) {
            const auto &next = rows.at(i);
            const auto &previous = rows_.at(i);
            if (next.title != previous.title || next.incomplete != previous.incomplete) {
                rows_[i] = next;
                emit dataChanged(index(i), index(i), {TitleRole, IncompleteRole});
            }
        }
        return;
    }
    beginResetModel();
    rows_ = std::move(rows);
    endResetModel();
}
