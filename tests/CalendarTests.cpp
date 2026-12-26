#include "models/CalendarModel.h"
#include "infrastructure/google/GoogleAuth.h"
#include "infrastructure/google/GoogleCalendarClient.h"
#include "infrastructure/storage/CalendarStore.h"
#include "infrastructure/storage/Database.h"
#include "services/CalendarService.h"
#include "services/EventNotifications.h"
#include "services/AlarmService.h"
#include "infrastructure/storage/AlarmRepository.h"
#include "infrastructure/hardware/BuzzerController.h"

#include <QBuffer>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQueue>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QtTest>

class CalendarTests : public QObject {
    Q_OBJECT

private slots:
    void parsesRecurringInstanceWithOffset();
    void parsesOffsetFreeTimeInEventZone();
    void parsesMultiDayEventWithExclusiveEnd();
    void skipsCancelledAndInvalidEvents();
    void choosesTimedOverlapAndTransitionsAtExclusiveEnd();
    void includesOvernightEventsAndHandlesMissingUpcoming();
    void prioritizesAllDayRowsWithoutMutatingInput();
    void refreshesAndPaginatesWithOneRequestInFlight();
    void stopsRetryingAndAllowsLaterFetch();
    void refreshReplacesOnlyRequestedDays();
    void failedCacheWriteRollsBack();
    void restartShowsCacheWithoutCredentials();
    void findsWakeupFromOvernightOfflineEvent();
    void discoversReadableCalendarsAndKeepsFailedCache();
    void notificationsRespectEligibilityDeduplicationAndAlarmPriority();
};

namespace {
QJsonObject json(const QByteArray &input)
{
    return QJsonDocument::fromJson(input).object();
}
QDateTime utc(const char *value)
{
    return QDateTime::fromString(QString::fromLatin1(value), Qt::ISODate);
}

class FixtureReply : public QNetworkReply {
public:
    FixtureReply(const QNetworkRequest &request, int status, const QByteArray &body, QObject *parent)
        : QNetworkReply(parent)
    {
        buffer_.setData(body);
        buffer_.open(QIODevice::ReadOnly);
        setUrl(request.url());
        setRequest(request);
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, status);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(0, this, [this] {
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return buffer_.bytesAvailable() + QNetworkReply::bytesAvailable(); }

protected:
    qint64 readData(char *data, qint64 maxSize) override { return buffer_.read(data, maxSize); }

private:
    QBuffer buffer_;
};

class FixtureNetwork : public QNetworkAccessManager {
public:
    QQueue<QPair<int, QByteArray>> responses;
    QList<QNetworkRequest> requests;
    QList<Operation> operations;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request, QIODevice *) override
    {
        requests.append(request);
        operations.append(op);
        const auto response = responses.isEmpty() ? qMakePair(500, QByteArray()) : responses.dequeue();
        return new FixtureReply(request, response.first, response.second, this);
    }
};

bool writeExpiredToken(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
        file.write(R"({
            "token":"fixture-expired", "refresh_token":"fixture-refresh",
            "client_id":"fixture-client", "client_secret":"fixture-secret",
            "expiry":"2001-01-01T00:00:00.000000Z",
            "scopes":["https://www.googleapis.com/auth/calendar.readonly"]
        })") > 0;
}
}

void CalendarTests::parsesRecurringInstanceWithOffset()
{
    const auto event = parseCalendarEvent(json(R"({
        "id":"weekly_20261225", "recurringEventId":"weekly", "summary":"Planning",
        "start":{"dateTime":"2026-12-25T09:00:00+05:30"},
        "end":{"dateTime":"2026-12-25T10:00:00+05:30"}
    })"), QTimeZone("UTC"));
    QVERIFY(event.has_value());
    QCOMPARE(event->start.toUTC(), utc("2026-12-25T03:30:00Z"));
    QCOMPARE(event->title, QStringLiteral("Planning"));
    QVERIFY(!event->allDay);
}

void CalendarTests::parsesOffsetFreeTimeInEventZone()
{
    const auto event = parseCalendarEvent(json(R"({
        "start":{"dateTime":"2026-12-25T09:00:00","timeZone":"America/New_York"},
        "end":{"dateTime":"2026-12-25T10:00:00","timeZone":"America/New_York"}
    })"), QTimeZone("UTC"));
    QVERIFY(event.has_value());
    QCOMPARE(event->start.toUTC(), utc("2026-12-25T14:00:00Z"));
    QCOMPARE(event->title, QStringLiteral("(Untitled event)"));
}

void CalendarTests::parsesMultiDayEventWithExclusiveEnd()
{
    const auto event = parseCalendarEvent(json(R"({
        "start":{"date":"2026-12-25"}, "end":{"date":"2026-12-27"}
    })"), QTimeZone("Asia/Kolkata"));
    QVERIFY(event.has_value());
    QVERIFY(event->allDay);
    QCOMPARE(event->start.toUTC(), utc("2026-12-24T18:30:00Z"));
    QVERIFY(overlapsCalendarDays(*event, QDate(2026, 12, 26), QDate(2026, 12, 27)));
    QVERIFY(!overlapsCalendarDays(*event, QDate(2026, 12, 27), QDate(2026, 12, 28)));
    QCOMPARE(calendarTimeRange(*event), QStringLiteral("All day"));
}

void CalendarTests::skipsCancelledAndInvalidEvents()
{
    const QTimeZone zone("UTC");
    QVERIFY(!parseCalendarEvent(json(R"({"status":"cancelled","id":"old"})"), zone));
    QVERIFY(!parseCalendarEvent(json(R"({"start":{"date":"2026-12-25"}})"), zone));
    QVERIFY(!parseCalendarEvent(json(R"({
        "start":{"date":"2026-12-25"}, "end":{"date":"2026-12-24"}
    })"), zone));
}

void CalendarTests::choosesTimedOverlapAndTransitionsAtExclusiveEnd()
{
    const CalendarEvents events{
        {"day", "Holiday", utc("2026-12-25T00:00:00Z"), utc("2026-12-26T00:00:00Z"), true},
        {"work", "Work", utc("2026-12-25T08:00:00Z"), utc("2026-12-25T12:00:00Z")},
        {"call", "Call", utc("2026-12-25T09:00:00Z"), utc("2026-12-25T10:00:00Z")},
        {"lunch", "Lunch", utc("2026-12-25T12:00:00Z"), utc("2026-12-25T13:00:00Z")}
    };
    auto chosen = selectCalendarEvents(events, utc("2026-12-25T09:00:00Z"));
    QCOMPARE(chosen.current, &events[2]);
    QCOMPARE(chosen.upcoming, &events[3]);
    chosen = selectCalendarEvents(events, utc("2026-12-25T10:00:00Z"));
    QCOMPARE(chosen.current, &events[1]);
    chosen = selectCalendarEvents(events, utc("2026-12-25T12:00:00Z"));
    QCOMPARE(chosen.current, &events[3]);
    QVERIFY(!chosen.upcoming);
}

void CalendarTests::includesOvernightEventsAndHandlesMissingUpcoming()
{
    const CalendarEvents events{
        {"night", "Night", utc("2026-12-25T23:30:00Z"), utc("2026-12-26T01:30:00Z")}
    };
    const auto midnight = utc("2026-12-26T00:00:00Z");
    QVERIFY(overlapsCalendarDays(events.first(), QDate(2026, 12, 26), QDate(2026, 12, 27)));
    QCOMPARE(selectCalendarEvents(events, midnight).current, &events.first());
    QVERIFY(!selectCalendarEvents(events, midnight).upcoming);
    QVERIFY(!selectCalendarEvents({}, midnight).current);
    QVERIFY(!selectCalendarEvents(events, utc("2026-12-26T01:30:00Z")).current);
}

void CalendarTests::prioritizesAllDayRowsWithoutMutatingInput()
{
    const CalendarEvents events{
        {"call", "Call", utc("2026-12-25T09:00:00Z"), utc("2026-12-25T10:00:00Z")},
        {"day", "Holiday", utc("2026-12-25T00:00:00Z"), utc("2026-12-26T00:00:00Z"), true}
    };
    CalendarModel model;
    model.setEvents(events);
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, 0), Qt::UserRole + 1).toString(), QStringLiteral("Holiday"));
    QCOMPARE(model.data(model.index(0, 0), Qt::UserRole + 2).toString(), QStringLiteral("All day"));
    QCOMPARE(events.first().title, QStringLiteral("Call"));
}

void CalendarTests::refreshesAndPaginatesWithOneRequestInFlight()
{
    QTemporaryDir config;
    QVERIFY(config.isValid());
    const auto tokenPath = config.filePath(QStringLiteral("token.json"));
    QVERIFY(writeExpiredToken(tokenPath));

    FixtureNetwork network;
    network.responses.enqueue({200, R"({"access_token":"fixture-access","expires_in":3600})"});
    network.responses.enqueue({200, R"({
        "timeZone":"UTC","nextPageToken":"page+2/=",
        "items":[{"id":"day","summary":"Holiday",
                  "start":{"date":"2026-12-25"},"end":{"date":"2026-12-26"}}]
    })"});
    network.responses.enqueue({200, R"({
        "timeZone":"UTC",
        "items":[{"id":"cancelled","status":"cancelled"},
                 {"id":"next","summary":"Next",
                  "start":{"date":"2026-12-26"},"end":{"date":"2026-12-27"}}]
    })"});
    GoogleAuth auth(network, config.path());
    GoogleCalendarClient client(network, auth);
    CalendarEvents events;
    bool completed = false;
    connect(&client, &GoogleCalendarClient::fetched, this, [&](const CalendarEvents &result) {
        events = result;
        completed = true;
    });
    QSignalSpy errors(&client, &GoogleCalendarClient::failed);
    client.fetch(QStringLiteral("fixture+name@example.com"), QDate(2026, 12, 25), QDate(2026, 12, 27));
    client.fetch(QStringLiteral("duplicate"), QDate(2026, 12, 25), QDate(2026, 12, 27));
    QTRY_VERIFY(completed);
    QCOMPARE(errors.count(), 0);
    QCOMPARE(events.size(), 2);
    QCOMPARE(network.operations.size(), 3);
    QCOMPARE(network.operations[0], QNetworkAccessManager::PostOperation);
    QCOMPARE(network.operations[1], QNetworkAccessManager::GetOperation);
    QCOMPARE(network.operations[2], QNetworkAccessManager::GetOperation);
    QCOMPARE(network.requests[1].rawHeader("Authorization"), QByteArray("Bearer fixture-access"));
    const QUrlQuery page(network.requests[2].url());
    QCOMPARE(page.queryItemValue("pageToken", QUrl::FullyDecoded), QStringLiteral("page+2/="));
    QFile token(tokenPath);
    QVERIFY(token.open(QIODevice::ReadOnly));
    QVERIFY(!(token.permissions() & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
    const auto saved = json(token.readAll());
    QCOMPARE(saved.value("refresh_token").toString(), QStringLiteral("fixture-refresh"));
    QCOMPARE(saved.value("token").toString(), QStringLiteral("fixture-access"));
}

void CalendarTests::stopsRetryingAndAllowsLaterFetch()
{
    QTemporaryDir config;
    QVERIFY(config.isValid());
    QVERIFY(writeExpiredToken(config.filePath(QStringLiteral("token.json"))));

    FixtureNetwork network;
    network.responses.enqueue({200, R"({"access_token":"fixture-access","expires_in":3600})"});
    network.responses.enqueue({503, "{}"});
    network.responses.enqueue({503, "{}"});
    network.responses.enqueue({503, "{}"});
    network.responses.enqueue({200, R"({"timeZone":"UTC","items":[]})"});
    GoogleAuth auth(network, config.path());
    GoogleCalendarClient client(network, auth);
    QSignalSpy errors(&client, &GoogleCalendarClient::failed);
    const QDate day(2026, 12, 25);
    client.fetch(QStringLiteral("primary"), day, day.addDays(1));
    QTRY_COMPARE_WITH_TIMEOUT(errors.count(), 1, 4500);
    QCOMPARE(network.requests.size(), 4);
    QVERIFY(!client.busy());

    bool completed = false;
    connect(&client, &GoogleCalendarClient::fetched, this, [&](const CalendarEvents &events) {
        completed = events.isEmpty();
    });
    client.fetch(QStringLiteral("primary"), day, day.addDays(1));
    QTRY_VERIFY(completed);
    QCOMPARE(network.requests.size(), 5);
}

void CalendarTests::refreshReplacesOnlyRequestedDays()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto path = folder.filePath("chloe.sqlite3");
    const auto first = QDate(2026, 12, 25);
    const auto second = first.addDays(1);
    const auto end = second.addDays(1);
    const auto stamp = utc("2026-12-25T00:00:00Z");
    const QTimeZone zone("Asia/Kolkata");
    const CalendarEvent event{"multi-day", "Holiday", first.startOfDay(zone),
                              end.startOfDay(zone), true};
    {
        Database db;
        QVERIFY(db.open(path));
        QSqlQuery migration(db.connection());
        QVERIFY(migration.exec("PRAGMA user_version"));
        QVERIFY(migration.next());
        QCOMPARE(migration.value(0).toInt(), 5);
        migration.finish();
        CalendarStore store(db);
        QVERIFY(store.replace("calendar", CalendarStore::snapshot({event}, first, end, stamp)));
        QVERIFY(store.replace("other", CalendarStore::snapshot({event}, first, end, stamp)));
    }

    Database db;
    QVERIFY(db.open(path));
    CalendarStore store(db);
    const auto newer = stamp.addSecs(900);
    QVERIFY(store.replace("calendar", CalendarStore::snapshot({}, first, second, newer)));
    CalendarSnapshots days;
    QVERIFY(store.load("calendar", first, end, days));
    QCOMPARE(days.size(), 2);
    QVERIFY(days.value(first).events.isEmpty());
    QCOMPARE(days.value(first).syncedAt, newer);
    QCOMPARE(days.value(second).syncedAt, stamp);
    const auto preserved = days.value(second).events;
    QCOMPARE(preserved.size(), 1);
    QCOMPARE(preserved.first().start.timeZone().id(), zone.id());
    QCOMPARE(preserved.first().end.date(), end);
    QVERIFY(!days.value(second).refreshedThisRun);
    QVERIFY(store.load("other", first, end, days));
    QCOMPARE(days.value(first).events.size(), 1);
}

void CalendarTests::failedCacheWriteRollsBack()
{
    Database db;
    QVERIFY(db.open(":memory:"));
    CalendarStore store(db);
    const auto first = QDate(2026, 12, 25);
    const auto end = first.addDays(2);
    const auto stamp = utc("2026-12-25T00:00:00Z");
    const CalendarEvent event{"event", "Holiday", stamp, stamp.addDays(2), true};
    QVERIFY(store.replace("calendar", CalendarStore::snapshot({event}, first, end, stamp)));
    QSqlQuery fault(db.connection());
    QVERIFY(fault.exec("CREATE TRIGGER reject_event BEFORE INSERT ON calendar_events "
                       "WHEN NEW.title = 'reject' BEGIN SELECT RAISE(ABORT, 'fixture'); END"));
    auto updated = CalendarStore::snapshot({}, first, end, stamp.addSecs(900));
    auto rejected = event;
    rejected.title = "reject";
    updated[first.addDays(1)].events.append(rejected);
    QVERIFY(!store.replace("calendar", updated));

    CalendarSnapshots days;
    QVERIFY(store.load("calendar", first, end, days));
    for (auto day = first; day < end; day = day.addDays(1)) {
        const auto snapshot = days.value(day);
        QCOMPARE(snapshot.events.size(), 1);
        QCOMPARE(snapshot.events.first().title, event.title);
        QCOMPARE(snapshot.syncedAt, stamp);
    }
}

void CalendarTests::restartShowsCacheWithoutCredentials()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto path = folder.filePath("chloe.sqlite3");
    const auto today = QDate::currentDate();
    const auto stamp = QDateTime::currentDateTimeUtc().addSecs(-3600);
    const CalendarEvent event{"cached", "Cached event", today.startOfDay(), today.addDays(1).startOfDay(), true};
    {
        Database db;
        QVERIFY(db.open(path));
        CalendarStore store(db);
        QVERIFY(store.replace("calendar", CalendarStore::snapshot({event}, today, today.addDays(1), stamp)));
    }

    Database db;
    QVERIFY(db.open(path));
    CalendarStore store(db);
    FixtureNetwork network;
    GoogleAuth auth(network, folder.path());
    GoogleCalendarClient client(network, auth);
    CalendarService service;
    service.start(client, &store, "calendar", false);
    QCOMPARE(service.currentTitle(), event.title);
    QCOMPARE(service.dayModel()->rowCount(), 1);
    QCOMPARE(service.lastSuccessfulSync(), stamp);
    QVERIFY(service.staleData());
    QTRY_VERIFY(!client.busy());
    QCOMPARE(network.requests.size(), 0);
    QCOMPARE(service.currentTitle(), event.title);
    QCOMPARE(service.dayModel()->rowCount(), 1);
    QVERIFY(service.calendarStatus().contains("last synced"));
}

void CalendarTests::discoversReadableCalendarsAndKeepsFailedCache()
{
    QTemporaryDir folder;
    QVERIFY(writeExpiredToken(folder.filePath("token.json")));
    FixtureNetwork network;
    network.responses.enqueue({200, R"({"access_token":"fixture-access","expires_in":3600})"});
    network.responses.enqueue({200, R"({"nextPageToken":"next","items":[
        {"id":"first","summaryOverride":"Work","summary":"Work default","primary":true,"accessRole":"owner"},
        {"id":"busy-only","summary":"Busy","accessRole":"freeBusyReader"}]})"});
    network.responses.enqueue({200, R"({"items":[{"id":"second","summary":"Family","accessRole":"reader"}]})"});
    network.responses.enqueue({200, R"({"timeZone":"UTC","items":[]})"});
    network.responses.enqueue({403, R"({"error":{"message":"Fixture access denied"}})"});
    Database db;
    QVERIFY(db.open(":memory:"));
    CalendarStore store(db);
    const auto today = QDate::currentDate();
    const auto now = QDateTime::currentDateTimeUtc();
    const CalendarEvent cached{"cached", "Family cached event", today.startOfDay(),
                               today.addDays(1).startOfDay(), true};
    QVERIFY(store.replace("second", CalendarStore::snapshot({cached}, today, today.addDays(1), now)));
    GoogleAuth auth(network, folder.path());
    GoogleCalendarClient client(network, auth);
    CalendarService service;
    service.start(client, &store, "primary", false);
    QTRY_COMPARE(network.requests.size(), 5);
    QTRY_VERIFY(!client.busy());
    QCOMPARE(QUrlQuery(network.requests[2].url()).queryItemValue("pageToken"), QString("next"));
    QCOMPARE(service.calendars().size(), 2);
    service.chooseCalendar("second");
    QCOMPARE(service.dayModel()->rowCount(), 1);
    QCOMPARE(service.currentTitle(), QString());
    service.setPreferences("second", true, false);
    QCOMPARE(service.currentTitle(), cached.title);
    const auto calendars = store.calendars();
    QVERIFY(std::any_of(calendars.cbegin(), calendars.cend(), [](const CalendarInfo &info) {
        return info.id == "first" && info.name == "Work" && info.notify;
    }));
    QVERIFY(std::any_of(calendars.cbegin(), calendars.cend(), [](const CalendarInfo &info) {
        return info.id == "second" && info.home && !info.notify;
    }));
}

void CalendarTests::notificationsRespectEligibilityDeduplicationAndAlarmPriority()
{
    const auto declined = parseCalendarEvent(json(R"({
        "id":"declined","start":{"dateTime":"2026-12-25T09:00:00Z"},
        "end":{"dateTime":"2026-12-25T10:00:00Z"},
        "attendees":[{"self":true,"responseStatus":"declined"}]
    })"), QTimeZone::utc());
    QVERIFY(declined && !declined->canNotify);
    QTemporaryDir dir;
    const auto path = dir.filePath("notifications.sqlite3");
    const auto now = QDateTime::currentDateTimeUtc();
    const CalendarEvent first{"shared-id", "First", now.addSecs(-5), now.addSecs(500),
                              false, "first", "Work", true};
    auto second = first;
    second.calendarId = "second";
    auto expired = first;
    expired.id = "expired";
    expired.start = now.addSecs(-60);
    auto allDay = first;
    allDay.id = "all-day";
    allDay.allDay = true;
    {
        Database db;
        QVERIFY(db.open(path));
        CalendarStore store(db);
        AlarmRepository repo(db);
        class Probe final : public BuzzerOutput {
        public:
            bool active = false;
            void setActive(bool on) override { active = on; }
        };
        auto output = std::make_unique<Probe>();
        const auto *probe = output.get();
        BuzzerController buzzer(std::move(output));
        AlarmService alarm(repo, buzzer, [now] { return now; }, {}, QTimeZone::utc());
        QVERIFY(repo.save({0, 60, 0, true, now.date(), now.addSecs(-20).toMSecsSinceEpoch()}));
        AlarmSnapshot fixture;
        QVERIFY(repo.load(fixture));
        QVERIFY(repo.record(fixture.alarms.first(), now.date(), now.addSecs(-5).toMSecsSinceEpoch()));
        alarm.start();
        QVERIFY(alarm.ringing());
        QVERIFY(probe->active);
        EventNotifications notifications(buzzer, alarm);
        notifications.setStore(&store);
        notifications.evaluate({first, second, expired, allDay}, now);
        QCOMPARE(notifications.events().size(), 2);
        QVERIFY(!notifications.visible());
        buzzer.stopEvent();
        QVERIFY(probe->active);
        alarm.dismiss();
        QVERIFY(notifications.visible());
        QVERIFY(!probe->active);
        notifications.dismiss();
        notifications.evaluate({first, second}, now);
        QVERIFY(!notifications.visible());
    }
    Database db;
    QVERIFY(db.open(path));
    CalendarStore store(db);
    QVERIFY(!store.claimNotification(first));
    QVERIFY(!store.claimNotification(second));
    QVERIFY(store.claimNotification(expired));
    QVERIFY(store.claimNotification(allDay));
}


void CalendarTests::findsWakeupFromOvernightOfflineEvent()
{
    QTemporaryDir folder;
    Database db;
    QVERIFY(db.open(":memory:"));
    CalendarStore store(db);
    const auto date = QDate::currentDate().addDays(1);
    const auto end = date.startOfDay().addSecs(7 * 3600);
    const CalendarEvent event{"recurring-instance", "sLeEp", end.addSecs(-8 * 3600), end,
                              false, "sleep", "Sleep calendar", true};
    QVERIFY(store.saveCalendar({"sleep", "Sleep calendar"}));
    QVERIFY(store.replace("sleep", CalendarStore::snapshot({event}, date.addDays(-1),
                                                           date.addDays(1), QDateTime::currentDateTimeUtc())));
    FixtureNetwork network;
    GoogleAuth auth(network, folder.path());
    GoogleCalendarClient client(network, auth);
    CalendarService service;
    service.start(client, &store, {}, false);
    const auto events = service.wakeupEvents("sleep", "Sleep");
    QCOMPARE(events.size(), 1);
    QCOMPARE(events.value(event.id), end.toMSecsSinceEpoch());
    QVERIFY(service.wakeupEvents("other", "Sleep").isEmpty());
    QVERIFY(service.wakeupEvents("sleep", "Nap").isEmpty());
}
QTEST_GUILESS_MAIN(CalendarTests)
#include "CalendarTests.moc"
