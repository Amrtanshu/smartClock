#pragma once

#include "AlarmTypes.h"
#include <QAbstractListModel>

class AlarmModel : public QAbstractListModel {
    Q_OBJECT
public:
    explicit AlarmModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    void setAlarms(const QVector<Alarm> &alarms);

private:
    enum { IdRole = Qt::UserRole + 1, TimeRole, RecurrenceRole, EnabledRole };
    QVector<Alarm> alarms_;
};
