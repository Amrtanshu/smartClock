#pragma once

#include <QAbstractListModel>
#include <QString>
#include <QVector>

struct TaskListRow {
    QString id;
    QString title;
    int incomplete = 0;
};

class TaskListModel : public QAbstractListModel {
    Q_OBJECT

public:
    explicit TaskListModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setRows(QVector<TaskListRow> rows);

private:
    enum { IdRole = Qt::UserRole + 1, TitleRole, IncompleteRole };
    QVector<TaskListRow> rows_;
};
