#include "infrastructure/hardware/BuzzerController.h"
#include "infrastructure/storage/AlarmRepository.h"
#include "infrastructure/storage/Database.h"
#include "services/AlarmSchedule.h"
#include "services/AlarmService.h"

#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

class AlarmTests : public QObject {
    Q_OBJECT

private slots:
    void convertsNoonMidnightAndDst();
    void recurringAndSimultaneousAlarms();
    void oneTimeEnableEditAndDelete();
    void recoveryWindowAndBackwardClock();
    void snoozeAndTimeoutUseMonotonicTime();
    void interruptedRingAndPersistedSnoozeRecover();
    void alarmPreemptsPomodoroAndRepeats();
    void migrationPreservesCalendarAndTasks();
    void calendarWakeupLifecycle();
};

namespace {
QDateTime utc(const char *value)
{
    return QDateTime::fromString(QString::fromLatin1(value), Qt::ISODate);
}

class Probe : public BuzzerOutput {
public:
    explicit Probe(QVector<bool> &edges) : edges_(edges) {}
    void setActive(bool active) override { edges_.append(active); }
private:
    QVector<bool> &edges_;
};

struct Fixture {
    Fixture(QDateTime time, const QString &path = QStringLiteral(":memory:"))
        : wall(time), repo(db), buzzer(std::make_unique<Probe>(edges)),
          service(repo, buzzer, [this] { return wall; }, [this] { return mono; }, QTimeZone::utc())
    {
        if (!db.open(path))
            qFatal("Could not open alarm fixture");
        service.start();
    }

    void step(qint64 ms)
    {
        wall = wall.addMSecs(ms);
        mono += ms;
        tick();
    }

    void tick() { QMetaObject::invokeMethod(&service, "evaluate"); }

    AlarmSnapshot snapshot()
    {
        AlarmSnapshot value;
        if (!repo.load(value))
            qFatal("Could not load alarm fixture");
        return value;
    }

    QDateTime wall;
    qint64 mono = 0;
    Database db;
    AlarmRepository repo;
    QVector<bool> edges;
    BuzzerController buzzer;
    AlarmService service;
};

qint64 ringingAlarm(Fixture &fixture)
{
    for (const auto &occurrence : fixture.snapshot().pending) {
        if (occurrence.state == AlarmState::Ringing)
            return occurrence.alarmId;
    }
    return 0;
}
}

void AlarmTests::convertsNoonMidnightAndDst()
{
    QCOMPARE(AlarmSchedule::from12Hour(12, 0, false), 0);
    QCOMPARE(AlarmSchedule::from12Hour(12, 0, true), 720);
    QCOMPARE(AlarmSchedule::from12Hour(11, 59, true), 1439);
    QCOMPARE(AlarmSchedule::from12Hour(0, 0, false), -1);
    QCOMPARE(AlarmSchedule::from12Hour(12, 60, true), -1);
    QCOMPARE(AlarmSchedule::timeText(0), QStringLiteral("12:00 AM"));
    QCOMPARE(AlarmSchedule::timeText(720), QStringLiteral("12:00 PM"));
    QCOMPARE(AlarmSchedule::timeText(1439), QStringLiteral("11:59 PM"));

    const QTimeZone zone("America/New_York");
    QVERIFY(zone.isValid());
    QVERIFY(!AlarmSchedule::onDate(QDate(2027, 3, 14), 150, zone).isValid());
    QCOMPARE(AlarmSchedule::onDate(QDate(2027, 11, 7), 90, zone),
             utc("2027-11-07T05:30:00Z"));
    Alarm monday;
    monday.weekdays = 1;
    QCOMPARE(AlarmSchedule::next(monday, utc("2027-01-03T23:59:00Z"), QTimeZone::utc()),
             utc("2027-01-04T00:00:00Z"));
}

void AlarmTests::recurringAndSimultaneousAlarms()
{
    Fixture f(utc("2027-01-03T23:59:50Z"));
    QVERIFY(f.service.save(0, 12, 0, false, 1));
    QVERIFY(f.service.save(0, 12, 0, false, 1));
    QVERIFY(f.service.save(0, 12, 0, false, 2));
    const auto alarms = f.snapshot().alarms;
    QCOMPARE(f.service.nextAlarm(), QStringLiteral("12:00 AM"));
    f.step(10000);
    QVERIFY(f.service.ringing());
    QCOMPARE(ringingAlarm(f), alarms.at(0).id);
    f.service.dismiss();
    QCOMPARE(ringingAlarm(f), alarms.at(1).id);
    f.service.dismiss();
    QVERIFY(!f.service.ringing());
    QCOMPARE(f.snapshot().seen.size(), 2);
    for (const auto &alarm : f.snapshot().alarms)
        QVERIFY(alarm.enabled);
    f.step(24 * 60 * 60 * 1000LL);
    QVERIFY(f.service.ringing());
    QCOMPARE(ringingAlarm(f), alarms.at(2).id);
}

void AlarmTests::oneTimeEnableEditAndDelete()
{
    Fixture f(utc("2027-01-04T11:58:30Z"));
    QVERIFY(f.service.save(0, 12, 0, true, 0));
    auto alarms = f.snapshot().alarms;
    QCOMPARE(alarms.size(), 1);
    const auto id = alarms.first().id;
    QCOMPARE(alarms.first().oneTimeDate, QDate(2027, 1, 4));
    QVERIFY(f.service.setEnabled(id, false));
    QVERIFY(f.service.nextAlarm().isEmpty());
    QVERIFY(f.service.setEnabled(id, true));
    f.step(90000);
    QVERIFY(f.service.ringing());
    QVERIFY(!f.snapshot().alarms.first().enabled);
    f.service.dismiss();

    // Rearming the same definition deliberately creates a new schedule revision.
    QVERIFY(f.service.save(id, 12, 1, true, 0));
    QVERIFY(f.service.setEnabled(id, true));
    QCOMPARE(f.service.editorValues(id).value("minute").toInt(), 1);
    f.step(60000);
    QVERIFY(f.service.ringing());
    QCOMPARE(ringingAlarm(f), id);
    QVERIFY(f.service.remove(id));
    QCOMPARE(f.service.alarms()->rowCount(), 0);
    QVERIFY(!f.service.ringing());
    QVERIFY(!f.edges.last());
}

void AlarmTests::recoveryWindowAndBackwardClock()
{
    Fixture f(utc("2027-01-04T11:59:00Z"));
    QVERIFY(f.service.save(0, 12, 0, true, 1));
    const auto recurringId = f.snapshot().alarms.first().id;
    QVERIFY(f.service.save(0, 11, 59, true, 0));
    f.step(360000); // Exactly five minutes after the recurring event.
    QVERIFY(f.service.ringing());
    QCOMPARE(ringingAlarm(f), recurringId);
    f.service.dismiss();

    f.wall = utc("2027-01-04T11:59:30Z");
    f.tick();
    f.step(30000);
    QVERIFY(!f.service.ringing());
    QCOMPARE(f.snapshot().seen.size(), 1);

    Fixture tooLate(utc("2027-01-04T11:59:00Z"));
    QVERIFY(tooLate.service.save(0, 12, 0, true, 0));
    tooLate.step(360001);
    QVERIFY(!tooLate.service.ringing());
    QVERIFY(!tooLate.snapshot().alarms.first().enabled);
    QVERIFY(tooLate.service.nextAlarm().isEmpty());
}

void AlarmTests::snoozeAndTimeoutUseMonotonicTime()
{
    Fixture f(utc("2027-01-04T11:59:55Z"));
    QVERIFY(f.service.save(0, 12, 0, true, 1));
    f.step(5000);
    QVERIFY(f.service.ringing());
    f.service.snooze();
    QVERIFY(!f.service.ringing());
    QCOMPARE(f.snapshot().pending.size(), 1);
    QVERIFY(!f.snapshot().pending.first().localDate.isValid());

    f.wall = f.wall.addSecs(3600);
    f.tick();
    QCOMPARE(f.snapshot().pending.first().scheduled, f.wall.addSecs(300).toMSecsSinceEpoch());
    f.step(299999);
    QVERIFY(!f.service.ringing());
    f.step(1);
    QVERIFY(f.service.ringing());

    f.wall = f.wall.addSecs(-3600);
    f.tick();
    f.step(299999);
    QVERIFY(f.service.ringing());
    f.step(1);
    QVERIFY(!f.service.ringing());
    QVERIFY(f.snapshot().alarms.first().enabled);
    QVERIFY(!f.edges.last());
}

void AlarmTests::interruptedRingAndPersistedSnoozeRecover()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto path = folder.filePath("alarms.sqlite3");
    {
        Fixture setup(utc("2027-01-04T11:59:55Z"), path);
        QVERIFY(setup.service.save(0, 12, 0, true, 0));
        setup.step(5000);
        QVERIFY(setup.service.ringing());
    }
    {
        Fixture reopened(utc("2027-01-04T12:01:00Z"), path);
        QVERIFY(reopened.service.ringing());
        reopened.service.snooze();
        QVERIFY(!reopened.service.ringing());
    }
    {
        Fixture snoozed(utc("2027-01-04T12:05:59Z"), path);
        QVERIFY(!snoozed.service.ringing());
        snoozed.step(1000);
        QVERIFY(snoozed.service.ringing());
    }
    {
        Fixture resumed(utc("2027-01-04T12:10:55Z"), path);
        QVERIFY(resumed.service.ringing());
        resumed.step(5000);
        QVERIFY(!resumed.service.ringing());
        QVERIFY(!resumed.snapshot().alarms.first().enabled);
        QCOMPARE(resumed.snapshot().seen.size(), 1);
    }
    {
        Fixture afterTimeout(utc("2027-01-04T12:11:01Z"), path);
        QVERIFY(!afterTimeout.service.ringing());
        QVERIFY(afterTimeout.snapshot().pending.isEmpty());
    }
}

void AlarmTests::alarmPreemptsPomodoroAndRepeats()
{
    QVector<bool> edges;
    BuzzerController buzzer(std::make_unique<Probe>(edges));
    buzzer.playPattern({500});
    QCOMPARE(edges.size(), 1);
    buzzer.playAlarmPattern({8, 8});
    QCOMPARE(edges.mid(0, 3), (QVector<bool>{true, false, true}));
    buzzer.playPattern({500});
    QCOMPARE(edges.size(), 3);
    QTRY_VERIFY(edges.size() >= 7);
    buzzer.stopAlarm();
    QVERIFY(!edges.last());
    const int stopped = edges.size();
    QTest::qWait(50);
    QCOMPARE(edges.size(), stopped);
    buzzer.playPattern({20});
    QVERIFY(edges.last());
}

void AlarmTests::migrationPreservesCalendarAndTasks()
{
    QTemporaryDir folder;
    QVERIFY(folder.isValid());
    const auto path = folder.filePath("previous.sqlite3");
    {
        Database db;
        QVERIFY(db.open(path));
        QSqlQuery q(db.connection());
        QVERIFY(q.exec("DROP TABLE calendar_wakeups"));
        QVERIFY(q.exec("DROP TABLE wakeup_settings"));
        QVERIFY(q.exec("DROP TABLE alarm_occurrences"));
        QVERIFY(q.exec("DROP TABLE alarms"));
        QVERIFY(q.exec("DROP TABLE calendar_notified"));
        QVERIFY(q.exec("DROP TABLE calendars"));
        QVERIFY(q.exec("ALTER TABLE calendar_events DROP COLUMN notify_eligible"));
        QVERIFY(q.exec("PRAGMA user_version=2"));
        QVERIFY(q.exec("INSERT INTO calendar_sync VALUES ('calendar','2027-01-04',123)"));
        QVERIFY(q.exec("INSERT INTO task_lists VALUES ('tasks','Test',0,1)"));
    }
    Database db;
    QVERIFY(db.open(path));
    QSqlQuery q(db.connection());
    QVERIFY(q.exec("PRAGMA user_version") && q.next());
    QCOMPARE(q.value(0).toInt(), 5);
    QVERIFY(q.exec("SELECT synced_at_ms FROM calendar_sync") && q.next());
    QCOMPARE(q.value(0).toInt(), 123);
    QVERIFY(q.exec("SELECT title FROM task_lists") && q.next());
    QCOMPARE(q.value(0).toString(), QStringLiteral("Test"));
}


void AlarmTests::calendarWakeupLifecycle()
{
    QTemporaryDir folder;
    const auto path = folder.filePath("wakeup.sqlite3");
    auto now = QDateTime(QDate(2027, 1, 4), QTime(6, 0), Qt::UTC);
    QMap<QString, qint64> events;
    const auto source = [&](const QString &id, const QString &title) {
        return id == "sleep" && title == "Sleep" ? events : QMap<QString, qint64>();
    };
    {
        Database db;
        QVERIFY(db.open(path));
        AlarmRepository repo(db);
        BuzzerController buzzer(BuzzerController::simulatedOutput());
        AlarmService alarm(repo, buzzer, [&] { return now; }, {}, QTimeZone::utc());
        alarm.start(source);
        events["instance"] = now.addSecs(120).toMSecsSinceEpoch();
        QVERIFY(alarm.configureWakeup(true, "sleep", ""));
        QVERIFY(alarm.wakeupTime().contains("6:02 AM"));
        AlarmSnapshot state;
        QVERIFY(repo.load(state));
        const auto id = state.pending.first().id;
        events.clear();
        alarm.refreshWakeups();
        QVERIFY(alarm.wakeupTime().isEmpty());
        events["instance"] = now.addSecs(180).toMSecsSinceEpoch();
        alarm.refreshWakeups();
        QVERIFY(repo.load(state));
        QCOMPARE(state.pending.size(), 1);
        QCOMPARE(state.pending.first().id, id);
        QCOMPARE(alarm.alarms()->rowCount(), 1);
    }
    {
        Database db;
        QVERIFY(db.open(path));
        AlarmRepository repo(db);
        BuzzerController buzzer(BuzzerController::simulatedOutput());
        AlarmService alarm(repo, buzzer, [&] { return now; }, {}, QTimeZone::utc());
        alarm.start(source);
        QVERIFY(alarm.wakeupSettings().value("enabled").toBool());
        now = now.addSecs(180);
        alarm.refreshWakeups();
        QVERIFY(alarm.ringing());
        QCOMPARE(alarm.ringingTitle(), QString("Calendar wake-up"));
        alarm.dismiss();
        alarm.refreshWakeups();
        QVERIFY(!alarm.ringing());
        QVERIFY(alarm.save(0, 6, 4, false, 0));
        events["next-instance"] = now.addSecs(62).toMSecsSinceEpoch();
        now = now.addSecs(62);
        alarm.refreshWakeups();
        QVERIFY(alarm.ringing());
        QCOMPARE(alarm.ringingTitle(), QString("Alarm"));
        alarm.dismiss();
        alarm.refreshWakeups();
        QVERIFY(!alarm.ringing());
        QCOMPARE(alarm.alarms()->rowCount(), 1);
        QVERIFY(alarm.configureWakeup(false, "sleep", "Sleep"));
    }
}
QTEST_GUILESS_MAIN(AlarmTests)
#include "AlarmTests.moc"
