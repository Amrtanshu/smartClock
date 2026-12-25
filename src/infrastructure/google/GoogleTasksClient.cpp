#include "GoogleTasksClient.h"
#include "GoogleAuth.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QUrlQuery>
#include <utility>

namespace {
const auto writeScope = QStringLiteral("https://www.googleapis.com/auth/tasks");
const auto readScope = QStringLiteral("https://www.googleapis.com/auth/tasks.readonly");
const auto baseUrl = QByteArray("https://tasks.googleapis.com/tasks/v1");

GoogleTask parseTask(const QJsonObject &json, const QString &listId, int ordinal)
{
    auto title = json.value("title").toString();
    if (title.trimmed().isEmpty())
        title = QStringLiteral("(Untitled task)");
    return {listId, json.value("id").toString(), title,
            QDate::fromString(json.value("due").toString().left(10), Qt::ISODate),
            json.value("parent").toString(), json.value("position").toString(),
            json.value("etag").toString(), ordinal, json.value("status").toString() == "completed",
            !json.value("deleted").toBool()};
}
}

GoogleTasksClient::GoogleTasksClient(QNetworkAccessManager &network, GoogleAuth &auth)
    : network_(network), auth_(auth)
{
    retry_.setSingleShot(true);
    connect(&retry_, &QTimer::timeout, this, [this] {
        waitingForToken_ = true;
        auth_.requestToken(scope_);
    });
    connect(&auth_, &GoogleAuth::tokenReady, this, [this](const QString &scope, const QByteArray &token) {
        if (!waitingForToken_ || scope != scope_)
            return;
        waitingForToken_ = false;
        send(token);
    });
    connect(&auth_, &GoogleAuth::tokenFailed, this, [this](const QString &scope, const QString &message, bool retryable) {
        if (!waitingForToken_ || scope != scope_)
            return;
        waitingForToken_ = false;
        retryOrFail(message, retryable);
    });
}

void GoogleTasksClient::fetchAll()
{
    if (busy())
        return;
    phase_ = Phase::Lists;
    scope_ = auth_.hasScope(writeScope) ? writeScope : readScope;
    snapshot_ = {};
    pageToken_.clear();
    pageTokens_.clear();
    itemIds_.clear();
    listIndex_ = 0;
    taskIndex_ = 0;
    schedule();
}

void GoogleTasksClient::apply(const TaskOperation &operation)
{
    if (busy())
        return;
    operation_ = operation;
    conditionalConflict_ = false;
    phase_ = Phase::Check;
    scope_ = writeScope;
    schedule();
}

void GoogleTasksClient::schedule(int delay)
{
    tries_ = 0;
    refreshed_ = false;
    retry_.start(delay);
}

void GoogleTasksClient::send(const QByteArray &token)
{
    const bool listing = phase_ == Phase::Lists || phase_ == Phase::Tasks;
    const auto listId = phase_ == Phase::Tasks ? snapshot_.lists.at(listIndex_).id : operation_.listId;
    const auto taskListPath = baseUrl + "/lists/" + QUrl::toPercentEncoding(listId) + "/tasks";
    auto url = QUrl::fromEncoded(phase_ == Phase::Lists ? baseUrl + "/users/@me/lists"
                                  : phase_ == Phase::Tasks ? taskListPath
                                  : taskListPath + "/" + QUrl::toPercentEncoding(operation_.taskId));
    if (listing) {
        QUrlQuery query;
        query.addQueryItem("maxResults", phase_ == Phase::Lists ? "1000" : "100");
        if (phase_ == Phase::Tasks) {
            query.addQueryItem("showCompleted", "true");
            query.addQueryItem("showHidden", "true");
            query.addQueryItem("showDeleted", "false");
            query.addQueryItem("showAssigned", "false");
        }
        if (!pageToken_.isEmpty())
            query.addQueryItem("pageToken", QString::fromLatin1(QUrl::toPercentEncoding(pageToken_)));
        url.setQuery(query);
    }

    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + token);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    QNetworkReply *reply = nullptr;
    if (phase_ == Phase::Write) {
        auto etag = operation_.baseEtag.toUtf8();
        if (!etag.isEmpty()) {
            if (!etag.startsWith('"') && !etag.startsWith("W/\""))
                etag = '"' + etag + '"';
            request.setRawHeader("If-Match", etag);
        }
        if (operation_.change == TaskChange::Delete) {
            reply = network_.deleteResource(request);
        } else {
            request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
            QJsonObject body{{"status", operation_.change == TaskChange::Complete ? "completed" : "needsAction"}};
            if (operation_.change == TaskChange::Reopen)
                body.insert("completed", QJsonValue::Null);
            reply = network_.sendCustomRequest(request, "PATCH", QJsonDocument(body).toJson(QJsonDocument::Compact));
        }
    } else {
        reply = network_.get(request);
    }

    QTimer::singleShot(12000, reply, [reply] {
        if (reply->isRunning())
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply, token] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (status == 401 && !refreshed_) {
            refreshed_ = true;
            auth_.invalidateToken(token);
            retry_.start(0);
            return;
        }
        const bool mutation = phase_ == Phase::Check || phase_ == Phase::Write;
        if (mutation && (status == 404 || status == 410)) {
            if (operation_.change == TaskChange::Delete)
                finishApplied({});
            else
                finishConflict({}, QStringLiteral("Removed in Google"));
            return;
        }
        if (phase_ == Phase::Write && (status == 409 || status == 412)) {
            conditionalConflict_ = true;
            phase_ = Phase::Check;
            schedule();
            return;
        }
        if (reply->error() != QNetworkReply::NoError || status < 200 || status >= 300) {
            const bool retryable = status == 0 || status == 408 || status == 429 || status >= 500;
            const auto message = status == 401 || status == 403
                ? QStringLiteral("Google denied Tasks access. Check authorization and permissions.")
                : QStringLiteral("Google Tasks request failed (%1).").arg(status ? QString::number(status)
                                                                              : QStringLiteral("network"));
            // After an ambiguous write failure, verify the remote state before sending the write again.
            if (phase_ == Phase::Write && retryable)
                phase_ = Phase::Check;
            retryOrFail(message, retryable);
            return;
        }
        if (phase_ == Phase::Write && operation_.change == TaskChange::Delete) {
            finishApplied({}, true);
            return;
        }

        const auto document = QJsonDocument::fromJson(reply->readAll());
        if (!document.isObject()) {
            finishFailure(QStringLiteral("Invalid Google Tasks response."));
            return;
        }
        const auto object = document.object();
        if (phase_ == Phase::Lists || phase_ == Phase::Tasks) {
            acceptPage(object);
        } else {
            const auto remote = parseTask(object, operation_.listId, 0);
            if (remote.id != operation_.taskId ||
                (remote.remoteExists && object.value("status").toString() != "completed" &&
                 object.value("status").toString() != "needsAction")) {
                finishFailure(QStringLiteral("Google returned an unexpected task."));
            } else if (phase_ == Phase::Check) {
                acceptCheck(remote);
            } else if (remote.remoteExists && remote.completed == (operation_.change == TaskChange::Complete)) {
                finishApplied(remote, true);
            } else {
                finishConflict(remote.remoteExists ? remote : GoogleTask{},
                               QStringLiteral("Google did not apply the requested status"));
            }
        }
    });
}

void GoogleTasksClient::acceptPage(const QJsonObject &page)
{
    if ((page.contains("items") && !page.value("items").isArray()) ||
        (page.contains("nextPageToken") && !page.value("nextPageToken").isString())) {
        finishFailure(QStringLiteral("Invalid Google Tasks page."));
        return;
    }
    for (const auto &value : page.value("items").toArray()) {
        const auto object = value.toObject();
        const auto id = object.value("id").toString();
        if (id.isEmpty()) {
            finishFailure(QStringLiteral("Google returned an item without an ID."));
            return;
        }
        if (itemIds_.contains(id))
            continue;
        itemIds_.insert(id);
        if (phase_ == Phase::Lists) {
            auto title = object.value("title").toString();
            if (title.trimmed().isEmpty())
                title = QStringLiteral("(Untitled list)");
            snapshot_.lists.append({id, title, snapshot_.lists.size(), true});
        } else if (!object.value("deleted").toBool()) {
            const auto status = object.value("status").toString();
            if (status != "completed" && status != "needsAction") {
                finishFailure(QStringLiteral("Google returned a task with an invalid status."));
                return;
            }
            snapshot_.tasks.append(parseTask(object, snapshot_.lists.at(listIndex_).id, taskIndex_++));
        }
    }

    pageToken_ = page.value("nextPageToken").toString();
    if (!pageToken_.isEmpty()) {
        if (pageTokens_.contains(pageToken_) || pageTokens_.size() >= 999) {
            finishFailure(QStringLiteral("Google Tasks pagination exceeded its safety limit."));
            return;
        }
        pageTokens_.insert(pageToken_);
        schedule();
        return;
    }

    if (phase_ == Phase::Tasks)
        ++listIndex_;
    if (listIndex_ < snapshot_.lists.size()) {
        phase_ = Phase::Tasks;
        pageTokens_.clear();
        itemIds_.clear();
        taskIndex_ = 0;
        schedule();
    } else {
        phase_ = Phase::Idle;
        auto snapshot = std::move(snapshot_);
        emit fetched(snapshot);
    }
}

void GoogleTasksClient::acceptCheck(const GoogleTask &remote)
{
    if (!remote.remoteExists) {
        if (operation_.change == TaskChange::Delete)
            finishApplied({});
        else
            finishConflict({}, QStringLiteral("Removed in Google"));
    } else if (operation_.change != TaskChange::Delete &&
               remote.completed == (operation_.change == TaskChange::Complete)) {
        finishApplied(remote);
    } else if (remote.etag.isEmpty()) {
        finishConflict(remote, QStringLiteral("Google did not provide a task version"));
    } else if (conditionalConflict_ || remote.etag != operation_.baseEtag) {
        finishConflict(remote, QStringLiteral("Changed in Google"));
    } else {
        // Keep the retry count across verification of an ambiguous write.
        phase_ = Phase::Write;
        retry_.start(0);
    }
}

void GoogleTasksClient::retryOrFail(const QString &message, bool retryable)
{
    if (retryable && tries_ < 2) {
        retry_.start(1000 << tries_);
        ++tries_;
    } else {
        finishFailure(message);
    }
}

void GoogleTasksClient::finishFailure(const QString &message)
{
    phase_ = Phase::Idle;
    snapshot_ = {};
    emit failed(message);
}

void GoogleTasksClient::finishApplied(const GoogleTask &task, bool confirmedWrite)
{
    phase_ = Phase::Idle;
    emit applied(task, confirmedWrite);
}

void GoogleTasksClient::finishConflict(const GoogleTask &task, const QString &message)
{
    phase_ = Phase::Idle;
    emit conflicted(task, message);
}
