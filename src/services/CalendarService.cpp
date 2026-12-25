#include "CalendarService.h"
#include "../infrastructure/google/GoogleCalendarClient.h"

#include <QLocale>
#include <QSet>
#include <QStringList>
#include <utility>

namespace {
constexpr int syncIntervalSeconds = 15 * 60;

QDate rollingFirst(QDate today) { return today.addDays(-7); }
QDate rollingEnd(QDate today) { return today.addDays(31); }
}

CalendarService::CalendarService(QObject *parent) : QObject(parent) {}

void CalendarService::start(GoogleCalendarClient &client, CalendarStore *store,
                            const QString &calendarId, bool demo)
{
    client_ = &client;
    store_ = store;
    calendarId_ = calendarId;
    demo_ = demo;

    if (!demo_ && !calendarId_.isEmpty()) {
        cacheError_ = !store_ || !store_->load(calendarId_, rollingFirst(observedToday_),
                                                rollingEnd(observedToday_), rollingCache_);
        rebuildHomeEvents();
        showSelectedDay();
    }

    connect(&client, &GoogleCalendarClient::fetched, this, [this](const CalendarEvents &events) {
        const auto now = QDateTime::currentDateTimeUtc();
        auto updated = CalendarStore::snapshot(events, requestFirst_, requestEnd_, now);
        cacheError_ = !store_ || !store_->replace(calendarId_, updated);

        if (fetchingHome_) {
            for (auto day = updated.cbegin(); day != updated.cend(); ++day) {
                dayCache_.remove(day.key());
                cachedDays_.removeAll(day.key());
            }
            // Keep the displayed day if midnight moved it out of the rolling window.
            const auto oldDay = rollingCache_.constFind(selectedDay_);
            if (oldDay != rollingCache_.cend() && !updated.contains(selectedDay_))
                rememberDay(selectedDay_, oldDay.value());
            rollingCache_ = std::move(updated);
            homeError_.clear();
            if (rollingCache_.contains(selectedDay_))
                dayError_.clear();
            rebuildHomeEvents();
        } else {
            rememberDay(requestFirst_, updated.value(requestFirst_));
            if (rollingCache_.contains(requestFirst_)) {
                rollingCache_.insert(requestFirst_, updated.value(requestFirst_));
                rebuildHomeEvents();
            }
            if (requestFirst_ == selectedDay_)
                dayError_.clear();
        }
        if (selectedDay_ >= requestFirst_ && selectedDay_ < requestEnd_)
            showSelectedDay();
        processQueue();
    });
    connect(&client, &GoogleCalendarClient::failed, this, [this](const QString &message) {
        if (fetchingHome_)
            homeError_ = message;
        else if (requestFirst_ == selectedDay_)
            dayError_ = message;
        processQueue();
    });

    connect(&tickTimer_, &QTimer::timeout, this, [this] {
        const auto day = QDate::currentDate();
        if (day != observedToday_) {
            observedToday_ = day;
            refresh();
        }
        updateHome();
        if (reportedStale_ != staleData())
            notifyStatus();
    });
    connect(&refreshTimer_, &QTimer::timeout, this, &CalendarService::refresh);
    tickTimer_.start(1000);
    refreshTimer_.start(syncIntervalSeconds * 1000);
    refresh();
}

QString CalendarService::selectedDate() const
{
    return QLocale::c().toString(selectedDay_, QStringLiteral("dd/MM/yyyy - dddd"));
}

const CalendarDaySnapshot *CalendarService::selectedSnapshot() const
{
    const auto browsed = dayCache_.constFind(selectedDay_);
    if (browsed != dayCache_.cend())
        return &browsed.value();
    const auto rolling = rollingCache_.constFind(selectedDay_);
    return rolling == rollingCache_.cend() ? nullptr : &rolling.value();
}

QString CalendarService::selectedError() const
{
    if (!dayError_.isEmpty())
        return dayError_;
    if (selectedDay_ >= rollingFirst(observedToday_) && selectedDay_ < rollingEnd(observedToday_))
        return homeError_;
    return {};
}

QDateTime CalendarService::lastSuccessfulSync() const
{
    const auto *snapshot = selectedSnapshot();
    return snapshot ? snapshot->syncedAt : QDateTime();
}

bool CalendarService::staleData() const
{
    const auto *snapshot = selectedSnapshot();
    if (!snapshot)
        return false;
    return !snapshot->refreshedThisRun || !selectedError().isEmpty() ||
        snapshot->syncedAt.secsTo(QDateTime::currentDateTimeUtc()) >= syncIntervalSeconds;
}

QString CalendarService::calendarStatus() const
{
    if (demo_)
        return model_.rowCount() == 0 ? QStringLiteral("No events") : QString();
    if (calendarId_.isEmpty())
        return QStringLiteral("Calendar is not configured.");

    QStringList lines;
    const auto syncedAt = lastSuccessfulSync();
    if (syncedAt.isValid()) {
        const auto stamp = QLocale::c().toString(syncedAt.toLocalTime(), QStringLiteral("dd/MM/yyyy HH:mm"));
        lines.append(staleData() ? QStringLiteral("Cached · last synced %1").arg(stamp)
                                 : QStringLiteral("Last synced %1").arg(stamp));
    }
    const auto error = selectedError();
    if (!error.isEmpty())
        lines.append(error);
    else if (!syncedAt.isValid() && client_ && client_->busy())
        lines.append(QStringLiteral("Loading calendar…"));
    else if (model_.rowCount() == 0)
        lines.append(QStringLiteral("No events"));
    if (cacheError_)
        lines.append(QStringLiteral("Calendar cache unavailable."));
    return lines.join(QLatin1Char('\n'));
}

void CalendarService::previousDay() { selectDay(selectedDay_.addDays(-1)); }
void CalendarService::today() { selectDay(QDate::currentDate()); }
void CalendarService::nextDay() { selectDay(selectedDay_.addDays(1)); }

void CalendarService::selectDay(QDate day)
{
    if (!day.isValid())
        return;

    if (selectedDay_ != day)
        dayError_.clear();
    selectedDay_ = day;
    if (!demo_ && !selectedSnapshot() && store_ && !calendarId_.isEmpty()) {
        CalendarSnapshots cached;
        if (store_->load(calendarId_, day, day.addDays(1), cached)) {
            if (cached.contains(day))
                rememberDay(day, cached.value(day));
        } else {
            cacheError_ = true;
        }
    }

    const bool alreadyFetching = client_ && client_->busy() &&
        day >= requestFirst_ && day < requestEnd_;
    const auto *snapshot = selectedSnapshot();
    const bool inRollingWindow = day >= rollingFirst(observedToday_) && day < rollingEnd(observedToday_);
    const bool fresh = snapshot && !staleData();
    queuedDay_ = !demo_ && !alreadyFetching && !fresh && (!inRollingWindow || !snapshot)
        ? day : QDate();
    showSelectedDay();
    emit dateChanged();
    processQueue();
}

void CalendarService::rememberDay(QDate day, const CalendarDaySnapshot &snapshot)
{
    cachedDays_.removeAll(day);
    cachedDays_.append(day);
    dayCache_.insert(day, snapshot);
    if (cachedDays_.size() > 14)
        dayCache_.remove(cachedDays_.takeFirst());
}

void CalendarService::showSelectedDay()
{
    if (demo_) {
        model_.setEvents(demoEvents(selectedDay_, selectedDay_.addDays(1)));
    } else {
        const auto *snapshot = selectedSnapshot();
        model_.setEvents(snapshot ? snapshot->events : CalendarEvents{});
    }
}

void CalendarService::rebuildHomeEvents()
{
    // Cross-midnight events occur in multiple day snapshots. Keep one copy per event ID.
    homeEvents_.clear();
    QSet<QString> seen;
    for (auto date = rollingFirst(observedToday_); date < rollingEnd(observedToday_); date = date.addDays(1)) {
        const auto day = rollingCache_.constFind(date);
        if (day == rollingCache_.cend())
            continue;
        for (const auto &event : day->events) {
            if (!event.id.isEmpty() && seen.contains(event.id))
                continue;
            if (!event.id.isEmpty())
                seen.insert(event.id);
            homeEvents_.append(event);
        }
    }
    updateHome();
}

void CalendarService::updateHome()
{
    const auto selection = selectCalendarEvents(homeEvents_, QDateTime::currentDateTime());
    const auto title = [](const CalendarEvent *event) {
        return event ? event->title : QString();
    };
    const auto time = [](const CalendarEvent *event) {
        return event ? calendarTimeRange(*event) : QString();
    };
    const auto currentTitle = title(selection.current);
    const auto currentTime = time(selection.current);
    const auto upcomingTitle = title(selection.upcoming);
    const auto upcomingTime = time(selection.upcoming);
    if (currentTitle_ == currentTitle && currentTime_ == currentTime &&
        upcomingTitle_ == upcomingTitle && upcomingTime_ == upcomingTime)
        return;
    currentTitle_ = currentTitle;
    currentTime_ = currentTime;
    upcomingTitle_ = upcomingTitle;
    upcomingTime_ = upcomingTime;
    emit eventsChanged();
}

void CalendarService::refresh()
{
    if (demo_) {
        homeEvents_ = demoEvents(rollingFirst(observedToday_), rollingEnd(observedToday_));
        updateHome();
        showSelectedDay();
        notifyStatus();
        return;
    }
    if (calendarId_.isEmpty() || !client_)
        return;
    if (!client_->busy() || !fetchingHome_ || requestFirst_ != rollingFirst(observedToday_))
        homeQueued_ = true;
    const bool alreadyFetching = client_->busy() &&
        selectedDay_ >= requestFirst_ && selectedDay_ < requestEnd_;
    queuedDay_ = alreadyFetching ? QDate() : selectedDay_;
    processQueue();
}

void CalendarService::processQueue()
{
    if (demo_ || calendarId_.isEmpty() || !client_ || client_->busy()) {
        notifyStatus();
        return;
    }
    if (homeQueued_) {
        homeQueued_ = false;
        fetchingHome_ = true;
        requestFirst_ = rollingFirst(observedToday_);
        requestEnd_ = rollingEnd(observedToday_);
        if (queuedDay_ >= requestFirst_ && queuedDay_ < requestEnd_)
            queuedDay_ = {};
        client_->fetch(calendarId_, requestFirst_, requestEnd_);
    } else if (queuedDay_.isValid()) {
        fetchingHome_ = false;
        requestFirst_ = queuedDay_;
        queuedDay_ = {};
        requestEnd_ = requestFirst_.addDays(1);
        client_->fetch(calendarId_, requestFirst_, requestEnd_);
    }
    notifyStatus();
}

void CalendarService::notifyStatus()
{
    reportedStale_ = staleData();
    emit statusChanged();
}

CalendarEvents CalendarService::demoEvents(QDate first, QDate endExclusive) const
{
    CalendarEvents events;
    const auto now = QDateTime::currentDateTime();
    for (auto date = first; date < endExclusive; date = date.addDays(1)) {
        const QDateTime start(date, QTime(date == now.date() ? now.time().hour() : 9, 0));
        events.append({{}, QStringLiteral("Office"), start, start.addSecs(3600)});
        events.append({{}, QStringLiteral("Commute"), start.addSecs(3600), start.addSecs(5400)});
    }
    return events;
}
