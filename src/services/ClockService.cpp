#include "ClockService.h"

#include <QLocale>

ClockService::ClockService(QObject *parent)
    : QObject(parent), now_(QDateTime::currentDateTime())
{
    connect(&timer_, &QTimer::timeout, this, &ClockService::update);
    timer_.start(1000);
}

QString ClockService::time() const
{
    return QLocale::c().toString(now_, QStringLiteral("hh:mm AP")).left(5);
}

QString ClockService::period() const
{
    return QLocale::c().toString(now_, QStringLiteral("AP"));
}

QString ClockService::date() const
{
    return QLocale::c().toString(now_, QStringLiteral("dd/MM/yyyy - dddd"));
}

void ClockService::update()
{
    const auto previous = now_;
    now_ = QDateTime::currentDateTime();
    if (previous.date() != now_.date() ||
        previous.time().hour() != now_.time().hour() ||
        previous.time().minute() != now_.time().minute()) {
        emit changed();
    }
}
