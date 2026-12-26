#pragma once

#include <QObject>
#include <QTimer>
#include <QVector>
#include <memory>

class BuzzerOutput {
public:
    virtual ~BuzzerOutput() = default;
    virtual void setActive(bool active) = 0;
};

class BuzzerController : public QObject {
    Q_OBJECT

public:
    explicit BuzzerController(std::unique_ptr<BuzzerOutput> output, QObject *parent = nullptr);
    ~BuzzerController() override;
    static std::unique_ptr<BuzzerOutput> simulatedOutput();
    static std::unique_ptr<BuzzerOutput> gpioOutput(const QString &chipPath);

    // Durations alternate on/off in milliseconds, starting with on.
    void playPattern(const QVector<int> &durations);
    void playAlarmPattern(const QVector<int> &durations);
    void stopAlarm();
    void playEventPattern();
    void stopEvent();
    static QVector<int> classicPattern(bool repeating);
    void stop();

private:
    enum class Priority { Pomodoro, Event, Alarm };
    void startPattern(const QVector<int> &durations, Priority priority);
    void advance();
    void setActive(bool active);

    std::unique_ptr<BuzzerOutput> output_;
    QTimer timer_;
    QVector<int> durations_;
    int step_ = 0;
    bool active_ = false;
    Priority priority_ = Priority::Pomodoro;
};
