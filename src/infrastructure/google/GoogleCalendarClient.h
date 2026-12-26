#pragma once

#include "../../models/Types.h"
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

class GoogleAuth;
class QNetworkAccessManager;

class GoogleCalendarClient : public QObject {
    Q_OBJECT

public:
    GoogleCalendarClient(QNetworkAccessManager &network, GoogleAuth &auth);
    bool busy() const { return busy_; }
    void discover();
    void fetch(const QString &calendarId, QDate first, QDate endExclusive);

signals:
    void discovered(const QVector<CalendarInfo> &calendars);
    void fetched(const CalendarEvents &events);
    void failed(const QString &message);

private:
    void begin();
    void requestPage(const QByteArray &token);
    void retryOrFail(const QString &message, bool retryable);
    void finishFailure(const QString &message);

    GoogleAuth &auth_;
    QNetworkAccessManager &network_;
    QTimer retryTimer_;
    bool busy_ = false;
    bool discovering_ = false;
    QVector<CalendarInfo> calendars_;
    bool waitingForToken_ = false;
    bool refreshedAfterUnauthorized_ = false;
    int retries_ = 0;
    QString calendarId_;
    QDate first_;
    QDate endExclusive_;
    QString nextPage_;
    QSet<QString> pageTokens_;
    QSet<QString> eventIds_;
    CalendarEvents events_;
};
