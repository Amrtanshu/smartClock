#pragma once

#include <QDate>
#include <QString>
#include <QVector>

struct GoogleTaskList {
    QString id;
    QString title;
    int ordinal = 0;
    bool remoteExists = true;
};

struct GoogleTask {
    QString listId;
    QString id;
    QString title;
    QDate due;
    QString parentId;
    QString position;
    QString etag;
    int ordinal = 0;
    bool completed = false;
    bool remoteExists = true;
};

enum class TaskChange { Reopen = 0, Complete = 1, Delete = 2 };

struct TaskOperation {
    qint64 id = 0;
    QString listId;
    QString taskId;
    TaskChange change = TaskChange::Reopen;
    QString baseEtag;
    bool committed = false;
    bool attempted = false;
    QString conflict;
};

struct TaskSnapshot {
    QVector<GoogleTaskList> lists;
    QVector<GoogleTask> tasks;
};

struct TaskState {
    TaskSnapshot remote;
    QVector<TaskOperation> operations;
};
