#include "AlarmSchedule.h"

#include <QLocale>
#include <QStringList>

int AlarmSchedule::from12Hour(int hour, int minute, bool pm)
{
    if (hour < 1 || hour > 12 || minute < 0 || minute > 59)
        return -1;
    return (hour % 12 + (pm ? 12 : 0)) * 60 + minute;
}

QString AlarmSchedule::timeText(int minuteOfDay)
{
    return QLocale::c().toString(QTime(minuteOfDay / 60, minuteOfDay % 60),
                                QStringLiteral("h:mm AP"));
}

QString AlarmSchedule::recurrenceText(int mask, const QDate &oneTimeDate)
{
    if (!mask)
        return oneTimeDate.isValid()
            ? QStringLiteral("Once · %1").arg(QLocale::c().toString(oneTimeDate, "ddd d MMM"))
            : QStringLiteral("Once");
    if (mask == 127)
        return QStringLiteral("Every day");
    QStringList days;
    for (int i = 0; i < 7; ++i) {
        if (mask & (1 << i))
            days.append(QLocale::c().dayName(i + 1, QLocale::ShortFormat));
    }
    return days.join(QStringLiteral(", "));
}

QDateTime AlarmSchedule::onDate(QDate date, int minuteOfDay, const QTimeZone &zone)
{
    const QTime time(minuteOfDay / 60, minuteOfDay % 60);
    const QDateTime wall(date, time, Qt::UTC);
    if (!wall.isValid() || !zone.isValid())
        return {};

    // Find the matching instants around an offset transition. Skip gaps and use the earlier fold.
    QDateTime first;
    for (int day : {-1, 0, 1}) {
        const auto instant = wall.addSecs(-zone.offsetFromUtc(wall.addDays(day)));
        const auto local = instant.toTimeZone(zone);
        if (local.date() == date && local.time() == time && (!first.isValid() || instant < first))
            first = instant;
    }
    return first;
}

bool AlarmSchedule::applies(const Alarm &alarm, QDate date)
{
    return alarm.weekdays ? (alarm.weekdays & (1 << (date.dayOfWeek() - 1)))
                          : alarm.oneTimeDate == date;
}

QDateTime AlarmSchedule::next(const Alarm &alarm, const QDateTime &now, const QTimeZone &zone,
                              const QSet<QPair<qint64, QDate>> &seen)
{
    if (!alarm.enabled)
        return {};
    const auto today = now.toTimeZone(zone).date();
    const auto first = alarm.weekdays ? today : alarm.oneTimeDate;
    const int days = alarm.weekdays ? 15 : 1;
    for (int i = 0; i < days; ++i) {
        const auto date = first.addDays(i);
        if (!date.isValid() || !applies(alarm, date) || seen.contains(qMakePair(alarm.id, date)))
            continue;
        const auto at = onDate(date, alarm.minuteOfDay, zone);
        if (at.isValid() && at >= now && at.toMSecsSinceEpoch() >= alarm.armedFrom)
            return at;
    }
    return {};
}
