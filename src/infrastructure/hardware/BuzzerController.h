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
    void stop();

private:
    void advance();
    void setActive(bool active);

    std::unique_ptr<BuzzerOutput> output_;
    QTimer timer_;
    QVector<int> durations_;
    int step_ = 0;
    bool active_ = false;
};
