#include "CalendarService.h"
#include "../infrastructure/google/GoogleCalendarClient.h"

#include <QLocale>
#include <QVariantMap>
#include <algorithm>
#include <utility>

namespace {
constexpr int refreshSeconds = 900;
QDate windowStart(QDate today) { return today.addDays(-7); }
QDate windowEnd(QDate today) { return today.addDays(31); }
}

CalendarService::CalendarService(QObject *parent) : QObject(parent) {}

void CalendarService::start(GoogleCalendarClient &client, CalendarStore *store,
                            const QString &calendarId, bool demo)
{
    client_ = &client;
    store_ = store;
    demo_ = demo;
    configured_ = calendarId;
    if (demo_) {
        entries_ = {{"demo-home", "Studio calendar", true, true, false},
                    {"demo-personal", "Personal projects and appointments", false, false, false}};
    } else {
        if (store_)
            entries_ = store_->calendars();
        if (configured_ == "primary") {
            for (const auto &entry : entries_)
                if (entry.primary)
                    configured_ = entry.id;
        }
        if (!configured_.isEmpty() && std::none_of(entries_.cbegin(), entries_.cend(), [this](const CalendarInfo &entry) {
                return entry.id == configured_;
            }))
            entries_.prepend({configured_, "Configured calendar", false, true, true});
        for (const auto &entry : entries_)
            load(entry.id, windowStart(observedToday_), windowEnd(observedToday_));
    }

    connect(&client, &GoogleCalendarClient::discovered, this, [this](const QVector<CalendarInfo> &found) {
        discovering_ = false;
        discoveryError_.clear();
        acceptCalendars(found);
        addRollingRequests();
        requestDay();
        pump();
    });
    connect(&client, &GoogleCalendarClient::fetched, this, [this](const CalendarEvents &events) {
        const auto request = std::exchange(active_, {});
        auto days = CalendarStore::snapshot(events, request.first, request.end, QDateTime::currentDateTimeUtc());
        if (store_ && !store_->replace(request.id, days))
            storageError_ = "Could not save the calendar cache.";
        auto &cache = caches_[request.id];
        for (auto it = days.cbegin(); it != days.cend(); ++it)
            cache.insert(it.key(), it.value());
        if (request.rolling) {
            for (auto it = cache.begin(); it != cache.end();) {
                if ((it.key() < request.first || it.key() >= request.end) && it.key() != selectedDay_)
                    it = cache.erase(it);
                else
                    ++it;
            }
        }
        errors_.remove(request.id);
        emit cachedEventsChanged();
        rebuildHome();
        if (selectedDay_ >= request.first && selectedDay_ < request.end)
            showDay();
        pump();
    });
    connect(&client, &GoogleCalendarClient::failed, this, [this](const QString &message) {
        if (discovering_) {
            discovering_ = false;
            discoveryError_ = message;
            addRollingRequests();
            requestDay();
        } else {
            errors_[active_.id] = message;
            active_ = {};
        }
        pump();
    });

    connect(&tickTimer_, &QTimer::timeout, this, [this] {
        const auto today = QDate::currentDate();
        if (today != observedToday_) {
            observedToday_ = today;
            refresh();
        }
        model_.setNow(QDateTime::currentDateTimeUtc());
        updateHome();
        if (reportedStale_ != staleData()) {
            reportedStale_ = staleData();
            emit statusChanged();
        }
    });
    connect(&refreshTimer_, &QTimer::timeout, this, &CalendarService::refresh);
    tickTimer_.start(1000);
    refreshTimer_.start(refreshSeconds * 1000);
    rebuildHome();
    showDay();
    emit calendarsChanged();
    emit cachedEventsChanged();
    refresh();
}

void CalendarService::acceptCalendars(const QVector<CalendarInfo> &found)
{
    auto old = entries_;
    if (store_) {
        for (const auto &saved : store_->calendars()) {
            if (std::none_of(old.cbegin(), old.cend(), [&saved](const CalendarInfo &entry) { return entry.id == saved.id; }))
                old.append(saved);
        }
    }
    auto updated = found;
    if (configured_ == "primary") {
        for (const auto &entry : found) {
            if (entry.primary) {
                if (store_ && !store_->movePrimaryCache(entry.id))
                    storageError_ = "Could not migrate the primary calendar cache.";
                if (caches_.contains("primary") && !caches_.contains(entry.id)) {
                    auto alias = caches_.take("primary");
                    for (auto &day : alias)
                        for (auto &event : day.events)
                            event.calendarId = entry.id;
                    caches_.insert(entry.id, alias);
                }
                if (selected_ == "primary")
                    selected_ = entry.id;
                configured_ = entry.id;
                break;
            }
        }
    }
    if (!configured_.isEmpty() && std::none_of(updated.cbegin(), updated.cend(), [this](const CalendarInfo &entry) {
            return entry.id == configured_;
        }))
        updated.prepend({configured_, "Configured calendar"});
    for (auto &entry : updated) {
        const auto oldEntry = std::find_if(old.cbegin(), old.cend(), [&](const CalendarInfo &candidate) {
            return candidate.id == entry.id || (entry.id == configured_ && candidate.id == "primary");
        });
        entry.home = oldEntry != old.cend() ? oldEntry->home : entry.id == configured_;
        entry.notify = oldEntry != old.cend() ? oldEntry->notify : entry.id == configured_;
        if (store_ && !store_->saveCalendar(entry))
            storageError_ = "Could not save calendar preferences.";
        if (!caches_.contains(entry.id))
            load(entry.id, windowStart(observedToday_), windowEnd(observedToday_));
    }
    entries_ = updated;
    emit cachedEventsChanged();
    if (!selected_.isEmpty() && std::none_of(entries_.cbegin(), entries_.cend(), [this](const CalendarInfo &entry) {
            return entry.id == selected_;
        })) {
        selected_.clear();
        emit selectionChanged();
    }
    rebuildHome();
    showDay();
    emit calendarsChanged();
}

void CalendarService::load(const QString &id, QDate first, QDate end)
{
    if (!store_)
        return;
    CalendarSnapshots days;
    if (!store_->load(id, first, end, days)) {
        storageError_ = "Could not read the calendar cache.";
        return;
    }
    for (auto it = days.cbegin(); it != days.cend(); ++it)
        caches_[id].insert(it.key(), it.value());
}

QString CalendarService::selectedDate() const
{
    return QLocale::c().toString(selectedDay_, QStringLiteral("ddd, d MMM yyyy"));
}

QVariantList CalendarService::calendars() const
{
    QVariantList result;
    for (const auto &entry : entries_)
        result.append(QVariantMap{{"id", entry.id}, {"name", entry.name}, {"home", entry.home}, {"notify", entry.notify}});
    return result;
}

QString CalendarService::monthTitle(int offset) const
{
    return QLocale::c().toString(selectedDay_.addMonths(offset), QStringLiteral("MMMM yyyy"));
}

QVariantList CalendarService::monthDays(int offset) const
{
    const auto date = selectedDay_.addMonths(offset);
    const QDate first(date.year(), date.month(), 1);
    QVariantList days;
    for (int i = 0; i < 42; ++i) {
        const auto day = first.addDays(i - first.dayOfWeek() + 1);
        days.append(QVariantMap{{"text", QString::number(day.day())}, {"iso", day.toString(Qt::ISODate)},
            {"inMonth", day.month() == first.month()}, {"selected", day == selectedDay_}});
    }
    return days;
}

void CalendarService::previousDay() { selectDay(selectedDay_.addDays(-1)); }
void CalendarService::today() { selectDay(QDate::currentDate()); }
void CalendarService::nextDay() { selectDay(selectedDay_.addDays(1)); }
void CalendarService::chooseDate(const QString &iso) { selectDay(QDate::fromString(iso, Qt::ISODate)); }

void CalendarService::selectDay(QDate day)
{
    if (!day.isValid())
        return;
    selectedDay_ = day;
    requestDay();
    showDay();
    emit dateChanged();
    pump();
}

void CalendarService::chooseCalendar(const QString &id)
{
    if (id == selected_ || (!id.isEmpty() && std::none_of(entries_.cbegin(), entries_.cend(),
            [&](const CalendarInfo &entry) { return entry.id == id; })))
        return;
    selected_ = id;
    emit selectionChanged();
    requestDay();
    showDay();
    pump();
}

void CalendarService::setPreferences(const QString &id, bool home, bool notify)
{
    for (auto &entry : entries_) {
        if (entry.id != id)
            continue;
        auto updated = entry;
        updated.home = home;
        updated.notify = notify;
        if (!demo_ && (!store_ || !store_->saveCalendar(updated))) {
            storageError_ = "Could not save calendar preferences.";
        } else {
            entry = updated;
            rebuildHome();
        }
        emit calendarsChanged();
        emit statusChanged();
        break;
    }
}

void CalendarService::showDay()
{
    CalendarEvents events;
    for (const auto &entry : entries_) {
        if (!selected_.isEmpty() && selected_ != entry.id)
            continue;
        auto day = demo_ ? demoEvents(selectedDay_, entry) : caches_.value(entry.id).value(selectedDay_).events;
        for (auto &event : day) {
            event.calendarName = entry.name;
            events.append(event);
        }
    }
    model_.setEvents(std::move(events));
}

void CalendarService::rebuildHome()
{
    homeEvents_.clear();
    for (const auto &entry : entries_) {
        if (!entry.home)
            continue;
        QSet<QString> seen;
        for (auto day = observedToday_.addDays(-1); day < windowEnd(observedToday_); day = day.addDays(1)) {
            const auto events = demo_ ? demoEvents(day, entry) : caches_.value(entry.id).value(day).events;
            for (const auto &event : events) {
                if (!event.id.isEmpty() && seen.contains(event.id))
                    continue;
                if (!event.id.isEmpty())
                    seen.insert(event.id);
                homeEvents_.append(event);
            }
        }
    }
    updateHome();
}

void CalendarService::updateHome()
{
    const auto selection = selectCalendarEvents(homeEvents_, QDateTime::currentDateTimeUtc());
    const auto title = [](const CalendarEvent *event) { return event ? event->title : QString(); };
    const auto time = [](const CalendarEvent *event) { return event ? calendarTimeRange(*event) : QString(); };
    const auto current = title(selection.current);
    const auto upcoming = title(selection.upcoming);
    const auto currentTime = time(selection.current);
    const auto upcomingTime = time(selection.upcoming);
    if (current == currentTitle_ && upcoming == upcomingTitle_ &&
        currentTime == currentTime_ && upcomingTime == upcomingTime_)
        return;
    currentTitle_ = current;
    upcomingTitle_ = upcoming;
    currentTime_ = currentTime;
    upcomingTime_ = upcomingTime;
    emit eventsChanged();
}

QMap<QString, qint64> CalendarService::wakeupEvents(const QString &id, const QString &title) const
{
    QMap<QString, qint64> result;
    const auto catalog = std::find_if(entries_.cbegin(), entries_.cend(), [&](const CalendarInfo &entry) {
        return entry.id == id || (id == "primary" && entry.id == configured_ && entry.primary);
    });
    if (catalog == entries_.cend())
        return result;
    const auto cache = caches_.constFind(catalog->id);
    if (cache == caches_.cend())
        return result;
    const auto now = QDateTime::currentDateTimeUtc();
    for (auto date = observedToday_.addDays(-1); date < windowEnd(observedToday_); date = date.addDays(1)) {
        const auto day = cache->constFind(date);
        if (day == cache->cend())
            continue;
        for (const auto &event : day->events) {
            // Use the last occupied day as the authoritative snapshot for overnight events.
            if (!event.allDay && event.canNotify && !event.id.isEmpty() &&
                event.end.addMSecs(-1).toLocalTime().date() == date && event.end >= now.addSecs(-300) &&
                event.title.trimmed().compare(title, Qt::CaseInsensitive) == 0)
                result.insert(event.id, event.end.toMSecsSinceEpoch());
        }
    }
    return result;
}

CalendarEvents CalendarService::notificationEvents(const QDateTime &now) const
{
    CalendarEvents result;
    if (demo_)
        return result;
    for (const auto &entry : entries_) {
        if (!entry.notify)
            continue;
        const auto today = now.toLocalTime().date();
        for (const auto &day : {today.addDays(-1), today}) {
            const auto events = caches_.value(entry.id).value(day).events;
            for (auto event : events) {
                if (event.start.toLocalTime().date() != day || !event.canNotify || event.allDay)
                    continue;
                const auto age = event.start.msecsTo(now);
                if (age >= 0 && age < 60000) {
                    event.calendarId = entry.id;
                    event.calendarName = entry.name;
                    result.append(event);
                }
            }
        }
    }
    return result;
}

void CalendarService::refresh()
{
    if (demo_) {
        rebuildHome();
        showDay();
        return;
    }
    if (!client_ || client_->busy())
        return;
    if (!discoveryAge_.isValid() || discoveryAge_.elapsed() >= 3600000) {
        discoveryAge_.start();
        discovering_ = true;
        client_->discover();
        emit statusChanged();
        return;
    }
    addRollingRequests();
    requestDay();
    pump();
}

void CalendarService::addRollingRequests()
{
    queue_.clear();
    const auto append = [this](const QString &id) {
        queue_.append({id, windowStart(observedToday_), windowEnd(observedToday_), true});
    };
    for (const auto &entry : entries_)
        if (entry.id == configured_)
            append(entry.id);
    for (const auto &entry : entries_)
        if (entry.id != configured_)
            append(entry.id);
}

void CalendarService::requestDay()
{
    if (demo_ || !client_)
        return;
    for (int i = queue_.size() - 1; i >= 0; --i)
        if (!queue_.at(i).rolling)
            queue_.removeAt(i);
    for (const auto &entry : entries_) {
        if (!selected_.isEmpty() && selected_ != entry.id)
            continue;
        auto &cache = caches_[entry.id];
        if (!cache.contains(selectedDay_))
            load(entry.id, selectedDay_, selectedDay_.addDays(1));
        if (cache.size() > 48) {
            for (auto it = cache.begin(); it != cache.end();) {
                if (it.key() != selectedDay_ &&
                    (it.key() < windowStart(observedToday_) || it.key() >= windowEnd(observedToday_)))
                    it = cache.erase(it);
                else
                    ++it;
            }
        }
        const auto day = cache.value(selectedDay_);
        const bool covered = (active_.id == entry.id && selectedDay_ >= active_.first && selectedDay_ < active_.end) ||
            std::any_of(queue_.cbegin(), queue_.cend(), [&](const Request &r) {
                return r.id == entry.id && selectedDay_ >= r.first && selectedDay_ < r.end;
            });
        if (!covered && (!day.refreshedThisRun || day.syncedAt.secsTo(QDateTime::currentDateTimeUtc()) >= refreshSeconds))
            queue_.prepend({entry.id, selectedDay_, selectedDay_.addDays(1), false});
    }
}

void CalendarService::pump()
{
    if (!demo_ && client_ && !client_->busy() && !queue_.isEmpty()) {
        active_ = queue_.takeFirst();
        client_->fetch(active_.id, active_.first, active_.end);
    }
    reportedStale_ = staleData();
    emit statusChanged();
}

QDateTime CalendarService::lastSuccessfulSync() const
{
    QDateTime result;
    for (const auto &entry : entries_) {
        if (!selected_.isEmpty() && selected_ != entry.id)
            continue;
        const auto stamp = caches_.value(entry.id).value(selectedDay_).syncedAt;
        if (stamp.isValid() && (!result.isValid() || stamp < result))
            result = stamp;
    }
    return result;
}

bool CalendarService::staleData() const
{
    const auto now = QDateTime::currentDateTimeUtc();
    for (const auto &entry : entries_) {
        if (!selected_.isEmpty() && selected_ != entry.id)
            continue;
        const auto day = caches_.value(entry.id).value(selectedDay_);
        if (day.syncedAt.isValid() && (!day.refreshedThisRun || errors_.contains(entry.id) ||
                                      day.syncedAt.secsTo(now) >= refreshSeconds))
            return true;
    }
    return false;
}

QString CalendarService::calendarStatus() const
{
    if (!storageError_.isEmpty())
        return storageError_;
    if (!demo_ && !client_)
        return {};
    const auto sync = lastSuccessfulSync();
    const auto cachedInfo = sync.isValid() ? QStringLiteral(" · last synced %1")
        .arg(QLocale::c().toString(sync.toLocalTime(), QStringLiteral("MMM d, h:mm AP"))) : QString();
    if (!selected_.isEmpty() && errors_.contains(selected_))
        return errors_.value(selected_) + cachedInfo;
    if (discovering_ || !queue_.isEmpty() || (client_ && client_->busy()))
        return "Syncing calendars…";
    if (!discoveryError_.isEmpty() && entries_.isEmpty())
        return discoveryError_;
    if (selected_.isEmpty() && !errors_.isEmpty())
        return QStringLiteral("%1 calendar(s) unavailable").arg(errors_.size()) + cachedInfo;
    if (!discoveryError_.isEmpty())
        return QStringLiteral("Calendar discovery unavailable") + cachedInfo;
    if (staleData())
        return QStringLiteral("Showing cached events") + cachedInfo;
    if (model_.rowCount() == 0)
        return "No events for this day";
    return {};
}

CalendarEvents CalendarService::demoEvents(QDate day, const CalendarInfo &info) const
{
    const auto now = QDateTime::currentDateTime();
    const QDateTime start(day, QTime(day == now.date() ? now.time().hour() : 9, 0));
    if (info.primary)
        return {{"office", "Office", start, start.addSecs(3600), false, info.id, info.name},
                {"commute", "Commute", start.addSecs(3600), start.addSecs(5400), false, info.id, info.name},
                {"review", "Review the mechanical layout, prepare a checklist for the next assembly and document observations",
                             start.addSecs(7200), start.addSecs(9000), false, info.id, info.name}};
    return {{"personal", "Project planning", start.addSecs(1800), start.addSecs(4500), false, info.id, info.name},
            {"day", "Personal project day", day.startOfDay(), day.addDays(1).startOfDay(), true, info.id, info.name}};
}
