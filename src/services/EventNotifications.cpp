#include "EventNotifications.h"
#include "AlarmService.h"
#include "CalendarService.h"
#include "../infrastructure/hardware/BuzzerController.h"

#include <QVariantMap>
#include <algorithm>

namespace {
constexpr qint64 notificationMs = 60000;
}

EventNotifications::EventNotifications(BuzzerController &buzzer, AlarmService &alarms)
    : buzzer_(buzzer), alarms_(alarms)
{
    elapsed_.start();
    timer_.setInterval(500);
    connect(&timer_, &QTimer::timeout, this, &EventNotifications::tick);
    connect(&alarms_, &AlarmService::ringingChanged, this, [this] {
        tick();
        emit changed();
    });
}

EventNotifications::~EventNotifications()
{
    buzzer_.stopEvent();
}

void EventNotifications::start(CalendarService &calendar, CalendarStore *store)
{
    calendar_ = &calendar;
    setStore(store);
    timer_.start();
    tick();
}

void EventNotifications::tick()
{
    const auto now = QDateTime::currentDateTimeUtc();
    evaluate(calendar_ ? calendar_->notificationEvents(now) : CalendarEvents{}, now);
}

bool EventNotifications::visible() const
{
    return !active_.isEmpty() && !alarms_.ringing();
}

QVariantList EventNotifications::events() const
{
    QVariantList result;
    for (const auto &notice : active_)
        result.append(QVariantMap{{"title", notice.event.title}, {"time", calendarTimeRange(notice.event)},
                                  {"calendar", notice.event.calendarName}});
    return result;
}

void EventNotifications::dismiss()
{
    buzzer_.stopEvent();
    active_.clear();
    emit changed();
}

void EventNotifications::evaluate(const CalendarEvents &candidates, const QDateTime &now)
{
    const auto time = elapsed_.elapsed();
    const int before = active_.size();
    active_.erase(std::remove_if(active_.begin(), active_.end(), [&](const Notice &notice) {
        return time >= notice.expires || notice.event.start.msecsTo(now) >= notificationMs;
    }), active_.end());
    bool changedList = active_.size() != before;
    if (changedList && active_.isEmpty())
        buzzer_.stopEvent();

    for (auto it = checked_.begin(); it != checked_.end();) {
        if (time >= it.value())
            it = checked_.erase(it);
        else
            ++it;
    }
    const bool newGroup = active_.isEmpty();
    for (const auto &event : candidates) {
        const auto age = event.start.msecsTo(now);
        const auto key = qMakePair(event.calendarId, event.id);
        if (!store_ || event.allDay || !event.canNotify || event.calendarId.isEmpty() ||
            event.id.isEmpty() || !event.start.isValid() || age < 0 || age >= notificationMs ||
            checked_.contains(key))
            continue;
        checked_.insert(key, time + notificationMs);
        if (store_->claimNotification(event)) {
            active_.append({event, time + notificationMs - age});
            changedList = true;
        }
    }
    if (newGroup && visible())
        buzzer_.playEventPattern();
    if (changedList) {
        std::stable_sort(active_.begin(), active_.end(), [](const Notice &a, const Notice &b) {
            return a.event.start < b.event.start;
        });
        emit changed();
    }
}
