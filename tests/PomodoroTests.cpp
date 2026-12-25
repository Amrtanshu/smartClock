#include "infrastructure/hardware/BuzzerController.h"
#include "services/PomodoroService.h"
#include "services/SettingsService.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class PomodoroTests : public QObject {
    Q_OBJECT

private slots:
    void pauseResumeAndReset();
    void automaticallyTransitionsAndCountsOnlyCompletedFocus();
    void manualBreakExtendSkipAndStop();
    void persistsAndValidatesSettings();
    void buzzerPatternIsAsynchronous();
    void simulatedBuzzerNotifiesOnCompletion();
    void productionTimerTicks();
};

namespace {
class RecordingBuzzer final : public BuzzerOutput {
public:
    explicit RecordingBuzzer(QVector<bool> &states) : states_(states) {}
    void setActive(bool active) override { states_.append(active); }

private:
    QVector<bool> &states_;
};

struct Fixture {
    SettingsService settings{QString()};
    QVector<bool> pulses;
    BuzzerController buzzer{std::make_unique<RecordingBuzzer>(pulses)};
    qint64 elapsed = 0;
    PomodoroService service{settings, buzzer, [this] { return elapsed; }};

    void advance(qint64 ms)
    {
        elapsed += ms;
        QMetaObject::invokeMethod(&service, "update");
    }
};
}

void PomodoroTests::pauseResumeAndReset()
{
    Fixture f;
    QCOMPARE(f.service.mode(), PomodoroService::Ready);
    QCOMPARE(f.service.countdown(), QStringLiteral("0:25:00"));
    f.service.start();
    QVERIFY(f.service.running());
    f.advance(61500);
    QCOMPARE(f.service.remainingSeconds(), 1439);
    f.service.pause();
    QCOMPARE(f.service.mode(), PomodoroService::Paused);
    QVERIFY(!f.service.running());
    f.advance(300000);
    QCOMPARE(f.service.remainingSeconds(), 1439);
    f.service.resume();
    f.advance(500);
    QCOMPARE(f.service.remainingSeconds(), 1438);
    f.service.pause();
    f.service.reset();
    QCOMPARE(f.service.mode(), PomodoroService::Focus);
    QCOMPARE(f.service.remainingSeconds(), 1500);
    QVERIFY(f.pulses.isEmpty());
}

void PomodoroTests::automaticallyTransitionsAndCountsOnlyCompletedFocus()
{
    Fixture f;
    f.service.start();
    f.advance(1499999);
    QCOMPARE(f.service.remainingSeconds(), 1);
    QCOMPARE(f.service.completedSessions(), 0);
    f.advance(1);
    QCOMPARE(f.service.mode(), PomodoroService::Break);
    QCOMPARE(f.service.completedSessions(), 1);
    QCOMPARE(f.service.remainingSeconds(), 300);
    QCOMPARE(f.pulses, QVector<bool>{true});
    f.advance(360000); // A late tick starts one new phase without drift or phantom completions.
    QCOMPARE(f.service.mode(), PomodoroService::Focus);
    QCOMPARE(f.service.completedSessions(), 1);
    QCOMPARE(f.service.remainingSeconds(), 1500);
    f.service.startBreak();
    f.service.stopBreak();
    QCOMPARE(f.service.completedSessions(), 1);
    f.service.reset();
    QCOMPARE(f.service.completedSessions(), 0);
}

void PomodoroTests::manualBreakExtendSkipAndStop()
{
    Fixture f;
    f.service.skipBreak();
    QCOMPARE(f.service.mode(), PomodoroService::Ready);
    f.service.start();
    f.service.pause();
    f.service.startBreak();
    QCOMPARE(f.service.mode(), PomodoroService::Break);
    f.advance(30000);
    f.service.extendBreak();
    QCOMPARE(f.service.mode(), PomodoroService::ExtendedBreak);
    QCOMPARE(f.service.remainingSeconds(), 1170);
    f.service.extendBreak();
    QCOMPARE(f.service.remainingSeconds(), 2070);
    f.service.skipBreak();
    QCOMPARE(f.service.mode(), PomodoroService::Focus);
    QCOMPARE(f.service.remainingSeconds(), 1500);
    f.service.startBreak();
    f.service.stopBreak();
    QCOMPARE(f.service.mode(), PomodoroService::Ready);
    QCOMPARE(f.service.completedSessions(), 0);
    QVERIFY(f.pulses.isEmpty());
}

void PomodoroTests::persistsAndValidatesSettings()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("nested/pomodoro.json");
    SettingsService settings(path);
    QCOMPARE(settings.focusMinutes(), 25);
    QCOMPARE(settings.breakMinutes(), 5);
    QCOMPARE(settings.extensionMinutes(), 15);
    QSignalSpy change(&settings, &SettingsService::changed);
    BuzzerController buzzer(BuzzerController::simulatedOutput());
    PomodoroService timer(settings, buzzer);
    QVERIFY(settings.savePomodoro(45, 7, 20));
    QCOMPARE(timer.remainingSeconds(), 2700);
    timer.start();
    QVERIFY(settings.savePomodoro(30, 7, 20));
    QCOMPARE(timer.remainingSeconds(), 2700);
    timer.reset();
    QCOMPARE(timer.remainingSeconds(), 1800);
    QVERIFY(!settings.savePomodoro(91, 7, 20));
    QCOMPARE(change.count(), 2);
    SettingsService reloaded(path);
    QCOMPARE(reloaded.focusMinutes(), 30);
    QCOMPARE(reloaded.breakMinutes(), 7);
    QCOMPARE(reloaded.extensionMinutes(), 20);
    const auto invalidPath = dir.filePath("corrupt.json");
    QFile invalid(invalidPath);
    QVERIFY(invalid.open(QIODevice::WriteOnly));
    QVERIFY(invalid.write("not JSON") > 0);
    invalid.close();
    SettingsService corrupted(invalidPath);
    QCOMPARE(corrupted.focusMinutes(), 25);
    SettingsService unwriteable(dir.path());
    QVERIFY(!unwriteable.savePomodoro(45, 7, 20));
    QCOMPARE(unwriteable.focusMinutes(), 25);
}

void PomodoroTests::buzzerPatternIsAsynchronous()
{
    QVector<bool> states;
    BuzzerController buzzer(std::make_unique<RecordingBuzzer>(states));
    buzzer.playPattern({20, 20, 20});
    QCOMPARE(states, QVector<bool>{true});
    const QVector<bool> expected{true, false, true, false};
    QTRY_COMPARE(states, expected);
    buzzer.playPattern({1000});
    buzzer.stop();
    QCOMPARE(states.mid(4), (QVector<bool>{true, false}));
}

void PomodoroTests::simulatedBuzzerNotifiesOnCompletion()
{
    SettingsService settings{QString()};
    BuzzerController buzzer(BuzzerController::simulatedOutput());
    qint64 elapsed = 0;
    PomodoroService timer(settings, buzzer, [&elapsed] { return elapsed; });
    QTest::ignoreMessage(QtInfoMsg, "Simulated buzzer on");
    QTest::ignoreMessage(QtInfoMsg, "Simulated buzzer off");
    timer.start();
    elapsed = 1500000;
    QVERIFY(QMetaObject::invokeMethod(&timer, "update"));
    QCOMPARE(timer.mode(), PomodoroService::Break);
    buzzer.stop(); // Also assert that cancellation leaves the simulated output off.
}

void PomodoroTests::productionTimerTicks()
{
    SettingsService settings{QString()};
    BuzzerController buzzer(BuzzerController::simulatedOutput());
    PomodoroService timer(settings, buzzer);
    timer.start();
    QTRY_VERIFY_WITH_TIMEOUT(timer.remainingSeconds() < 1500, 2500);
    timer.pause();
    const auto paused = timer.remainingSeconds();
    QSignalSpy ticks(&timer, &PomodoroService::countdownChanged);
    QTest::qWait(200);
    QCOMPARE(timer.remainingSeconds(), paused);
    QCOMPARE(ticks.count(), 0);
}

QTEST_GUILESS_MAIN(PomodoroTests)
#include "PomodoroTests.moc"
