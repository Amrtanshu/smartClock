#include "AlarmModel.h"
#include "../services/AlarmSchedule.h"

AlarmModel::AlarmModel(QObject *parent) : QAbstractListModel(parent) {}

int AlarmModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : alarms_.size() + int(wakeup_.isValid());
}

QVariant AlarmModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount())
        return {};
    if (index.row() == alarms_.size()) {
        switch (role) {
        case TimeRole: return AlarmSchedule::timeText(wakeup_.time().hour() * 60 + wakeup_.time().minute());
        case RecurrenceRole: return QStringLiteral("Calendar wake-up · %1")
            .arg(AlarmSchedule::recurrenceText(0, wakeup_.date()).section(QStringLiteral(" · "), 1));
        case EnabledRole:
        case ManagedRole: return true;
        default: return {};
        }
    }
    const auto &alarm = alarms_.at(index.row());
    switch (role) {
    case IdRole: return alarm.id;
    case TimeRole: return AlarmSchedule::timeText(alarm.minuteOfDay);
    case RecurrenceRole: return AlarmSchedule::recurrenceText(alarm.weekdays, alarm.oneTimeDate);
    case EnabledRole: return alarm.enabled;
    case ManagedRole: return false;
    default: return {};
    }
}

QHash<int, QByteArray> AlarmModel::roleNames() const
{
    return {{IdRole, "alarmId"}, {TimeRole, "alarmTime"},
            {RecurrenceRole, "alarmRecurrence"}, {EnabledRole, "alarmEnabled"}, {ManagedRole, "alarmManaged"}};
}

void AlarmModel::setWakeup(const QDateTime &localTime)
{
    if (wakeup_ == localTime)
        return;
    beginResetModel();
    wakeup_ = localTime;
    endResetModel();
}

void AlarmModel::setAlarms(const QVector<Alarm> &alarms)
{
    beginResetModel();
    alarms_ = alarms;
    endResetModel();
}
