#include "AlarmRepository.h"
#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>

namespace {
bool run(QSqlQuery &query, const QString &sql, const QVariantList &values = {})
{
    if (!query.prepare(sql))
        return false;
    for (const auto &value : values)
        query.addBindValue(value);
    return query.exec();
}

template <typename Action>
bool transact(QSqlDatabase db, Action action)
{
    if (!db.isOpen() || !db.transaction())
        return false;
    if (action(db) && db.commit())
        return true;
    db.rollback();
    return false;
}

QString nonNull(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}
}

AlarmRepository::AlarmRepository(Database &database) : database_(database) {}

bool AlarmRepository::load(AlarmSnapshot &snapshot) const
{
    if (!database_.isOpen())
        return false;
    AlarmSnapshot loaded;
    QSqlQuery q(database_.connection());
    if (!q.exec(QStringLiteral("SELECT id,minute,weekdays,enabled,one_time_date,armed_from,revision, EXISTS(SELECT 1 FROM calendar_wakeups w WHERE w.alarm_id=alarms.id) FROM alarms ORDER BY minute,id")))
        return false;
    while (q.next()) {
        loaded.alarms.append({q.value(0).toLongLong(), q.value(1).toInt(), q.value(2).toInt(),
            q.value(3).toBool(), QDate::fromString(q.value(4).toString(), Qt::ISODate),
            q.value(5).toLongLong(), q.value(6).toLongLong(), q.value(7).toBool()});
    }

    if (q.lastError().isValid() || !q.exec(QStringLiteral(
        "SELECT o.id,o.alarm_id,o.local_date,o.scheduled,o.state,o.started_at,"
        "o.activation=a.revision FROM alarm_occurrences o JOIN alarms a ON a.id=o.alarm_id "
        "WHERE o.scheduled<>9223372036854775807 AND ((o.local_date IS NOT NULL AND o.activation=a.revision) OR o.state IN (0,1)) "
        "ORDER BY o.scheduled,o.id")))
        return false;
    while (q.next()) {
        const auto date = QDate::fromString(q.value(2).toString(), Qt::ISODate);
        const auto alarmId = q.value(1).toLongLong();
        const auto state = AlarmState(q.value(4).toInt());
        if (date.isValid() && q.value(6).toBool())
            loaded.seen.insert(qMakePair(alarmId, date));
        if (state == AlarmState::Pending || state == AlarmState::Ringing)
            loaded.pending.append({q.value(0).toLongLong(), alarmId, date, q.value(3).toLongLong(),
                                    state, q.value(5).toLongLong()});
    }
    if (q.lastError().isValid())
        return false;
    snapshot = std::move(loaded);
    return true;
}

bool AlarmRepository::save(const Alarm &a)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery q(db);
        const QVariantList fields{a.minuteOfDay, a.weekdays, a.enabled,
                                  nonNull(a.oneTimeDate.toString(Qt::ISODate)), a.armedFrom};
        if (!a.id) {
            return run(q, QStringLiteral(
                "INSERT INTO alarms(minute,weekdays,label,enabled,one_time_date,armed_from) VALUES(?,?,'',?,?,?)"),
                fields);
        }
        auto binding = fields;
        binding.append(a.id);
        // Editing or explicitly disabling an alarm cancels its current and snoozed occurrences.
        return run(q, QStringLiteral(
            "UPDATE alarms SET minute=?,weekdays=?,enabled=?,one_time_date=?,armed_from=?,revision=revision+1 WHERE id=? AND id NOT IN (SELECT alarm_id FROM calendar_wakeups)"),
            binding) && q.numRowsAffected() == 1 &&
            run(q, QStringLiteral("UPDATE alarm_occurrences SET state=3 WHERE alarm_id=? AND state IN (0,1)"),
                {a.id});
    });
}

bool AlarmRepository::remove(qint64 id)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery q(database_.connection());
    return run(q, QStringLiteral("DELETE FROM alarms WHERE id=? AND id NOT IN (SELECT alarm_id FROM calendar_wakeups)"), {id}) && q.numRowsAffected() == 1;
}

bool AlarmRepository::record(const Alarm &alarm, QDate date, qint64 at)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery q(db);
        if (!run(q, QStringLiteral(
            "INSERT OR IGNORE INTO alarm_occurrences(alarm_id,local_date,scheduled,label,activation) "
            "SELECT id,?,?,'',revision FROM alarms WHERE id=? AND enabled=1 AND revision=? AND armed_from<=?"),
            {date.toString(Qt::ISODate), at, alarm.id, alarm.revision, at}))
            return false;
        if (q.numRowsAffected() == 0)
            return true;

        // Consuming a one-time schedule and recording its occurrence is atomic.
        return alarm.weekdays != 0 ||
            run(q, QStringLiteral("UPDATE alarms SET enabled=0 WHERE id=?"), {alarm.id});
    });
}

bool AlarmRepository::beginRing(qint64 occurrence, qint64 now)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery q(database_.connection());
    return run(q, QStringLiteral("UPDATE alarm_occurrences SET state=1,started_at=? WHERE id=? AND state=0"),
               {now, occurrence}) && q.numRowsAffected() == 1;
}

bool AlarmRepository::resolve(qint64 occurrence)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery q(database_.connection());
    return run(q, QStringLiteral("UPDATE alarm_occurrences SET state=3 WHERE id=? AND state IN (0,1)"),
               {occurrence}) && q.numRowsAffected() == 1;
}

qint64 AlarmRepository::snooze(const AlarmOccurrence &occurrence, qint64 until)
{
    qint64 id = 0;
    const bool saved = transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery q(db);
        if (!run(q, QStringLiteral("UPDATE alarm_occurrences SET state=2 WHERE id=? AND state=1"),
                 {occurrence.id}) || q.numRowsAffected() != 1 ||
            !run(q, QStringLiteral("INSERT INTO alarm_occurrences(alarm_id,scheduled,label) VALUES(?,?,'')"),
                 {occurrence.alarmId, until}))
            return false;

        id = q.lastInsertId().toLongLong();
        return id != 0;
    });
    return saved ? id : 0;
}

bool AlarmRepository::moveSnooze(qint64 occurrence, qint64 until)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery q(database_.connection());
    return run(q, QStringLiteral("UPDATE alarm_occurrences SET scheduled=? WHERE id=? AND local_date IS NULL AND state=0"),
               {until, occurrence}) && q.numRowsAffected() == 1;
}

WakeupSettings AlarmRepository::wakeupSettings() const
{
    QSqlQuery q(database_.connection());
    if (database_.isOpen() && q.exec("SELECT enabled,calendar_id,title FROM wakeup_settings WHERE id=1") && q.next())
        return {q.value(0).toBool(), q.value(1).toString(), q.value(2).toString()};
    return {};
}

bool AlarmRepository::saveWakeupSettings(const WakeupSettings &settings)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery q(database_.connection());
    return run(q, "INSERT OR REPLACE INTO wakeup_settings VALUES(1,?,?,?)",
               {settings.enabled, nonNull(settings.calendarId), settings.title});
}

bool AlarmRepository::syncWakeups(const QString &calendarId, const QMap<QString, qint64> &events)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        // Reserve a local-date key for the source occurrence. Snoozes have no local date.
        // A withdrawn occurrence retains its ID and can be reactivated by a later refresh.
        const auto marker = QStringLiteral("2000-01-01");
        QSqlQuery q(db);
        QMap<QString, qint64> ids;
        if (!q.exec("SELECT w.calendar_id,w.event_id,w.alarm_id,o.state "
                    "FROM calendar_wakeups w LEFT JOIN alarm_occurrences o ON "
                    "o.alarm_id=w.alarm_id AND o.local_date IS NOT NULL"))
            return false;
        QVector<qint64> obsolete;
        while (q.next()) {
            const auto eventId = q.value(1).toString();
            const auto alarmId = q.value(2).toLongLong();
            if (q.value(0).toString() == calendarId && events.contains(eventId))
                ids.insert(eventId, alarmId);
            else if (!q.value(3).isNull() && q.value(3).toInt() == int(AlarmState::Pending))
                obsolete.append(alarmId);
        }
        if (q.lastError().isValid())
            return false;
        for (auto id : obsolete)
            if (!run(q, "UPDATE alarm_occurrences SET scheduled=9223372036854775807 WHERE alarm_id=? AND local_date IS NOT NULL AND state=0", {id}))
                return false;
        for (auto it = events.cbegin(); it != events.cend(); ++it) {
            auto id = ids.value(it.key());
            if (!id) {
                if (!q.exec("INSERT INTO alarms(minute,weekdays,label,enabled,one_time_date,armed_from) "
                            "VALUES(0,0,'',0,'',0)"))
                    return false;
                id = q.lastInsertId().toLongLong();
                if (!run(q, "INSERT INTO calendar_wakeups VALUES(?,?,?)", {calendarId, it.key(), id}))
                    return false;
            }
            if (!run(q, "INSERT INTO alarm_occurrences(alarm_id,local_date,scheduled,label) VALUES(?,?,?,'') "
                        "ON CONFLICT(alarm_id,local_date,activation) DO UPDATE SET scheduled=excluded.scheduled "
                        "WHERE state=0", {id, marker, it.value()}))
                return false;
        }
        return true;
    });
}
