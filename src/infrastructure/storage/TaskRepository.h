#pragma once

#include "../../models/TaskTypes.h"

class Database;

class TaskRepository {
public:
    explicit TaskRepository(Database &database);

    bool load(TaskState &state) const;
    bool mergeRemote(const TaskSnapshot &snapshot);
    bool stage(const QString &listId, const QString &taskId, TaskChange change);
    bool undoDeletion(qint64 id);
    bool commitDrafts();
    bool markAttempted(qint64 id);
    bool acknowledge(const TaskOperation &operation, const GoogleTask &remote, bool confirmedWrite);
    bool recordConflict(const TaskOperation &operation, const GoogleTask &remote, const QString &message);
    bool resolveConflict(const TaskOperation &operation, bool keepLocal);

private:
    Database &database_;
};
