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
               e.end_ms, e.all_day, e.zone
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
                           allDay});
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
            !insert.prepare(QStringLiteral("INSERT INTO calendar_events VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)")))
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
