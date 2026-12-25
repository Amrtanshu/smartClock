#pragma once

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QString>
#include <QStringList>

class QNetworkAccessManager;

class GoogleAuth : public QObject {
    Q_OBJECT

public:
    explicit GoogleAuth(QNetworkAccessManager &network, const QString &configDir, bool enabled = true);
    void requestToken(const QString &requiredScope);
    void invalidateToken(const QByteArray &rejectedToken);
    bool hasScope(const QString &scope) const;

signals:
    void tokenReady(const QString &scope, const QByteArray &token);
    void tokenFailed(const QString &scope, const QString &message, bool retryable);
    void persistenceFailed();

private:
    void refresh();
    void notifyWaiters(const QString &error = {}, bool retryable = false);
    bool saveToken() const;

    QNetworkAccessManager &network_;
    QString tokenPath_;
    QString clientId_;
    QString clientSecret_;
    QString refreshToken_;
    QByteArray accessToken_;
    QDateTime expiry_;
    QStringList scopes_;
    QString loadError_;
    bool refreshing_ = false;
    QSet<QString> waitingScopes_;
};
