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
    void fetch(const QString &calendarId, QDate first, QDate endExclusive);

signals:
    void fetched(const CalendarEvents &events);
    void failed(const QString &message);

private:
    void requestPage(const QByteArray &token);
    void retryOrFail(const QString &message, bool retryable);
    void finishFailure(const QString &message);

    GoogleAuth &auth_;
    QNetworkAccessManager &network_;
    QTimer retryTimer_;
    bool busy_ = false;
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
