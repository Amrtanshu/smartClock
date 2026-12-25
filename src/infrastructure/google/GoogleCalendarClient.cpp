#include "GoogleCalendarClient.h"
#include "GoogleAuth.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>
#include <utility>

namespace {
const auto scope = QStringLiteral("https://www.googleapis.com/auth/calendar.readonly");
}

GoogleCalendarClient::GoogleCalendarClient(QNetworkAccessManager &network, GoogleAuth &auth)
    : auth_(auth), network_(network)
{
    retryTimer_.setSingleShot(true);
    connect(&retryTimer_, &QTimer::timeout, this, [this] {
        waitingForToken_ = true;
        auth_.requestToken(scope);
    });
    connect(&auth_, &GoogleAuth::tokenReady, this, [this](const QString &requestedScope, const QByteArray &token) {
        if (!waitingForToken_ || requestedScope != scope)
            return;
        waitingForToken_ = false;
        if (auth_.hasScope(scope))
            requestPage(token);
        else
            finishFailure(QStringLiteral("Google authorization lacks Calendar read-only access."));
    });
    connect(&auth_, &GoogleAuth::tokenFailed, this, [this](const QString &requestedScope, const QString &message, bool retryable) {
        if (!waitingForToken_ || requestedScope != scope)
            return;
        waitingForToken_ = false;
        retryOrFail(message, retryable);
    });
}

void GoogleCalendarClient::fetch(const QString &calendarId, QDate first, QDate endExclusive)
{
    if (busy_)
        return;
    busy_ = true;
    calendarId_ = calendarId;
    first_ = first;
    endExclusive_ = endExclusive;
    refreshedAfterUnauthorized_ = false;
    retries_ = 0;
    nextPage_.clear();
    pageTokens_.clear();
    eventIds_.clear();
    events_.clear();
    retryTimer_.start(0);
}

void GoogleCalendarClient::requestPage(const QByteArray &token)
{
    const auto endpoint = QByteArray("https://www.googleapis.com/calendar/v3/calendars/") +
        QUrl::toPercentEncoding(calendarId_) + "/events";
    auto url = QUrl::fromEncoded(endpoint);
    const auto utc = [](QDate date) {
        return date.startOfDay().toUTC().toString(Qt::ISODate);
    };
    QUrlQuery query;
    // Pad for calendar/device zone differences; filter by the requested days after parsing.
    query.addQueryItem(QStringLiteral("timeMin"), utc(first_.addDays(-2)));
    query.addQueryItem(QStringLiteral("timeMax"), utc(endExclusive_.addDays(2)));
    query.addQueryItem(QStringLiteral("singleEvents"), QStringLiteral("true"));
    query.addQueryItem(QStringLiteral("orderBy"), QStringLiteral("startTime"));
    query.addQueryItem(QStringLiteral("showDeleted"), QStringLiteral("false"));
    query.addQueryItem(QStringLiteral("fields"),
                       QStringLiteral("timeZone,nextPageToken,items(id,status,summary,start,end)"));
    if (!nextPage_.isEmpty())
        query.addQueryItem(QStringLiteral("pageToken"), QString::fromLatin1(QUrl::toPercentEncoding(nextPage_)));
    url.setQuery(query);

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setRawHeader("Authorization", "Bearer " + token);
    auto *reply = network_.get(request);
    QTimer::singleShot(12000, reply, [reply] {
        if (reply->isRunning())
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, token] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401 && !refreshedAfterUnauthorized_) {
            refreshedAfterUnauthorized_ = true;
            auth_.invalidateToken(token);
            retryTimer_.start(0);
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            const bool retryable = status == 0 || status == 429 || status >= 500;
            QString message = QStringLiteral("Calendar unavailable.");
            if (status == 401 || status == 403)
                message = QStringLiteral("Google denied Calendar access. Check the token and calendar permissions.");
            else if (status == 404)
                message = QStringLiteral("Calendar not found. Check the configured calendar ID.");
            retryOrFail(message, retryable);
            return;
        }

        const auto document = QJsonDocument::fromJson(reply->readAll());
        const auto page = document.object();
        if (!document.isObject() ||
            (page.contains(QStringLiteral("items")) && !page.value(QStringLiteral("items")).isArray())) {
            finishFailure(QStringLiteral("Google returned an invalid Calendar response."));
            return;
        }
        auto zone = QTimeZone(page.value(QStringLiteral("timeZone")).toString().toUtf8());
        if (!zone.isValid())
            zone = QTimeZone::systemTimeZone();
        for (const auto &item : page.value(QStringLiteral("items")).toArray()) {
            const auto event = parseCalendarEvent(item.toObject(), zone);
            if (!event || !overlapsCalendarDays(*event, first_, endExclusive_))
                continue;
            if (!event->id.isEmpty() && eventIds_.contains(event->id))
                continue;
            if (!event->id.isEmpty())
                eventIds_.insert(event->id);
            events_.append(*event);
        }

        nextPage_ = page.value(QStringLiteral("nextPageToken")).toString();
        if (!nextPage_.isEmpty()) {
            if (pageTokens_.size() >= 39 || pageTokens_.contains(nextPage_)) {
                finishFailure(QStringLiteral("Calendar pagination exceeded its safety limit."));
                return;
            }
            pageTokens_.insert(nextPage_);
            retries_ = 0;
            retryTimer_.start(0);
            return;
        }

        auto complete = std::move(events_);
        busy_ = false;
        emit fetched(complete);
    });
}

void GoogleCalendarClient::retryOrFail(const QString &message, bool retryable)
{
    if (retryable && retries_ < 2) {
        retryTimer_.start(1000 << retries_);
        ++retries_;
    } else {
        finishFailure(message);
    }
}

void GoogleCalendarClient::finishFailure(const QString &message)
{
    events_.clear();
    busy_ = false;
    emit failed(message);
}
