#pragma once

#include "../models/AlarmTypes.h"
#include <QTimeZone>

namespace AlarmSchedule {
constexpr int recoveryMs = 5 * 60 * 1000;
constexpr int ringingMs = 5 * 60 * 1000;
constexpr int snoozeMs = 5 * 60 * 1000;

int from12Hour(int hour, int minute, bool pm);
QString timeText(int minuteOfDay);
QString recurrenceText(int mask, const QDate &oneTimeDate);
QDateTime onDate(QDate date, int minuteOfDay, const QTimeZone &zone);
bool applies(const Alarm &alarm, QDate date);
QDateTime next(const Alarm &alarm, const QDateTime &now, const QTimeZone &zone,
               const QSet<QPair<qint64, QDate>> &seen = {});
}
