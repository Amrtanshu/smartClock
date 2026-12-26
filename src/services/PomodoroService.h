#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>
#include <functional>

class BuzzerController;
class SettingsService;

class PomodoroService : public QObject {
    Q_OBJECT

public:
    enum Mode { Ready, Focus, Paused, Break, ExtendedBreak };
    Q_ENUM(Mode)

    Q_PROPERTY(Mode mode READ mode NOTIFY stateChanged)
    Q_PROPERTY(bool running READ running NOTIFY stateChanged)
    Q_PROPERTY(int remainingSeconds READ remainingSeconds NOTIFY countdownChanged)
    Q_PROPERTY(qreal progress READ progress NOTIFY countdownChanged)
    Q_PROPERTY(QString countdown READ countdown NOTIFY countdownChanged)
    Q_PROPERTY(int completedSessions READ completedSessions NOTIFY completedSessionsChanged)

    explicit PomodoroService(SettingsService &settings, BuzzerController &buzzer,
                             std::function<qint64()> elapsedOverride = {});

    Mode mode() const { return mode_; }
    bool running() const;
    int remainingSeconds() const { return displayedSeconds_; }
    QString countdown() const;
    qreal progress() const;
    int completedSessions() const { return completedSessions_; }

    Q_INVOKABLE void start();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void resume();
    Q_INVOKABLE void reset();
    Q_INVOKABLE void startBreak();
    Q_INVOKABLE void extendBreak();
    Q_INVOKABLE void skipBreak();
    Q_INVOKABLE void stopBreak();

signals:
    void stateChanged();
    void countdownChanged();
    void completedSessionsChanged();

private slots:
    void update();

private:
    qint64 now() const;
    bool onBreak() const;
    void transition(Mode mode, qint64 remaining);
    void publishCountdown(qint64 milliseconds);

    SettingsService &settings_;
    BuzzerController &buzzer_;
    QElapsedTimer elapsed_;
    QTimer ticker_;
    std::function<qint64()> elapsedOverride_;
    Mode mode_ = Ready;
    qint64 deadline_ = 0;
    qint64 pausedRemaining_ = 0;
    int completedSessions_ = 0;
    int displayedSeconds_ = 0;
    qint64 phaseDuration_ = 1;
};
