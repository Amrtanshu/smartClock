#include "AlarmService.h"
#include "AlarmSchedule.h"
#include "../infrastructure/hardware/BuzzerController.h"
#include "../infrastructure/storage/AlarmRepository.h"

#include <algorithm>
#include <QLocale>
#include <utility>

namespace {
constexpr int tickMs = 500;
const auto storageError = QStringLiteral("Could not update alarm storage.");

}

AlarmService::AlarmService(AlarmRepository &repo, BuzzerController &buzzer, WallClock wall,
                           MonotonicClock monotonic, QTimeZone zone)
    : repo_(repo), buzzer_(buzzer), wall_(std::move(wall)), monotonic_(std::move(monotonic)), zone_(std::move(zone))
{
    elapsed_.start();
    timer_.setInterval(tickMs);
    connect(&timer_, &QTimer::timeout, this, &AlarmService::evaluate);
}

AlarmService::~AlarmService()
{
    buzzer_.stopAlarm();
}

void AlarmService::start(WakeupSource source)
{
    wakeupSource_ = std::move(source);
    wakeup_ = repo_.wakeupSettings();
    ready_ = reload();
    refreshWakeups();
    emit wakeupChanged();
    if (ready_) {
        timer_.start();
        evaluate();
    }
}

QVariantMap AlarmService::wakeupSettings() const
{
    return {{"enabled", wakeup_.enabled}, {"calendarId", wakeup_.calendarId}, {"title", wakeup_.title}};
}

QString AlarmService::ringingTitle() const
{
    const auto *alarm = active_ ? find(active_->alarmId) : nullptr;
    return alarm && alarm->calendarManaged ? QStringLiteral("Calendar wake-up") : QStringLiteral("Alarm");
}

bool AlarmService::configureWakeup(bool enabled, const QString &calendarId, const QString &title)
{
    const auto trimmed = title.trimmed();
    const WakeupSettings settings{enabled, calendarId, trimmed.isEmpty() ? QStringLiteral("Sleep") : trimmed};
    if (!ready_ || (enabled && calendarId.isEmpty()) || !repo_.saveWakeupSettings(settings)) {
        setError(storageError);
        return false;
    }
    wakeup_ = settings;
    refreshWakeups();
    emit wakeupChanged();
    return error_.isEmpty();
}

void AlarmService::refreshWakeups()
{
    if (!ready_ || !wakeupSource_)
        return;
    const auto events = wakeup_.enabled ? wakeupSource_(wakeup_.calendarId, wakeup_.title) : QMap<QString, qint64>();
    if (finishWrite(repo_.syncWakeups(wakeup_.calendarId, events)))
        evaluate();
}

QDateTime AlarmService::wallNow() const
{
    return wall_ ? wall_() : QDateTime::currentDateTimeUtc();
}

qint64 AlarmService::monotonicNow() const
{
    return monotonic_ ? monotonic_() : elapsed_.elapsed();
}

QTimeZone AlarmService::zone() const
{
    return zone_.isValid() ? zone_ : QTimeZone::systemTimeZone();
}

const Alarm *AlarmService::find(qint64 id) const
{
    const auto it = std::find_if(state_.alarms.cbegin(), state_.alarms.cend(),
                                 [id](const Alarm &a) { return a.id == id; });
    return it == state_.alarms.cend() ? nullptr : &*it;
}

QVariantMap AlarmService::editorValues(qint64 id) const
{
    const auto *alarm = find(id);
    const auto localTime = wallNow().addSecs(60).toTimeZone(zone()).time();
    const int minute = alarm ? alarm->minuteOfDay : localTime.hour() * 60 + localTime.minute();
    const int hour12 = minute / 60 % 12;
    return {{QStringLiteral("hour"), hour12 ? hour12 : 12}, {QStringLiteral("minute"), minute % 60},
            {QStringLiteral("pm"), minute >= 720}, {QStringLiteral("weekdays"), alarm ? alarm->weekdays : 0}};
}

QDate AlarmService::nextOneTime(int minute, const QDateTime &now) const
{
    const auto timeZone = zone();
    const auto first = now.toTimeZone(timeZone).date();
    for (int i = 0; i < 3; ++i) {
        const auto day = first.addDays(i);
        const auto at = AlarmSchedule::onDate(day, minute, timeZone);
        if (at.isValid() && at > now)
            return day;
    }
    return {};
}

bool AlarmService::save(qint64 id, int hour, int minute, bool pm, int weekdays)
{
    const int converted = AlarmSchedule::from12Hour(hour, minute, pm);
    const auto *previous = find(id);
    if (!ready_ || (id && !previous) || converted < 0 || weekdays < 0 || weekdays > 127) {
        setError(ready_ ? QStringLiteral("Check the alarm time and days.") : storageError);
        return false;
    }
    const auto now = wallNow();
    const Alarm alarm{id, converted, weekdays, previous ? previous->enabled : true,
                      weekdays ? QDate() : nextOneTime(converted, now),
                      now.toMSecsSinceEpoch()};
    if (!weekdays && !alarm.oneTimeDate.isValid()) {
        setError(QStringLiteral("No valid local time for this alarm."));
        return false;
    }
    const bool ok = finishWrite(repo_.save(alarm));
    if (ok)
        evaluate();
    return ok;
}

bool AlarmService::remove(qint64 id)
{
    const bool ok = finishWrite(ready_ && repo_.remove(id));
    if (ok)
        evaluate();
    return ok;
}

bool AlarmService::setEnabled(qint64 id, bool enabled)
{
    const auto *existing = find(id);
    if (!ready_ || !existing)
        return false;
    if (existing->enabled == enabled)
        return true;
    auto alarm = *existing;
    alarm.enabled = enabled;
    const auto now = wallNow();
    if (enabled) {
        alarm.armedFrom = now.toMSecsSinceEpoch();
        if (!alarm.weekdays)
            alarm.oneTimeDate = nextOneTime(alarm.minuteOfDay, now);
    }
    const bool ok = finishWrite(repo_.save(alarm));
    if (ok)
        evaluate();
    return ok;
}

bool AlarmService::reload()
{
    AlarmSnapshot loaded;
    if (!repo_.load(loaded)) {
        setError(storageError);
        return false;
    }
    state_ = std::move(loaded);
    QVector<Alarm> manual;
    for (const auto &alarm : state_.alarms)
        if (!alarm.calendarManaged)
            manual.append(alarm);
    model_.setAlarms(manual);

    QSet<qint64> liveIds;
    for (const auto &occurrence : state_.pending)
        liveIds.insert(occurrence.id);
    for (auto i = snoozeMonotonic_.begin(); i != snoozeMonotonic_.end();) {
        if (!liveIds.contains(i.key()))
            i = snoozeMonotonic_.erase(i);
        else
            ++i;
    }
    if (active_ && !liveIds.contains(active_->id))
        clearRinging();
    return true;
}

bool AlarmService::finishWrite(bool ok)
{
    if (!ok) {
        setError(storageError);
        return false;
    }
    if (!reload())
        return false;
    setError({});
    return true;
}

void AlarmService::setError(const QString &text)
{
    if (error_ != text) {
        error_ = text;
        emit errorChanged();
    }
}

void AlarmService::dismiss()
{
    if (!active_)
        return;
    buzzer_.stopAlarm();
    if (finishWrite(repo_.resolve(active_->id)))
        evaluate();
}

void AlarmService::snooze()
{
    if (!active_)
        return;
    const auto now = wallNow().toMSecsSinceEpoch();
    const auto monotonic = monotonicNow();
    buzzer_.stopAlarm();
    const auto id = repo_.snooze(*active_, now + AlarmSchedule::snoozeMs);
    if (id)
        snoozeMonotonic_.insert(id, monotonic + AlarmSchedule::snoozeMs);
    if (finishWrite(id != 0))
        evaluate();
}

void AlarmService::startRinging(const AlarmOccurrence &occurrence, qint64 remaining, qint64 monotonic)
{
    active_ = occurrence;
    ringLimit_ = monotonic + remaining;
    buzzer_.playAlarmPattern(BuzzerController::classicPattern(true));
    emit ringingChanged();
}

void AlarmService::clearRinging()
{
    buzzer_.stopAlarm();
    active_.reset();
    emit ringingChanged();
}

void AlarmService::collectRegular(const QDateTime &now)
{
    const auto timeZone = zone();
    const auto first = now.addMSecs(-AlarmSchedule::recoveryMs).toTimeZone(timeZone).date();
    const auto last = now.toTimeZone(timeZone).date();
    const auto nowMs = now.toMSecsSinceEpoch();
    bool changed = false;
    const auto alarms = state_.alarms;
    for (const auto &alarm : alarms) {
        if (alarm.calendarManaged || !alarm.enabled)
            continue;
        if (!alarm.weekdays) {
            const auto at = AlarmSchedule::onDate(alarm.oneTimeDate, alarm.minuteOfDay, timeZone);
            if (alarm.oneTimeDate < first ||
                (at.isValid() && nowMs - at.toMSecsSinceEpoch() > AlarmSchedule::recoveryMs)) {
                auto expired = alarm;
                expired.enabled = false;
                if (repo_.save(expired))
                    changed = true;
                else
                    setError(storageError);
                continue;
            }
        }
        for (auto day = first; day <= last; day = day.addDays(1)) {
            if (!AlarmSchedule::applies(alarm, day) || state_.seen.contains(qMakePair(alarm.id, day)))
                continue;
            const auto at = AlarmSchedule::onDate(day, alarm.minuteOfDay, timeZone);
            const auto timestamp = at.toMSecsSinceEpoch();
            if (!at.isValid() || timestamp < alarm.armedFrom || at > now ||
                nowMs - timestamp > AlarmSchedule::recoveryMs)
                continue;
            if (repo_.record(alarm, day, timestamp))
                changed = true;
            else
                setError(storageError);
        }
    }
    if (changed)
        reload();
}

bool AlarmService::syncPending(const QDateTime &now, qint64 monotonic)
{
    const auto nowMs = now.toMSecsSinceEpoch();
    const auto pending = state_.pending;
    bool changed = false;
    for (const auto &occurrence : pending) {
        const auto snooze = snoozeMonotonic_.constFind(occurrence.id);
        if (snooze == snoozeMonotonic_.cend() || occurrence.state != AlarmState::Pending)
            continue;
        const auto projected = nowMs + *snooze - monotonic;
        if (qAbs(projected - occurrence.scheduled) > 2000) {
            if (repo_.moveSnooze(occurrence.id, projected))
                changed = true;
            else
                setError(storageError);
        }
    }
    return !changed || reload();
}

bool AlarmService::duplicatesManual(const AlarmOccurrence &occurrence) const
{
    const auto *source = find(occurrence.alarmId);
    if (!source || !source->calendarManaged || !occurrence.localDate.isValid())
        return false;
    const auto timeZone = zone();
    const auto local = QDateTime::fromMSecsSinceEpoch(occurrence.scheduled, timeZone);
    for (const auto &alarm : state_.alarms) {
        if (alarm.calendarManaged || !AlarmSchedule::applies(alarm, local.date()))
            continue;
        const auto at = AlarmSchedule::onDate(local.date(), alarm.minuteOfDay, timeZone);
        if (at.isValid() && at.toMSecsSinceEpoch() / 60000 == occurrence.scheduled / 60000 &&
            at.toMSecsSinceEpoch() >= alarm.armedFrom &&
            (alarm.enabled || state_.seen.contains(qMakePair(alarm.id, local.date()))))
            return true;
    }
    return false;
}

void AlarmService::evaluate()
{
    if (!ready_)
        return;
    const auto now = wallNow();
    const auto nowMs = now.toMSecsSinceEpoch();
    const auto monotonic = monotonicNow();

    if (active_) {
        if (monotonic >= ringLimit_) {
            buzzer_.stopAlarm();
            if (!finishWrite(repo_.resolve(active_->id)))
                return;
        }
    }

    collectRegular(now);
    if (!syncPending(now, monotonic))
        return;

    if (!active_) {
        // Recover a previously ringing occurrence before inspecting any new candidates.
        for (const auto &occurrence : state_.pending) {
            if (occurrence.state != AlarmState::Ringing)
                continue;
            const auto elapsed = nowMs - occurrence.startedAt;
            if (elapsed >= 0 && elapsed < AlarmSchedule::ringingMs) {
                startRinging(occurrence, AlarmSchedule::ringingMs - elapsed, monotonic);
            } else if (!finishWrite(repo_.resolve(occurrence.id))) {
                return;
            }
            break;
        }
    }

    const auto pending = state_.pending;
    for (const auto &occurrence : pending) {
        if (occurrence.state != AlarmState::Pending)
            continue;
        const auto snooze = snoozeMonotonic_.constFind(occurrence.id);
        const auto age = snooze == snoozeMonotonic_.cend() ? nowMs - occurrence.scheduled : monotonic - *snooze;
        if (age > AlarmSchedule::recoveryMs || (age >= 0 && duplicatesManual(occurrence))) {
            if (!finishWrite(repo_.resolve(occurrence.id)))
                return;
        } else if (age >= 0 && !active_) {
            if (!repo_.beginRing(occurrence.id, nowMs)) {
                setError(storageError);
                return;
            }
            auto ringing = occurrence;
            ringing.state = AlarmState::Ringing;
            ringing.startedAt = nowMs;
            startRinging(ringing, AlarmSchedule::ringingMs, monotonic);
            if (!reload())
                return;
        }
    }
    publishNext(now, monotonic);
}

void AlarmService::publishNext(const QDateTime &now, qint64 monotonic)
{
    const auto timeZone = zone();
    QDateTime earliest;
    const auto consider = [&](const QDateTime &at) {
        if (at.isValid() && (!earliest.isValid() || at < earliest))
            earliest = at;
    };
    for (const auto &alarm : state_.alarms)
        if (!alarm.calendarManaged)
            consider(AlarmSchedule::next(alarm, now, timeZone, state_.seen));
    QDateTime automatic;
    for (const auto &occurrence : state_.pending) {
        if (occurrence.state != AlarmState::Pending)
            continue;
        const auto snooze = snoozeMonotonic_.constFind(occurrence.id);
        const auto at = snooze == snoozeMonotonic_.cend()
            ? QDateTime::fromMSecsSinceEpoch(occurrence.scheduled, Qt::UTC)
            : now.addMSecs(*snooze - monotonic);
        consider(at);
        const auto *alarm = find(occurrence.alarmId);
        if (alarm && alarm->calendarManaged && (!automatic.isValid() || at < automatic))
            automatic = at;
    }
    model_.setWakeup(automatic.toTimeZone(timeZone));
    const auto wakeupText = automatic.isValid()
        ? QLocale::c().toString(automatic.toTimeZone(timeZone), QStringLiteral("ddd d MMM · h:mm AP")) : QString();
    if (wakeupText != wakeupTime_) {
        wakeupTime_ = wakeupText;
        emit wakeupChanged();
    }
    const auto next = earliest.isValid()
        ? AlarmSchedule::timeText(earliest.toTimeZone(timeZone).time().hour() * 60 +
                                  earliest.toTimeZone(timeZone).time().minute())
        : QString();
    if (next != nextAlarm_) {
        nextAlarm_ = next;
        emit nextAlarmChanged();
    }
}
