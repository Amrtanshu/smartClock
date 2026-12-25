#pragma once

#include "../../models/TaskTypes.h"
#include <QObject>
#include <QSet>
#include <QTimer>

class GoogleAuth;
class QJsonObject;
class QNetworkAccessManager;

class GoogleTasksClient : public QObject {
    Q_OBJECT

public:
    GoogleTasksClient(QNetworkAccessManager &network, GoogleAuth &auth);
    void fetchAll();
    void apply(const TaskOperation &operation);
    bool busy() const { return phase_ != Phase::Idle; }

signals:
    void fetched(const TaskSnapshot &snapshot);
    void applied(const GoogleTask &remote, bool confirmedWrite);
    void conflicted(const GoogleTask &remote, const QString &message);
    void failed(const QString &message);

private:
    enum class Phase { Idle, Lists, Tasks, Check, Write };
    void schedule(int delay = 0);
    void send(const QByteArray &token);
    void acceptPage(const QJsonObject &page);
    void acceptCheck(const GoogleTask &remote);
    void retryOrFail(const QString &message, bool retryable);
    void finishFailure(const QString &message);
    void finishApplied(const GoogleTask &task, bool confirmedWrite = false);
    void finishConflict(const GoogleTask &task, const QString &message);

    QNetworkAccessManager &network_;
    GoogleAuth &auth_;
    QTimer retry_;
    Phase phase_ = Phase::Idle;
    QString scope_;
    bool waitingForToken_ = false;
    bool refreshed_ = false;
    bool conditionalConflict_ = false;
    int tries_ = 0;
    TaskSnapshot snapshot_;
    TaskOperation operation_;
    QString pageToken_;
    QSet<QString> pageTokens_;
    QSet<QString> itemIds_;
    int listIndex_ = 0;
    int taskIndex_ = 0;
};
