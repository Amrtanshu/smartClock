#include "PomodoroService.h"
#include "SettingsService.h"
#include "../infrastructure/hardware/BuzzerController.h"

#include <limits>
#include <utility>

namespace {
qint64 milliseconds(int minutes) { return qint64(minutes) * 60 * 1000; }
}

PomodoroService::PomodoroService(SettingsService &settings, BuzzerController &buzzer,
                                 std::function<qint64()> elapsedOverride)
    : settings_(settings), buzzer_(buzzer), elapsedOverride_(std::move(elapsedOverride))
{
    elapsed_.start();
    ticker_.setInterval(100);
    ticker_.setTimerType(Qt::PreciseTimer);
    connect(&ticker_, &QTimer::timeout, this, &PomodoroService::update);
    connect(&settings_, &SettingsService::changed, this, [this] {
        if (mode_ == Ready)
            publishCountdown(milliseconds(settings_.focusMinutes()));
    });
    publishCountdown(milliseconds(settings_.focusMinutes()));
}

bool PomodoroService::running() const
{
    return mode_ == Focus || onBreak();
}

bool PomodoroService::onBreak() const
{
    return mode_ == Break || mode_ == ExtendedBreak;
}

qint64 PomodoroService::now() const
{
    return elapsedOverride_ ? elapsedOverride_() : elapsed_.elapsed();
}

qreal PomodoroService::progress() const
{
    return mode_ == Ready ? 0 : qBound<qreal>(0, 1.0 - displayedSeconds_ * 1000.0 / phaseDuration_, 1);
}

QString PomodoroService::countdown() const
{
    return QStringLiteral("%1:%2:%3").arg(displayedSeconds_ / 3600)
        .arg(displayedSeconds_ / 60 % 60, 2, 10, QLatin1Char('0'))
        .arg(displayedSeconds_ % 60, 2, 10, QLatin1Char('0'));
}

void PomodoroService::start()
{
    if (mode_ == Ready)
        transition(Focus, milliseconds(settings_.focusMinutes()));
}

void PomodoroService::pause()
{
    if (mode_ != Focus)
        return;
    const auto remaining = deadline_ - now();
    if (remaining > 0)
        transition(Paused, remaining);
    else
        update();
}

void PomodoroService::resume()
{
    if (mode_ == Paused)
        transition(Focus, pausedRemaining_);
}

void PomodoroService::reset()
{
    update();
    if (mode_ == Focus || mode_ == Paused)
        transition(Focus, milliseconds(settings_.focusMinutes()));
    else if (mode_ == Ready && completedSessions_ != 0) {
        completedSessions_ = 0;
        emit completedSessionsChanged();
    }
}

void PomodoroService::startBreak()
{
    update();
    if (mode_ == Focus || mode_ == Paused)
        transition(Break, milliseconds(settings_.breakMinutes()));
}

void PomodoroService::extendBreak()
{
    if (!onBreak())
        return;
    const auto time = now();
    if (time >= deadline_) {
        update();
        return;
    }

    const auto extension = milliseconds(settings_.extensionMinutes());
    const auto extended = qMin(deadline_, std::numeric_limits<qint64>::max() - extension) + extension;
    const bool modeChanged = mode_ != ExtendedBreak;
    mode_ = ExtendedBreak;
    phaseDuration_ += extended - deadline_;
    deadline_ = extended;
    publishCountdown(deadline_ - time);
    if (modeChanged)
        emit stateChanged();
}

void PomodoroService::skipBreak()
{
    if (onBreak())
        transition(Focus, milliseconds(settings_.focusMinutes()));
}

void PomodoroService::stopBreak()
{
    if (onBreak())
        transition(Ready, milliseconds(settings_.focusMinutes()));
}

void PomodoroService::update()
{
    if (!running())
        return;
    const auto remaining = deadline_ - now();
    if (remaining > 0) {
        publishCountdown(remaining);
        return;
    }

    // Start the next phase at detection time instead of counting unattended catch-up cycles.
    if (mode_ == Focus) {
        ++completedSessions_;
        transition(Break, milliseconds(settings_.breakMinutes()));
        emit completedSessionsChanged();
    } else {
        transition(Focus, milliseconds(settings_.focusMinutes()));
    }
    buzzer_.playPattern({500});
}

void PomodoroService::transition(Mode mode, qint64 remaining)
{
    const bool modeChanged = mode_ != mode;
    const bool continuing = mode_ == Paused && mode == Focus && remaining == pausedRemaining_;
    mode_ = mode;
    if (running() && !continuing)
        phaseDuration_ = qMax<qint64>(1, remaining);
    if (mode == Paused)
        pausedRemaining_ = remaining;

    if (running()) {
        deadline_ = now() + remaining;
        if (!ticker_.isActive())
            ticker_.start();
    } else {
        ticker_.stop();
    }

    publishCountdown(remaining);
    if (modeChanged)
        emit stateChanged();
}

void PomodoroService::publishCountdown(qint64 remaining)
{
    const auto seconds = remaining / 1000 + (remaining % 1000 != 0 ? 1 : 0);
    const int shown = int(qMin<qint64>(seconds, std::numeric_limits<int>::max()));
    if (shown != displayedSeconds_) {
        displayedSeconds_ = shown;
        emit countdownChanged();
    }
}
