#include "GoogleAuth.h"

#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QTimer>
#include <unistd.h>
#include <utility>

namespace {
constexpr auto tokenUrl = "https://oauth2.googleapis.com/token";
constexpr auto privateMode = QFileDevice::ReadOwner | QFileDevice::WriteOwner;

bool readPrivateJson(const QString &path, QJsonObject &object)
{
    const QFileInfo info(path);
    const auto publicPermissions = QFileDevice::ReadGroup | QFileDevice::WriteGroup |
        QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::WriteOther |
        QFileDevice::ExeOther;
    if (!info.isFile() || info.isSymLink() || info.ownerId() != geteuid() ||
        (info.permissions() & publicPermissions) || info.size() > 65536)
        return false;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    const auto document = QJsonDocument::fromJson(file.read(65537));
    object = document.object();
    return document.isObject();
}

QDateTime readExpiry(QString value)
{
    if (!value.endsWith(QLatin1Char('Z')) && !value.mid(10).contains(QLatin1Char('+')) &&
        !value.mid(10).contains(QLatin1Char('-')))
        value += QLatin1Char('Z'); // google-auth historically stores a naive UTC timestamp.
    return QDateTime::fromString(value, Qt::ISODateWithMs).toUTC();
}
}

GoogleAuth::GoogleAuth(QNetworkAccessManager &network, const QString &configDir, bool enabled)
    : network_(network), tokenPath_(configDir + QStringLiteral("/token.json"))
{
    if (!enabled) {
        loadError_ = QStringLiteral("Google authorization is disabled.");
        return;
    }
    QJsonObject token;
    if (!readPrivateJson(tokenPath_, token)) {
        loadError_ = QStringLiteral("Google token missing or unreadable. Use an owner-only token.json.");
        return;
    }

    clientId_ = token.value(QStringLiteral("client_id")).toString();
    clientSecret_ = token.value(QStringLiteral("client_secret")).toString();
    if (clientId_.isEmpty() || clientSecret_.isEmpty()) {
        QJsonObject credentials;
        if (readPrivateJson(configDir + QStringLiteral("/credentials.json"), credentials)) {
            const auto installed = credentials.value(QStringLiteral("installed")).toObject();
            const auto id = installed.value(QStringLiteral("client_id")).toString();
            if (clientId_.isEmpty() || clientId_ == id) {
                clientId_ = id;
                clientSecret_ = installed.value(QStringLiteral("client_secret")).toString();
            }
        }
    }
    refreshToken_ = token.value(QStringLiteral("refresh_token")).toString();
    accessToken_ = token.value(QStringLiteral("token")).toString().toUtf8();
    expiry_ = readExpiry(token.value(QStringLiteral("expiry")).toString());
    for (const auto &scope : token.value(QStringLiteral("scopes")).toArray())
        scopes_.append(scope.toString());

    if (clientId_.isEmpty() || clientSecret_.isEmpty() || refreshToken_.isEmpty())
        loadError_ = QStringLiteral("Google token needs a refresh token and matching desktop client credentials.");
}

bool GoogleAuth::hasScope(const QString &scope) const
{
    return scopes_.isEmpty() || scopes_.contains(scope);
}

void GoogleAuth::requestToken(const QString &requiredScope)
{
    if (!loadError_.isEmpty()) {
        emit tokenFailed(requiredScope, loadError_, false);
    } else if (!hasScope(requiredScope)) {
        emit tokenFailed(requiredScope, QStringLiteral("Google authorization lacks the required scope."), false);
    } else if (!accessToken_.isEmpty() && expiry_ > QDateTime::currentDateTimeUtc().addSecs(60)) {
        emit tokenReady(requiredScope, accessToken_);
    } else {
        waitingScopes_.insert(requiredScope);
        if (!refreshing_)
            refresh();
    }
}

void GoogleAuth::invalidateToken(const QByteArray &rejectedToken)
{
    if (rejectedToken == accessToken_) {
        accessToken_.clear();
        expiry_ = {};
    }
}

void GoogleAuth::notifyWaiters(const QString &error, bool retryable)
{
    const auto scopes = std::exchange(waitingScopes_, QSet<QString>{});
    for (const auto &scope : scopes) {
        if (!error.isEmpty())
            emit tokenFailed(scope, error, retryable);
        else if (!hasScope(scope))
            emit tokenFailed(scope, QStringLiteral("Google authorization lacks the required scope."), false);
        else
            emit tokenReady(scope, accessToken_);
    }
}

void GoogleAuth::refresh()
{
    refreshing_ = true;
    QNetworkRequest request{QUrl(QString::fromLatin1(tokenUrl))};
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/x-www-form-urlencoded"));
    // QUrlQuery leaves literal '+' intact, unlike form encoding.
    QByteArray body("grant_type=refresh_token");
    const auto append = [&body](const char *key, const QString &value) {
        body += '&';
        body += key;
        body += '=';
        body += QUrl::toPercentEncoding(value);
    };
    append("client_id", clientId_);
    append("client_secret", clientSecret_);
    append("refresh_token", refreshToken_);
    auto *reply = network_.post(request, body);
    QTimer::singleShot(12000, reply, [reply] {
        if (reply->isRunning())
            reply->abort();
    });
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        refreshing_ = false;
        reply->deleteLater();
        const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() != QNetworkReply::NoError || status != 200) {
            const bool retry = status == 429 || status >= 500 || status == 0;
            notifyWaiters(retry ? QStringLiteral("Google token refresh temporarily unavailable.")
                                   : QStringLiteral("Google authorization failed. Replace the token if revoked."),
                             retry);
            return;
        }
        const auto payload = QJsonDocument::fromJson(reply->readAll()).object();
        const auto access = payload.value(QStringLiteral("access_token")).toString();
        const int seconds = payload.value(QStringLiteral("expires_in")).toInt();
        if (access.isEmpty() || seconds <= 0) {
            notifyWaiters(QStringLiteral("Google returned an invalid token response."));
            return;
        }

        accessToken_ = access.toUtf8();
        expiry_ = QDateTime::currentDateTimeUtc().addSecs(seconds);
        const auto rotated = payload.value(QStringLiteral("refresh_token")).toString();
        if (!rotated.isEmpty())
            refreshToken_ = rotated;
        const auto scopes = payload.value(QStringLiteral("scope")).toString();
        if (!scopes.isEmpty())
            scopes_ = scopes.split(QLatin1Char(' '), Qt::SkipEmptyParts);
        if (!saveToken())
            emit persistenceFailed();
        notifyWaiters();
    });
}

bool GoogleAuth::saveToken() const
{
    const QJsonObject data{
        {QStringLiteral("token"), QString::fromUtf8(accessToken_)},
        {QStringLiteral("refresh_token"), refreshToken_},
        {QStringLiteral("token_uri"), QString::fromLatin1(tokenUrl)},
        {QStringLiteral("client_id"), clientId_},
        {QStringLiteral("client_secret"), clientSecret_},
        {QStringLiteral("scopes"), QJsonArray::fromStringList(scopes_)},
        {QStringLiteral("expiry"), expiry_.toString(Qt::ISODateWithMs)}
    };
    QSaveFile file(tokenPath_);
    if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(privateMode))
        return false;
    const auto bytes = QJsonDocument(data).toJson();
    return file.write(bytes) == bytes.size() && file.commit();
}
