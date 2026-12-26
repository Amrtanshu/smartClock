#pragma once

#include <QDateTime>
#include <QSet>
#include <QString>
#include <QVector>

struct WakeupSettings {
    bool enabled = false;
    QString calendarId;
    QString title = QStringLiteral("Sleep");
};

struct Alarm {
    qint64 id = 0;
    int minuteOfDay = 0;
    int weekdays = 0; // Monday bit 0; zero means one-time.
    bool enabled = true;
    QDate oneTimeDate;
    qint64 armedFrom = 0;
    qint64 revision = 0;
    bool calendarManaged = false;
};

enum class AlarmState { Pending, Ringing, Snoozed, Resolved };

struct AlarmOccurrence {
    qint64 id = 0;
    qint64 alarmId = 0;
    QDate localDate; // Only regular occurrences have a local date and deduplication key.
    qint64 scheduled = 0;
    AlarmState state = AlarmState::Pending;
    qint64 startedAt = 0;
};

struct AlarmSnapshot {
    QVector<Alarm> alarms;
    QVector<AlarmOccurrence> pending;
    QSet<QPair<qint64, QDate>> seen;
};
