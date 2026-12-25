#pragma once

#include "TaskTypes.h"
#include <QAbstractListModel>

struct TaskRow {
    QString id;
    QString title;
    QDate due;
    bool completed = false;
    int depth = 0;
};

class TaskModel : public QAbstractListModel {
    Q_OBJECT

public:
    explicit TaskModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setRows(QVector<TaskRow> rows);

private:
    enum { IdRole = Qt::UserRole + 1, TitleRole, DueRole, CompletedRole, DepthRole };
    QVector<TaskRow> rows_;
};
