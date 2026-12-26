#pragma once

#include "../infrastructure/storage/CalendarStore.h"
#include "../models/CalendarModel.h"
#include <QElapsedTimer>
#include <QMap>
#include <QTimer>
#include <QVariantList>

class GoogleCalendarClient;

class CalendarService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY eventsChanged)
    Q_PROPERTY(QString currentTime READ currentTime NOTIFY eventsChanged)
    Q_PROPERTY(QString upcomingTitle READ upcomingTitle NOTIFY eventsChanged)
    Q_PROPERTY(QString upcomingTime READ upcomingTime NOTIFY eventsChanged)
    Q_PROPERTY(QAbstractItemModel *dayModel READ dayModel CONSTANT)
    Q_PROPERTY(QString selectedDate READ selectedDate NOTIFY dateChanged)
    Q_PROPERTY(QString selectedCalendar READ selectedCalendar NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList calendars READ calendars NOTIFY calendarsChanged)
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
    QString selectedCalendar() const { return selected_; }
    QVariantList calendars() const;
    QString calendarStatus() const;
    QDateTime lastSuccessfulSync() const;
    bool staleData() const;
    QMap<QString, qint64> wakeupEvents(const QString &id, const QString &title) const;
    CalendarEvents notificationEvents(const QDateTime &now) const;

    Q_INVOKABLE void previousDay();
    Q_INVOKABLE void today();
    Q_INVOKABLE void nextDay();
    Q_INVOKABLE void chooseDate(const QString &iso);
    Q_INVOKABLE QString monthTitle(int offset) const;
    Q_INVOKABLE QVariantList monthDays(int offset) const;
    Q_INVOKABLE void chooseCalendar(const QString &id);
    Q_INVOKABLE void setPreferences(const QString &id, bool home, bool notify);

signals:
    void cachedEventsChanged();
    void eventsChanged();
    void dateChanged();
    void selectionChanged();
    void calendarsChanged();
    void statusChanged();

private:
    struct Request { QString id; QDate first; QDate end; bool rolling = false; };
    void selectDay(QDate day);
    void showDay();
    void refresh();
    void pump();
    void load(const QString &id, QDate first, QDate end);
    void addRollingRequests();
    void requestDay();
    void rebuildHome();
    void updateHome();
    void acceptCalendars(const QVector<CalendarInfo> &found);
    CalendarEvents demoEvents(QDate day, const CalendarInfo &info) const;

    GoogleCalendarClient *client_ = nullptr;
    CalendarStore *store_ = nullptr;
    QString configured_;
    QString selected_;
    QVector<CalendarInfo> entries_;
    QHash<QString, CalendarSnapshots> caches_;
    QHash<QString, QString> errors_;
    QString discoveryError_;
    QString storageError_;
    QList<Request> queue_;
    Request active_;
    bool discovering_ = false;
    bool demo_ = false;
    bool reportedStale_ = false;
    QElapsedTimer discoveryAge_;
    CalendarModel model_;
    QTimer tickTimer_;
    QTimer refreshTimer_;
    QDate selectedDay_ = QDate::currentDate();
    QDate observedToday_ = selectedDay_;
    CalendarEvents homeEvents_;
    QString currentTitle_, currentTime_, upcomingTitle_, upcomingTime_;
};
