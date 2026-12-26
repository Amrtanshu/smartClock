#include "AlarmModel.h"
#include "../services/AlarmSchedule.h"

AlarmModel::AlarmModel(QObject *parent) : QAbstractListModel(parent) {}

int AlarmModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : alarms_.size();
}

QVariant AlarmModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= alarms_.size())
        return {};
    const auto &alarm = alarms_.at(index.row());
    switch (role) {
    case IdRole: return alarm.id;
    case TimeRole: return AlarmSchedule::timeText(alarm.minuteOfDay);
    case RecurrenceRole: return AlarmSchedule::recurrenceText(alarm.weekdays, alarm.oneTimeDate);
    case EnabledRole: return alarm.enabled;
    default: return {};
    }
}

QHash<int, QByteArray> AlarmModel::roleNames() const
{
    return {{IdRole, "alarmId"}, {TimeRole, "alarmTime"},
            {RecurrenceRole, "alarmRecurrence"}, {EnabledRole, "alarmEnabled"}};
}

void AlarmModel::setAlarms(const QVector<Alarm> &alarms)
{
    beginResetModel();
    alarms_ = alarms;
    endResetModel();
}
