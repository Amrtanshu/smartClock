#pragma once

#include <QDateTime>
#include <QString>
#include <QTimeZone>
#include <QVector>
#include <optional>

struct CalendarEvent {
    QString id;
    QString title;
    QDateTime start;
    QDateTime end;
    bool allDay = false;
    QString calendarId;
    QString calendarName;
    bool canNotify = false;
};

struct CalendarInfo {
    QString id;
    QString name;
    bool primary = false;
    bool home = false;
    bool notify = false;
};

using CalendarEvents = QVector<CalendarEvent>;

struct CalendarSelection {
    const CalendarEvent *current = nullptr;
    const CalendarEvent *upcoming = nullptr;
};

class QJsonObject;
std::optional<CalendarEvent> parseCalendarEvent(const QJsonObject &entry, const QTimeZone &calendarZone);
CalendarSelection selectCalendarEvents(const CalendarEvents &events, const QDateTime &now);
bool overlapsCalendarDays(const CalendarEvent &event, QDate first, QDate endExclusive);
QString calendarTimeRange(const CalendarEvent &event);
