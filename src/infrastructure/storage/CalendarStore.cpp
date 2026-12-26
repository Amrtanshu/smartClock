#include "CalendarStore.h"
#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>

CalendarStore::CalendarStore(Database &database) : database_(database) {}

CalendarSnapshots CalendarStore::snapshot(const CalendarEvents &events, QDate first,
                                          QDate endExclusive, const QDateTime &syncedAt)
{
    CalendarSnapshots days;
    for (auto date = first; date < endExclusive; date = date.addDays(1)) {
        CalendarDaySnapshot day{{}, syncedAt, true};
        for (const auto &event : events) {
            if (overlapsCalendarDays(event, date, date.addDays(1)))
                day.events.append(event);
        }
        days.insert(date, day);
    }
    return days;
}

bool CalendarStore::load(const QString &calendarId, QDate first, QDate endExclusive,
                         CalendarSnapshots &days) const
{
    if (!database_.isOpen())
        return false;

    QSqlQuery query(database_.connection());
    query.setForwardOnly(true);
    if (!query.prepare(QStringLiteral(R"(
        SELECT s.day, s.synced_at_ms, e.position, e.event_id, e.title, e.start_ms,
               e.end_ms, e.all_day, e.zone, e.notify_eligible
        FROM calendar_sync s
        LEFT JOIN calendar_events e ON e.calendar_id = s.calendar_id AND e.day = s.day
        WHERE s.calendar_id = ? AND s.day >= ? AND s.day < ?
        ORDER BY s.day, e.position
    )")))
        return false;
    query.addBindValue(calendarId);
    query.addBindValue(first.toString(Qt::ISODate));
    query.addBindValue(endExclusive.toString(Qt::ISODate));
    if (!query.exec())
        return false;

    CalendarSnapshots loaded;
    while (query.next()) {
        const auto date = QDate::fromString(query.value(0).toString(), Qt::ISODate);
        auto &day = loaded[date];
        day.syncedAt = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong(), Qt::UTC);
        if (query.isNull(2))
            continue; // A successful empty day still has a synchronization timestamp.

        const bool allDay = query.value(7).toBool();
        const auto zone = allDay ? QTimeZone(query.value(8).toByteArray()) : QTimeZone::utc();
        day.events.append({query.value(3).toString(), query.value(4).toString(),
                           QDateTime::fromMSecsSinceEpoch(query.value(5).toLongLong(), zone),
                           QDateTime::fromMSecsSinceEpoch(query.value(6).toLongLong(), zone),
                           allDay, calendarId, {}, query.value(9).toBool()});
    }
    if (query.lastError().isValid())
        return false;
    days = std::move(loaded);
    return true;
}

bool CalendarStore::replace(const QString &calendarId, const CalendarSnapshots &days)
{
    if (!database_.isOpen())
        return false;
    auto connection = database_.connection();
    if (!connection.transaction())
        return false;
    const auto replaceDays = [&] {
        QSqlQuery remove(connection);
        QSqlQuery sync(connection);
        QSqlQuery insert(connection);
        if (!remove.prepare(QStringLiteral("DELETE FROM calendar_sync WHERE calendar_id = ? AND day = ?")) ||
            !sync.prepare(QStringLiteral("INSERT INTO calendar_sync VALUES (?, ?, ?)")) ||
            !insert.prepare(QStringLiteral("INSERT INTO calendar_events VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)")))
            return false;

        for (auto day = days.cbegin(); day != days.cend(); ++day) {
            const auto date = day.key().toString(Qt::ISODate);
            // Foreign-key cascade removes old events, including events now absent from Google.
            remove.bindValue(0, calendarId);
            remove.bindValue(1, date);
            sync.bindValue(0, calendarId);
            sync.bindValue(1, date);
            sync.bindValue(2, day->syncedAt.toMSecsSinceEpoch());
            if (!remove.exec() || !sync.exec())
                return false;

            for (int i = 0; i < day->events.size(); ++i) {
                const auto &event = day->events.at(i);
                insert.bindValue(0, calendarId);
                insert.bindValue(1, date);
                insert.bindValue(2, i);
                insert.bindValue(3, event.id.isNull() ? QStringLiteral("") : event.id);
                insert.bindValue(4, event.title);
                insert.bindValue(5, event.start.toMSecsSinceEpoch());
                insert.bindValue(6, event.end.toMSecsSinceEpoch());
                insert.bindValue(7, event.allDay);
                insert.bindValue(8, QString::fromLatin1(event.allDay ? event.start.timeZone().id()
                                                                   : QByteArray("UTC")));
                insert.bindValue(9, event.canNotify);
                if (!insert.exec())
                    return false;
            }
        }
        return true;
    };

    if (replaceDays() && connection.commit())
        return true;
    connection.rollback();
    return false;
}

QVector<CalendarInfo> CalendarStore::calendars() const
{
    QVector<CalendarInfo> result;
    if (!database_.isOpen())
        return result;
    QSqlQuery query(database_.connection());
    if (!query.exec("SELECT id,name,is_primary,show_home,notify FROM calendars ORDER BY name,id"))
        return result;
    while (query.next()) {
        result.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toBool(),
                       query.value(3).toBool(), query.value(4).toBool()});
    }
    return result;
}

bool CalendarStore::saveCalendar(const CalendarInfo &calendar)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery query(database_.connection());
    if (!query.prepare("INSERT INTO calendars VALUES(?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET "
                       "name=excluded.name,is_primary=excluded.is_primary,show_home=excluded.show_home,notify=excluded.notify"))
        return false;
    query.addBindValue(calendar.id);
    query.addBindValue(calendar.name);
    query.addBindValue(calendar.primary);
    query.addBindValue(calendar.home);
    query.addBindValue(calendar.notify);
    return query.exec();
}

bool CalendarStore::movePrimaryCache(const QString &id)
{
    if (!database_.isOpen())
        return false;
    auto db = database_.connection();
    if (!db.transaction())
        return false;
    const auto migrate = [&] {
        QSqlQuery query(db);
        if (!query.prepare("SELECT s.day FROM calendar_sync s WHERE s.calendar_id='primary' "
                           "AND NOT EXISTS(SELECT 1 FROM calendar_sync d WHERE d.calendar_id=? AND d.day=s.day)"))
            return false;
        query.addBindValue(id);
        if (!query.exec())
            return false;
        QStringList days;
        while (query.next())
            days.append(query.value(0).toString());
        if (query.lastError().isValid())
            return false;
        for (const auto &day : days) {
            if (!query.prepare("INSERT INTO calendar_sync SELECT ?,day,synced_at_ms FROM calendar_sync "
                               "WHERE calendar_id='primary' AND day=?"))
                return false;
            query.addBindValue(id);
            query.addBindValue(day);
            if (!query.exec() || !query.prepare("INSERT INTO calendar_events "
                   "SELECT ?,day,position,event_id,title,start_ms,end_ms,all_day,zone,notify_eligible "
                   "FROM calendar_events WHERE calendar_id='primary' AND day=?"))
                return false;
            query.addBindValue(id);
            query.addBindValue(day);
            if (!query.exec())
                return false;
        }
        // Keep the old rows for rollback, and carry forward any preview notifications.
        if (!query.prepare("INSERT OR IGNORE INTO calendar_notified "
                           "SELECT ?,event_id FROM calendar_notified WHERE calendar_id='primary'"))
            return false;
        query.addBindValue(id);
        return query.exec();
    };
    if (migrate() && db.commit())
        return true;
    db.rollback();
    return false;
}

bool CalendarStore::claimNotification(const CalendarEvent &event)
{
    if (!database_.isOpen() || event.id.isEmpty() || event.calendarId.isEmpty())
        return false;
    QSqlQuery query(database_.connection());
    if (!query.prepare("INSERT OR IGNORE INTO calendar_notified VALUES (?,?)"))
        return false;
    query.addBindValue(event.calendarId);
    query.addBindValue(event.id);
    return query.exec() && query.numRowsAffected() == 1;
}
