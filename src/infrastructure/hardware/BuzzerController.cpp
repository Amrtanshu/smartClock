#include "BuzzerController.h"

#include <QDebug>
#include <QFile>
#include <algorithm>
#include <utility>

#ifdef Q_OS_LINUX
#include <cstring>
#include <fcntl.h>
#include <linux/gpio.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

namespace {
class SimulatedOutput final : public BuzzerOutput {
public:
    void setActive(bool active) override
    {
        qInfo(active ? "Simulated buzzer on" : "Simulated buzzer off");
    }
};

#if defined(Q_OS_LINUX) && defined(GPIO_V2_GET_LINE_IOCTL)
class GpioOutput final : public BuzzerOutput {
public:
    explicit GpioOutput(int line) : line_(line) {}
    ~GpioOutput() override { ::close(line_); }

    void setActive(bool active) override
    {
        gpio_v2_line_values values{};
        values.mask = 1;
        values.bits = active ? 1 : 0;
        if (::ioctl(line_, GPIO_V2_LINE_SET_VALUES_IOCTL, &values) < 0)
            qWarning("Could not set GPIO buzzer output.");
    }

private:
    int line_;
};
#endif
}

BuzzerController::BuzzerController(std::unique_ptr<BuzzerOutput> output, QObject *parent)
    : QObject(parent), output_(std::move(output))
{
    timer_.setSingleShot(true);
    timer_.setTimerType(Qt::PreciseTimer);
    connect(&timer_, &QTimer::timeout, this, &BuzzerController::advance);
}

BuzzerController::~BuzzerController()
{
    stop();
}

std::unique_ptr<BuzzerOutput> BuzzerController::simulatedOutput()
{
    return std::make_unique<SimulatedOutput>();
}

std::unique_ptr<BuzzerOutput> BuzzerController::gpioOutput(const QString &chipPath)
{
#if defined(Q_OS_LINUX) && defined(GPIO_V2_GET_LINE_IOCTL)
    const auto path = QFile::encodeName(chipPath);
    const int chip = ::open(path.constData(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
    if (chip < 0)
        return nullptr;

    gpio_v2_line_request request{};
    request.offsets[0] = 17; // BCM GPIO 17 on the Raspberry Pi SoC GPIO chip.
    request.num_lines = 1;
    std::memcpy(request.consumer, "chloe-buzzer", sizeof("chloe-buzzer"));
    request.config.flags = GPIO_V2_LINE_FLAG_OUTPUT;
    request.config.num_attrs = 1;
    request.config.attrs[0].attr.id = GPIO_V2_LINE_ATTR_ID_OUTPUT_VALUES;
    request.config.attrs[0].mask = 1; // Initial value zero (active-high buzzer).
    const int result = ::ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &request);
    ::close(chip);
    if (result == 0)
        return std::make_unique<GpioOutput>(request.fd);
#else
    Q_UNUSED(chipPath);
#endif
    return nullptr;
}

void BuzzerController::playPattern(const QVector<int> &durations)
{
    stop();
    if (std::any_of(durations.cbegin(), durations.cend(), [](int ms) { return ms <= 0; }))
        return;
    durations_ = durations;
    advance();
}

void BuzzerController::stop()
{
    timer_.stop();
    durations_.clear();
    step_ = 0;
    setActive(false);
}

void BuzzerController::advance()
{
    if (step_ >= durations_.size()) {
        stop();
        return;
    }

    setActive(step_ % 2 == 0);
    timer_.start(durations_.at(step_));
    ++step_;
}

void BuzzerController::setActive(bool active)
{
    if (active_ == active)
        return;
    active_ = active;
    if (output_)
        output_->setActive(active);
}
