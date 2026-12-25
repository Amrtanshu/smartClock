#include "TaskService.h"
#include "../infrastructure/google/GoogleTasksClient.h"
#include "../infrastructure/storage/TaskRepository.h"

#include <QHash>
#include <QSet>
#include <QTimer>
#include <algorithm>
#include <utility>

namespace {
using TaskKey = QPair<QString, QString>;

struct VisibleTask {
    const GoogleTask *task;
    bool completed;
};

QVector<TaskRow> orderedRows(const QVector<VisibleTask> &visible)
{
    QSet<QString> ids;
    for (const auto &item : visible)
        ids.insert(item.task->id);

    QHash<QString, QVector<int>> children;
    for (int i = 0; i < visible.size(); ++i) {
        const auto *task = visible.at(i).task;
        const auto parent = ids.contains(task->parentId) ? task->parentId : QString();
        children[parent].append(i);
    }
    for (auto &siblings : children) {
        std::stable_sort(siblings.begin(), siblings.end(), [&](int a, int b) {
            const auto &left = visible.at(a).task->position;
            const auto &right = visible.at(b).task->position;
            if (left.isEmpty() != right.isEmpty())
                return !left.isEmpty();
            return left < right;
        });
    }

    QVector<TaskRow> rows;
    QSet<int> visited;
    QVector<QPair<int, int>> stack;
    const auto pushChildren = [&](const QString &parent, int depth) {
        const auto group = children.constFind(parent);
        if (group != children.cend()) {
            for (auto i = group->crbegin(); i != group->crend(); ++i)
                stack.append(qMakePair(*i, depth));
        }
    };
    const auto walk = [&] {
        while (!stack.isEmpty()) {
            const auto [index, depth] = stack.takeLast();
            if (visited.contains(index))
                continue;
            visited.insert(index);
            const auto &item = visible.at(index);
            const auto &task = *item.task;
            rows.append({task.id, task.title, task.due, item.completed, depth});
            pushChildren(task.id, depth + 1);
        }
    };
    pushChildren(QString(), 0);
    walk();
    // Treat malformed cycles as independent roots, while still showing every task once.
    for (int i = 0; i < visible.size(); ++i) {
        if (!visited.contains(i)) {
            stack.append(qMakePair(i, 0));
            walk();
        }
    }
    std::stable_partition(rows.begin(), rows.end(), [](const TaskRow &row) { return !row.completed; });
    return rows;
}
}

TaskService::TaskService(TaskRepository &repository, GoogleTasksClient &client)
    : repository_(repository), client_(client)
{
    connect(&client_, &GoogleTasksClient::fetched, this, [this](const TaskSnapshot &snapshot) {
        work_ = Work::Idle;
        if (!finishLocalWrite(repository_.mergeRemote(snapshot))) {
            syncRequested_ = false;
            return;
        }
        pump();
    });
    connect(&client_, &GoogleTasksClient::applied, this, [this](const GoogleTask &remote, bool confirmedWrite) {
        work_ = Work::Idle;
        if (!finishLocalWrite(repository_.acknowledge(active_, remote, confirmedWrite))) {
            syncRequested_ = false;
            return;
        }
        refreshQueued_ = true;
        pump();
    });
    connect(&client_, &GoogleTasksClient::conflicted, this, [this](const GoogleTask &remote, const QString &message) {
        work_ = Work::Idle;
        if (!finishLocalWrite(repository_.recordConflict(active_, remote, message))) {
            syncRequested_ = false;
            return;
        }
        pump();
    });
    connect(&client_, &GoogleTasksClient::failed, this, [this](const QString &message) {
        error_ = message;
        work_ = Work::Idle;
        syncRequested_ = false;
        refreshQueued_ = false;
        emit changed();
    });
}

void TaskService::start()
{
    if (!reload())
        return;
    // Committed outbox items resume after restart; drafts still require Save or Close.
    syncRequested_ = true;
    QTimer::singleShot(0, this, &TaskService::pump);
}

void TaskService::open()
{
    refresh();
}

bool TaskService::reload()
{
    storageReady_ = repository_.load(state_);
    if (storageReady_)
        updateModels();
    else {
        error_ = QStringLiteral("Task storage is unavailable.");
        emit changed();
    }
    return storageReady_;
}

void TaskService::updateModels()
{
    if (selectedList_.isEmpty() || std::none_of(state_.remote.lists.cbegin(), state_.remote.lists.cend(),
          [this](const GoogleTaskList &list) { return list.id == selectedList_; }))
        selectedList_ = state_.remote.lists.isEmpty() ? QString() : state_.remote.lists.first().id;

    QHash<TaskKey, TaskChange> desired;
    for (const auto &operation : state_.operations)
        desired.insert(qMakePair(operation.listId, operation.taskId), operation.change);

    QVector<VisibleTask> selected;
    QHash<QString, int> incomplete;
    for (const auto &task : state_.remote.tasks) {
        const auto pending = desired.constFind(qMakePair(task.listId, task.id));
        if (pending == desired.cend() && !task.remoteExists)
            continue;
        if (pending != desired.cend() && pending.value() == TaskChange::Delete)
            continue;
        const bool completed = pending == desired.cend() ? task.completed
                                                         : pending.value() == TaskChange::Complete;
        if (!completed)
            ++incomplete[task.listId];
        if (task.listId == selectedList_)
            selected.append({&task, completed});
    }

    QVector<TaskListRow> listRows;
    for (const auto &list : state_.remote.lists) {
        auto title = list.title;
        if (!list.remoteExists)
            title += QStringLiteral(" (removed)");
        listRows.append({list.id, title, incomplete.value(list.id)});
    }
    lists_.setRows(std::move(listRows));
    tasks_.setRows(orderedRows(selected));
    emit changed();
}

QString TaskService::selectedListTitle() const
{
    for (const auto &list : state_.remote.lists) {
        if (list.id == selectedList_)
            return list.title;
    }
    return {};
}

int TaskService::draftCount() const
{
    return int(std::count_if(state_.operations.cbegin(), state_.operations.cend(),
                             [](const TaskOperation &operation) { return !operation.committed; }));
}

QString TaskService::status() const
{
    if (work_ == Work::Refreshing)
        return QStringLiteral("Refreshing…");
    if (work_ == Work::Applying)
        return QStringLiteral("Synchronizing…");
    if (pendingCount() == 0)
        return QStringLiteral("No pending changes");
    if (draftCount() > 0)
        return QStringLiteral("Changes saved locally");
    return QStringLiteral("Sync pending");
}

void TaskService::selectList(const QString &id)
{
    if (selectedList_ != id && std::any_of(state_.remote.lists.cbegin(), state_.remote.lists.cend(),
           [&id](const GoogleTaskList &list) { return list.id == id; })) {
        selectedList_ = id;
        updateModels();
    }
}

void TaskService::setCompleted(const QString &listId, const QString &taskId, bool completed)
{
    finishLocalWrite(repository_.stage(listId, taskId, completed ? TaskChange::Complete : TaskChange::Reopen));
}

void TaskService::deleteTask(const QString &listId, const QString &taskId)
{
    finishLocalWrite(repository_.stage(listId, taskId, TaskChange::Delete));
}

qint64 TaskService::undoId() const
{
    for (auto operation = state_.operations.crbegin(); operation != state_.operations.crend(); ++operation) {
        if (!operation->committed && operation->change == TaskChange::Delete)
            return operation->id;
    }
    return 0;
}

void TaskService::undoDeletion()
{
    const auto id = undoId();
    if (id != 0)
        finishLocalWrite(repository_.undoDeletion(id));
}

bool TaskService::save()
{
    error_.clear();
    if (!finishLocalWrite(repository_.commitDrafts()))
        return false;
    syncRequested_ = true;
    pump();
    return true;
}

void TaskService::refresh()
{
    if (!storageReady_)
        return;
    error_.clear();
    if (work_ != Work::Refreshing)
        refreshQueued_ = true;
    pump();
}

const GoogleTask *TaskService::findTask(const QString &listId, const QString &taskId) const
{
    for (const auto &task : state_.remote.tasks) {
        if (task.listId == listId && task.id == taskId)
            return &task;
    }
    return nullptr;
}

const TaskOperation *TaskService::currentConflict() const
{
    for (const auto &operation : state_.operations) {
        if (!operation.conflict.isEmpty())
            return &operation;
    }
    return nullptr;
}

QString TaskService::conflict() const
{
    const auto *operation = currentConflict();
    if (!operation)
        return {};
    const auto *task = findTask(operation->listId, operation->taskId);
    return task ? operation->conflict + QStringLiteral(" · ") + task->title : operation->conflict;
}

bool TaskService::canKeepLocal() const
{
    const auto *operation = currentConflict();
    const auto *task = operation ? findTask(operation->listId, operation->taskId) : nullptr;
    return task && task->remoteExists && !task->etag.isEmpty();
}

void TaskService::resolveConflict(bool keepLocal)
{
    const auto *operation = currentConflict();
    if (!operation || (keepLocal && !canKeepLocal()))
        return;

    // This choice resolves all local edits to this conflicted task as a single user decision.
    finishLocalWrite(repository_.resolveConflict(*operation, keepLocal));
}

void TaskService::pump()
{
    if (!storageReady_ || busy())
        return;

    if (syncRequested_) {
        QSet<TaskKey> earlier;
        for (const auto &operation : state_.operations) {
            const auto key = qMakePair(operation.listId, operation.taskId);
            if (earlier.contains(key))
                continue;
            earlier.insert(key);
            if (!operation.committed || !operation.conflict.isEmpty())
                continue;
            if (!repository_.markAttempted(operation.id)) {
                finishLocalWrite(false);
                syncRequested_ = false;
                return;
            }
            active_ = operation;
            work_ = Work::Applying;
            client_.apply(active_);
            emit changed();
            return;
        }
        syncRequested_ = false;
    }

    if (refreshQueued_) {
        refreshQueued_ = false;
        work_ = Work::Refreshing;
        client_.fetchAll();
    }
    emit changed();
}

bool TaskService::finishLocalWrite(bool succeeded)
{
    if (!succeeded) {
        error_ = QStringLiteral("Could not apply the local task change. Check storage or resolve the conflict.");
        emit changed();
        return false;
    }
    return reload();
}
