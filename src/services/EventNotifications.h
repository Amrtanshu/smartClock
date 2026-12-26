#pragma once

#include "../models/Types.h"
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class AlarmService;
class BuzzerController;
class CalendarService;
class CalendarStore;

class EventNotifications : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool visible READ visible NOTIFY changed)
    Q_PROPERTY(QVariantList events READ events NOTIFY changed)

public:
    EventNotifications(BuzzerController &buzzer, AlarmService &alarms);
    ~EventNotifications() override;
    void start(CalendarService &calendar, CalendarStore *store);
    void setStore(CalendarStore *store) { store_ = store; }
    void evaluate(const CalendarEvents &candidates, const QDateTime &now);
    bool visible() const;
    QVariantList events() const;
    Q_INVOKABLE void dismiss();

signals:
    void changed();

private:
    void tick();
    struct Notice { CalendarEvent event; qint64 expires; };
    BuzzerController &buzzer_;
    AlarmService &alarms_;
    CalendarService *calendar_ = nullptr;
    CalendarStore *store_ = nullptr;
    QTimer timer_;
    QElapsedTimer elapsed_;
    QVector<Notice> active_;
    QHash<QPair<QString, QString>, qint64> checked_;
};
