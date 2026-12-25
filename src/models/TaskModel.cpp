#include "TaskModel.h"

#include <QLocale>
#include <utility>

TaskModel::TaskModel(QObject *parent) : QAbstractListModel(parent) {}

int TaskModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : rows_.size();
}

QVariant TaskModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rows_.size())
        return {};
    const auto &row = rows_.at(index.row());
    switch (role) {
    case IdRole: return row.id;
    case TitleRole: return row.title;
    case DueRole: return row.due.isValid() ? QLocale::c().toString(row.due, "d MMM yyyy") : QString();
    case CompletedRole: return row.completed;
    case DepthRole: return row.depth;
    default: return {};
    }
}

QHash<int, QByteArray> TaskModel::roleNames() const
{
    return {{IdRole, "taskId"}, {TitleRole, "taskTitle"}, {DueRole, "dueText"},
            {CompletedRole, "isComplete"}, {DepthRole, "taskDepth"}};
}

void TaskModel::setRows(QVector<TaskRow> rows)
{
    beginResetModel();
    rows_ = std::move(rows);
    endResetModel();
}
