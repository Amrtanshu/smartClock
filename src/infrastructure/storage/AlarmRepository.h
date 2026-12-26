#pragma once

#include "../../models/AlarmTypes.h"

class Database;

class AlarmRepository {
public:
    explicit AlarmRepository(Database &database);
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
