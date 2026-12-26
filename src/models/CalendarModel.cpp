#include "CalendarModel.h"

#include <QJsonObject>
#include <QJsonArray>
#include <QLocale>
#include <algorithm>
#include <utility>

namespace {
QDateTime timestamp(const QJsonObject &value, const QTimeZone &fallback)
{
    const auto text = value.value(QStringLiteral("dateTime")).toString();
    const auto suffix = text.mid(10);
    if (text.endsWith(QLatin1Char('Z')) || suffix.contains(QLatin1Char('+')) ||
        suffix.contains(QLatin1Char('-')))
        return QDateTime::fromString(text, Qt::ISODate);
    const auto parsed = QDateTime::fromString(text + QLatin1Char('Z'), Qt::ISODate);
    if (!parsed.isValid())
        return {};

    const auto zoneName = value.value(QStringLiteral("timeZone")).toString();
    const QTimeZone zone = zoneName.isEmpty() ? fallback : QTimeZone(zoneName.toUtf8());
    // Parse offset-free values as wall time in the event zone, not the device zone.
    return QDateTime(QDate::fromString(text.left(10), Qt::ISODate), parsed.time(), zone);
}
}

std::optional<CalendarEvent> parseCalendarEvent(const QJsonObject &entry, const QTimeZone &calendarZone)
{
    if (entry.value(QStringLiteral("status")).toString() == QStringLiteral("cancelled"))
        return std::nullopt;

    const auto start = entry.value(QStringLiteral("start")).toObject();
    const auto end = entry.value(QStringLiteral("end")).toObject();
    CalendarEvent event;
    event.id = entry.value(QStringLiteral("id")).toString();
    event.title = entry.value(QStringLiteral("summary")).toString();
    if (event.title.trimmed().isEmpty())
        event.title = QStringLiteral("(Untitled event)");
    event.allDay = start.contains(QStringLiteral("date"));
    if (event.allDay) {
        event.start = QDate::fromString(start.value(QStringLiteral("date")).toString(),
                                        Qt::ISODate).startOfDay(calendarZone);
        event.end = QDate::fromString(end.value(QStringLiteral("date")).toString(),
                                      Qt::ISODate).startOfDay(calendarZone);
    } else {
        event.start = timestamp(start, calendarZone);
        event.end = timestamp(end, calendarZone);
    }
    event.canNotify = !event.allDay && !event.id.isEmpty() &&
        !entry.value(QStringLiteral("attendeesOmitted")).toBool();
    for (const auto &attendee : entry.value(QStringLiteral("attendees")).toArray()) {
        const auto person = attendee.toObject();
        if (person.value(QStringLiteral("self")).toBool() &&
            person.value(QStringLiteral("responseStatus")).toString() == QStringLiteral("declined"))
            event.canNotify = false;
    }
    if (!event.start.isValid() || !event.end.isValid() || event.start >= event.end)
        return std::nullopt;
    return event;
}

CalendarSelection selectCalendarEvents(const CalendarEvents &events, const QDateTime &now)
{
    CalendarSelection selection;
    for (const auto &event : events) {
        if (event.start <= now && now < event.end) {
            const auto *current = selection.current;
            if (!current || (current->allDay && !event.allDay) ||
                (current->allDay == event.allDay && event.start > current->start))
                selection.current = &event;
        } else if (event.start > now &&
                   (!selection.upcoming || event.start < selection.upcoming->start)) {
            selection.upcoming = &event;
        }
    }
    return selection;
}

bool overlapsCalendarDays(const CalendarEvent &event, QDate first, QDate endExclusive)
{
    if (event.allDay)
        return event.start.date() < endExclusive && event.end.date() > first;
    return event.start < endExclusive.startOfDay() && event.end > first.startOfDay();
}

QString calendarTimeRange(const CalendarEvent &event)
{
    if (event.allDay)
        return QStringLiteral("All day");
    const auto format = [](const QDateTime &time) {
        return QLocale::c().toString(time.toLocalTime(), QStringLiteral("h:mm AP"));
    };
    return format(event.start) + QStringLiteral(" – ") + format(event.end);
}

CalendarModel::CalendarModel(QObject *parent) : QAbstractListModel(parent) {}

int CalendarModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : events_.size();
}

QVariant CalendarModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= events_.size())
        return {};

    const auto &event = events_.at(index.row());
    if (role == TitleRole)
        return event.title;
    if (role == TimeRole)
        return calendarTimeRange(event);
    if (role == CalendarRole)
        return event.calendarName;
    if (role == AllDayRole)
        return event.allDay;
    if (role == SectionRole)
        return event.allDay ? QStringLiteral("All day") : QStringLiteral("Timed events");
    if (role == StateRole)
        return event.allDay ? 0 : event.end <= now_ ? -1 : event.start <= now_ ? 1 : 0;
    return {};
}

QHash<int, QByteArray> CalendarModel::roleNames() const
{
    return {{TitleRole, "eventTitle"}, {TimeRole, "eventTime"}, {CalendarRole, "eventCalendar"},
            {StateRole, "eventState"}, {AllDayRole, "eventAllDay"}, {SectionRole, "eventSection"}};
}

void CalendarModel::setNow(const QDateTime &now)
{
    const auto previous = now_;
    now_ = now;
    for (int i = 0; i < events_.size(); ++i) {
        const auto &event = events_.at(i);
        if (!event.allDay && ((event.start <= now) != (event.start <= previous) ||
                              (event.end <= now) != (event.end <= previous)))
            emit dataChanged(index(i), index(i), {StateRole});
    }
}

void CalendarModel::setEvents(CalendarEvents events)
{
    std::stable_sort(events.begin(), events.end(), [](const CalendarEvent &a, const CalendarEvent &b) {
        if (a.allDay != b.allDay)
            return a.allDay;
        return a.start < b.start;
    });
    beginResetModel();
    events_ = std::move(events);
    endResetModel();
}
