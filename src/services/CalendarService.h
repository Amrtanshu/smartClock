#pragma once

#include "../infrastructure/storage/CalendarStore.h"
#include "../models/CalendarModel.h"

#include <QObject>
#include <QString>
#include <QTimer>

class GoogleCalendarClient;

class CalendarService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY eventsChanged)
    Q_PROPERTY(QString currentTime READ currentTime NOTIFY eventsChanged)
    Q_PROPERTY(QString upcomingTitle READ upcomingTitle NOTIFY eventsChanged)
    Q_PROPERTY(QString upcomingTime READ upcomingTime NOTIFY eventsChanged)
    Q_PROPERTY(QAbstractItemModel * dayModel READ dayModel CONSTANT)
    Q_PROPERTY(QString selectedDate READ selectedDate NOTIFY dateChanged)
    Q_PROPERTY(QString calendarStatus READ calendarStatus NOTIFY statusChanged)
    Q_PROPERTY(QDateTime lastSuccessfulSync READ lastSuccessfulSync NOTIFY statusChanged)
    Q_PROPERTY(bool staleData READ staleData NOTIFY statusChanged)

public:
    explicit CalendarService(QObject *parent = nullptr);
    void start(GoogleCalendarClient &client, CalendarStore *store, const QString &calendarId, bool demo);

    QString currentTitle() const { return currentTitle_; }
    QString currentTime() const { return currentTime_; }
    QString upcomingTitle() const { return upcomingTitle_; }
    QString upcomingTime() const { return upcomingTime_; }
    QAbstractItemModel *dayModel() { return &model_; }
    QString selectedDate() const;
    QString calendarStatus() const;
    QDateTime lastSuccessfulSync() const;
    bool staleData() const;

    Q_INVOKABLE void previousDay();
    Q_INVOKABLE void today();
    Q_INVOKABLE void nextDay();

signals:
    void eventsChanged();
    void dateChanged();
    void statusChanged();

private:
    const CalendarDaySnapshot *selectedSnapshot() const;
    QString selectedError() const;
    void selectDay(QDate day);
    void showSelectedDay();
    void rememberDay(QDate day, const CalendarDaySnapshot &snapshot);
    void rebuildHomeEvents();
    void updateHome();
    void refresh();
    void processQueue();
    void notifyStatus();
    CalendarEvents demoEvents(QDate first, QDate endExclusive) const;

    GoogleCalendarClient *client_ = nullptr;
    CalendarStore *store_ = nullptr;
    QString calendarId_;
    bool demo_ = false;
    CalendarModel model_;
    QTimer tickTimer_;
    QTimer refreshTimer_;
    QDate selectedDay_ = QDate::currentDate();
    QDate observedToday_ = selectedDay_;

    CalendarEvents homeEvents_;
    CalendarSnapshots rollingCache_;
    CalendarSnapshots dayCache_;
    QList<QDate> cachedDays_;
    QString homeError_;
    QString dayError_;
    bool cacheError_ = false;
    bool reportedStale_ = false;

    bool homeQueued_ = false;
    QDate queuedDay_;
    bool fetchingHome_ = false;
    QDate requestFirst_;
    QDate requestEnd_;

    QString currentTitle_;
    QString currentTime_;
    QString upcomingTitle_;
    QString upcomingTime_;
};
