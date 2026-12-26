#pragma once

#include "../../models/AlarmTypes.h"
#include <QMap>

class Database;

class AlarmRepository {
public:
    explicit AlarmRepository(Database &database);
    WakeupSettings wakeupSettings() const;
    bool saveWakeupSettings(const WakeupSettings &settings);
    bool syncWakeups(const QString &calendarId, const QMap<QString, qint64> &events);
    bool load(AlarmSnapshot &snapshot) const;
    bool save(const Alarm &alarm);
    bool remove(qint64 id);
    bool record(const Alarm &alarm, QDate date, qint64 at);
    bool beginRing(qint64 occurrence, qint64 now);
    bool resolve(qint64 occurrence);
    qint64 snooze(const AlarmOccurrence &occurrence, qint64 until);
    bool moveSnooze(qint64 occurrence, qint64 until);

private:
    Database &database_;
};
