#pragma once

#include "../models/TaskListModel.h"
#include "../models/TaskModel.h"
#include <QObject>
#include <QString>

class TaskRepository;
class GoogleTasksClient;

class TaskService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel * lists READ lists CONSTANT)
    Q_PROPERTY(QAbstractItemModel * tasks READ tasks CONSTANT)
    Q_PROPERTY(QString selectedListId READ selectedListId NOTIFY changed)
    Q_PROPERTY(QString selectedListTitle READ selectedListTitle NOTIFY changed)
    Q_PROPERTY(int pendingCount READ pendingCount NOTIFY changed)
    Q_PROPERTY(int draftCount READ draftCount NOTIFY changed)
    Q_PROPERTY(bool undoAvailable READ undoAvailable NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString conflict READ conflict NOTIFY changed)
    Q_PROPERTY(bool canKeepLocal READ canKeepLocal NOTIFY changed)

public:
    TaskService(TaskRepository &repository, GoogleTasksClient &client);

    void start();
    QAbstractItemModel *lists() { return &lists_; }
    QAbstractItemModel *tasks() { return &tasks_; }
    QString selectedListId() const { return selectedList_; }
    QString selectedListTitle() const;
    int pendingCount() const { return state_.operations.size(); }
    int draftCount() const;
    bool undoAvailable() const { return undoId() != 0; }
    bool busy() const { return work_ != Work::Idle; }
    QString status() const;
    QString error() const { return error_; }
    QString conflict() const;
    bool canKeepLocal() const;

    Q_INVOKABLE void open();
    Q_INVOKABLE void selectList(const QString &id);
    Q_INVOKABLE void setCompleted(const QString &listId, const QString &taskId, bool completed);
    Q_INVOKABLE void deleteTask(const QString &listId, const QString &taskId);
    Q_INVOKABLE void undoDeletion();
    Q_INVOKABLE bool save();
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void resolveConflict(bool keepLocal);

signals:
    void changed();

private:
    enum class Work { Idle, Refreshing, Applying };

    bool reload();
    void updateModels();
    void pump();
    bool finishLocalWrite(bool succeeded);
    qint64 undoId() const;
    const TaskOperation *currentConflict() const;
    const GoogleTask *findTask(const QString &listId, const QString &taskId) const;

    TaskRepository &repository_;
    GoogleTasksClient &client_;
    TaskListModel lists_;
    TaskModel tasks_;
    TaskState state_;
    QString selectedList_;
    QString error_;
    Work work_ = Work::Idle;
    TaskOperation active_;
    bool storageReady_ = false;
    bool refreshQueued_ = false;
    bool syncRequested_ = false;
};
