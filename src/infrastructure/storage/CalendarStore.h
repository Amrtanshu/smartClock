#pragma once

#include "../../models/Types.h"

#include <QHash>

class Database;

struct CalendarDaySnapshot {
    CalendarEvents events;
    QDateTime syncedAt;
    bool refreshedThisRun = false;
};

using CalendarSnapshots = QHash<QDate, CalendarDaySnapshot>;

class CalendarStore {
public:
    explicit CalendarStore(Database &database);

    static CalendarSnapshots snapshot(const CalendarEvents &events, QDate first,
                                      QDate endExclusive, const QDateTime &syncedAt);

    bool load(const QString &calendarId, QDate first, QDate endExclusive,
              CalendarSnapshots &days) const;
    bool replace(const QString &calendarId, const CalendarSnapshots &days);

    QVector<CalendarInfo> calendars() const;
    bool saveCalendar(const CalendarInfo &calendar);
    bool movePrimaryCache(const QString &id);
    bool claimNotification(const CalendarEvent &event);

private:
    Database &database_;
};
