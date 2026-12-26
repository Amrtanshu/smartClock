#include "infrastructure/google/GoogleAuth.h"
#include "infrastructure/google/GoogleTasksClient.h"
#include "infrastructure/storage/Database.h"
#include "infrastructure/storage/TaskRepository.h"
#include "services/TaskService.h"

#include <QBuffer>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QQueue>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUrlQuery>
#include <QtTest>
#include <memory>

class TaskTests : public QObject {
    Q_OBJECT

private slots:
    void migratesExistingCalendarDatabase();
    void cachedListsOfflineEditsOrderingAndUndo();
    void draftsAndCommittedOperationsSurviveRestart();
    void paginatesListsAndTasksAndPreservesDraftDuringRefresh();
    void inFlightToggleKeepsNewDraftAndReopensOnNextSave();
    void failedDeleteStaysQueuedUntilConfirmed();
    void expiredTokenAndBoundedNetworkRetry();
    void sharedAuthKeepsScopesSeparate();
    void remoteConflictsAreExplicit();
};

namespace {
struct Response {
    int status;
    QByteArray body;
    int delay = 0;
};

struct Request {
    QNetworkAccessManager::Operation operation;
    QNetworkRequest request;
    QByteArray body;
};

class FakeReply : public QNetworkReply {
public:
    FakeReply(const QNetworkRequest &request, Response response, QObject *parent)
        : QNetworkReply(parent)
    {
        buffer_.setData(response.body);
        buffer_.open(QIODevice::ReadOnly);
        setRequest(request);
        setUrl(request.url());
        setAttribute(QNetworkRequest::HttpStatusCodeAttribute, response.status);
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
        QTimer::singleShot(response.delay, this, [this] {
            setFinished(true);
            emit readyRead();
            emit finished();
        });
    }
    void abort() override {}
    qint64 bytesAvailable() const override { return buffer_.bytesAvailable() + QNetworkReply::bytesAvailable(); }

protected:
    qint64 readData(char *data, qint64 maxSize) override { return buffer_.read(data, maxSize); }

private:
    QBuffer buffer_;
};

class FakeNetwork : public QNetworkAccessManager {
public:
    QQueue<Response> responses;
    QVector<Request> requests;

protected:
    QNetworkReply *createRequest(Operation op, const QNetworkRequest &request, QIODevice *body) override
    {
        requests.append({op, request, body ? body->readAll() : QByteArray()});
        const auto response = responses.isEmpty() ? Response{418, "{}"} : responses.dequeue();
        return new FakeReply(request, response, this);
    }
};

bool writeToken(const QString &path, bool expired, QStringList scopes)
{
    QJsonArray granted;
    for (const auto &scope : scopes)
        granted.append(scope);
    const auto expiry = QDateTime::currentDateTimeUtc().addSecs(expired ? -60 : 3600).toString(Qt::ISODate);
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::NewOnly) &&
        file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner) &&
        file.write(QJsonDocument(QJsonObject{
            {"token", "fixture-token"}, {"refresh_token", "fixture-refresh"},
            {"client_id", "fixture-client"}, {"client_secret", "fixture-secret"},
            {"expiry", expiry}, {"scopes", granted}
        }).toJson()) > 0;
}

const auto tasksScope = QStringLiteral("https://www.googleapis.com/auth/tasks");
const auto calendarScope = QStringLiteral("https://www.googleapis.com/auth/calendar.readonly");

GoogleTask task(QString list, QString id, QString pos, bool completed = false, QString parent = {})
{
    return {list, id, id, {}, parent, pos, QStringLiteral("A"), 0, completed, true};
}

TaskSnapshot sample()
{
    return {
        {{"one", "First list", 0}, {"two", "Second list", 1}},
        {task("one", "later", "20"), task("one", "parent", "10"),
         task("one", "child", "05", false, "parent"), task("one", "done", "30", true),
         task("two", "other", "10")}
    };
}

QByteArray payload(const char *status, const char *etag, const char *id = "parent")
{
    return QJsonDocument(QJsonObject{{"id", id}, {"title", id}, {"status", status},
                                      {"etag", etag}, {"position", "10"}}).toJson(QJsonDocument::Compact);
}

void refreshFixture(FakeNetwork &network, const QByteArray &item)
{
    network.responses.enqueue({200, R"({"items":[{"id":"one","title":"First list"}]})"});
    network.responses.enqueue({200, QByteArray("{\"items\":[") + item + "]}"});
}

struct Harness {
    explicit Harness(bool token = true, bool expired = false) : repo(db)
    {
        if (!folder.isValid() || !db.open(folder.filePath("tasks.sqlite3")))
            qFatal("Could not open fixture database");
        if (token && !writeToken(folder.filePath("token.json"), expired, {tasksScope, calendarScope}))
            qFatal("Could not write fixture token");
        auth = std::make_unique<GoogleAuth>(network, folder.path());
        client = std::make_unique<GoogleTasksClient>(network, *auth);
        service = std::make_unique<TaskService>(repo, *client);
    }

    QTemporaryDir folder;
    Database db;
    TaskRepository repo;
    FakeNetwork network;
    std::unique_ptr<GoogleAuth> auth;
    std::unique_ptr<GoogleTasksClient> client;
    std::unique_ptr<TaskService> service;
};

QString rowId(QAbstractItemModel *model, int row)
{
    return model->data(model->index(row, 0), Qt::UserRole + 1).toString();
}

QVector<TaskOperation> pending(TaskRepository &repo)
{
    TaskState state;
    if (!repo.load(state))
        qFatal("Could not read fixture outbox");
    return state.operations;
}
}

void TaskTests::migratesExistingCalendarDatabase()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("v1.sqlite3");
    {
        auto connection = QSqlDatabase::addDatabase("QSQLITE", "task-migration-fixture");
        connection.setDatabaseName(path);
        QVERIFY(connection.open());
        QSqlQuery query(connection);
        QVERIFY(query.exec("CREATE TABLE calendar_sync(calendar_id TEXT, day TEXT, synced_at_ms INTEGER)"));
        QVERIFY(query.exec("CREATE TABLE calendar_events(calendar_id TEXT, day TEXT)"));
        QVERIFY(query.exec("INSERT INTO calendar_sync VALUES('fixture','2026-12-25',123)"));
        QVERIFY(query.exec("PRAGMA user_version=1"));
    }
    QSqlDatabase::removeDatabase("task-migration-fixture");
    Database db;
    QVERIFY(db.open(path));
    QSqlQuery query(db.connection());
    QVERIFY(query.exec("PRAGMA user_version") && query.next());
    QCOMPARE(query.value(0).toInt(), 5);
    QVERIFY(query.exec("SELECT synced_at_ms FROM calendar_sync") && query.next());
    QCOMPARE(query.value(0).toInt(), 123);
    TaskRepository repo(db);
    QVERIFY(repo.mergeRemote(sample()));
}

void TaskTests::cachedListsOfflineEditsOrderingAndUndo()
{
    Harness h(false);
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    QCOMPARE(service.lists()->rowCount(), 2);
    QCOMPARE(service.selectedListId(), QStringLiteral("one"));
    QCOMPARE(rowId(service.tasks(), 0), QStringLiteral("parent"));
    QCOMPARE(rowId(service.tasks(), 1), QStringLiteral("child"));
    QCOMPARE(service.tasks()->data(service.tasks()->index(1, 0), Qt::UserRole + 5).toInt(), 1);
    QCOMPARE(rowId(service.tasks(), 3), QStringLiteral("done"));
    service.selectList("two");
    QCOMPARE(rowId(service.tasks(), 0), QStringLiteral("other"));
    service.selectList("one");
    service.setCompleted("one", "parent", true);
    QCOMPARE(rowId(service.tasks(), 0), QStringLiteral("child"));
    QCOMPARE(rowId(service.tasks(), 2), QStringLiteral("parent"));
    QCOMPARE(service.lists()->data(service.lists()->index(0, 0), Qt::UserRole + 3).toInt(), 2);
    QCOMPARE(service.draftCount(), 1);
    service.setCompleted("one", "parent", false);
    QCOMPARE(service.pendingCount(), 0);
    service.setCompleted("one", "done", false);
    QCOMPARE(service.draftCount(), 1);
    service.deleteTask("one", "done");
    QCOMPARE(service.tasks()->rowCount(), 3);
    QVERIFY(service.undoAvailable());
    service.undoDeletion();
    QCOMPARE(service.tasks()->rowCount(), 4);
    QCOMPARE(service.draftCount(), 1);
    QVERIFY(!service.undoAvailable());
    QVERIFY(h.network.requests.isEmpty());
}

void TaskTests::draftsAndCommittedOperationsSurviveRestart()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const auto path = dir.filePath("tasks.sqlite3");
    {
        Database db;
        QVERIFY(db.open(path));
        TaskRepository repo(db);
        QVERIFY(repo.mergeRemote(sample()));
        QVERIFY(repo.stage("one", "parent", TaskChange::Complete));
        QVERIFY(repo.commitDrafts());
        const auto committed = pending(repo).first();
        QVERIFY(committed.committed);
        QVERIFY(repo.markAttempted(committed.id));
        QVERIFY(repo.stage("one", "parent", TaskChange::Reopen));
        QVERIFY(repo.stage("one", "child", TaskChange::Delete));
    }

    Database db;
    QVERIFY(db.open(path));
    TaskRepository repo(db);
    auto outbox = pending(repo);
    QCOMPARE(outbox.size(), 3);
    QVERIFY(outbox[0].committed && outbox[0].attempted);
    QVERIFY(!outbox[1].committed && !outbox[2].committed);
    QVERIFY(repo.undoDeletion(outbox[2].id));
    QVERIFY(repo.commitDrafts());
    outbox = pending(repo);
    QCOMPARE(outbox.size(), 2); // The first delivery attempt cannot be rewritten.

    FakeNetwork network;
    QVERIFY(writeToken(dir.filePath("token.json"), false, {tasksScope}));
    GoogleAuth auth(network, dir.path());
    GoogleTasksClient client(network, auth);
    refreshFixture(network, payload("needsAction", "C"));
    network.responses.prepend({200, payload("needsAction", "C")});
    network.responses.prepend({200, payload("completed", "B")});
    network.responses.prepend({200, payload("completed", "B")});
    network.responses.prepend({200, payload("needsAction", "A")});
    TaskService service(repo, client);
    service.start();
    QTRY_COMPARE(network.requests.size(), 6);
    QTRY_VERIFY(!service.busy());
    QCOMPARE(service.pendingCount(), 0);
}

void TaskTests::paginatesListsAndTasksAndPreservesDraftDuringRefresh()
{
    Harness h;
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    service.setCompleted("one", "parent", true);
    h.network.responses.enqueue({200, R"({"items":[{"id":"one","title":"One"}],"nextPageToken":"a+b"})"});
    h.network.responses.enqueue({200, R"({"items":[{"id":"two","title":"Two"}]})"});
    h.network.responses.enqueue({200, R"({
        "items":[{"id":"parent","title":"Parent","status":"needsAction","etag":"A","position":"10",
                  "due":"2026-12-25T00:00:00Z"}],
        "nextPageToken":"next"
    })"});
    h.network.responses.enqueue({200, R"({
        "items":[{"id":"done","title":"Done","status":"completed","etag":"A","position":"05"}]
    })"});
    h.network.responses.enqueue({200, "{}"});
    service.refresh();
    QTRY_VERIFY(!service.busy());
    QCOMPARE(h.network.requests.size(), 5);
    QCOMPARE(service.lists()->rowCount(), 2);
    QCOMPARE(service.draftCount(), 1);
    QCOMPARE(service.lists()->data(service.lists()->index(0, 0), Qt::UserRole + 3).toInt(), 0);
    const QUrlQuery listsPage(h.network.requests[1].request.url());
    QCOMPARE(listsPage.queryItemValue("pageToken", QUrl::FullyDecoded), QStringLiteral("a+b"));
    const QUrlQuery tasksPage(h.network.requests[2].request.url());
    QCOMPARE(tasksPage.queryItemValue("showCompleted"), QStringLiteral("true"));
    QCOMPARE(tasksPage.queryItemValue("showHidden"), QStringLiteral("true"));
    QCOMPARE(service.tasks()->data(service.tasks()->index(1, 0), Qt::UserRole + 3).toString(),
             QStringLiteral("25 Dec 2026"));
    service.selectList("two");
    QCOMPARE(service.tasks()->rowCount(), 0);
}

void TaskTests::inFlightToggleKeepsNewDraftAndReopensOnNextSave()
{
    Harness h;
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    service.setCompleted("one", "parent", true);
    h.network.responses.enqueue({200, payload("needsAction", "A")});
    h.network.responses.enqueue({200, payload("completed", "B"), 250});
    refreshFixture(h.network, payload("completed", "B"));
    QVERIFY(service.save());
    QTRY_COMPARE(h.network.requests.size(), 2);
    QVERIFY(service.busy());
    QCOMPARE(h.network.requests[1].operation, QNetworkAccessManager::CustomOperation);
    QCOMPARE(h.network.requests[1].request.rawHeader("If-Match"), QByteArray("\"A\""));

    service.setCompleted("one", "parent", false);
    QCOMPARE(service.draftCount(), 1);
    QCOMPARE(service.pendingCount(), 2);
    QTRY_VERIFY(!service.busy());
    QCOMPARE(service.pendingCount(), 1);
    QCOMPARE(pending(h.repo).first().baseEtag, QStringLiteral("B"));
    QCOMPARE(h.network.requests.size(), 4); // No second PATCH without another Save.

    h.network.responses.enqueue({200, payload("completed", "B")});
    h.network.responses.enqueue({200, payload("needsAction", "C")});
    refreshFixture(h.network, payload("needsAction", "C"));
    QVERIFY(service.save());
    QTRY_VERIFY(!service.busy());
    QCOMPARE(service.pendingCount(), 0);
    const auto patch = QJsonDocument::fromJson(h.network.requests[5].body).object();
    QCOMPARE(patch.value("status").toString(), QStringLiteral("needsAction"));
    QVERIFY(patch.value("completed").isNull());
}

void TaskTests::failedDeleteStaysQueuedUntilConfirmed()
{
    Harness h;
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    service.deleteTask("one", "parent");
    QVERIFY(service.undoAvailable());
    QCOMPARE(h.network.requests.size(), 0);
    h.network.responses.enqueue({200, payload("needsAction", "A")});
    h.network.responses.enqueue({403, "{}"});
    QVERIFY(service.save());
    QVERIFY(!service.undoAvailable());
    QTRY_VERIFY(!service.busy());
    QCOMPARE(service.pendingCount(), 1);
    QVERIFY(!service.error().isEmpty());
    QCOMPARE(h.network.requests.size(), 2);

    h.network.responses.enqueue({200, payload("needsAction", "A")});
    h.network.responses.enqueue({204, {}});
    refreshFixture(h.network, payload("completed", "B", "done"));
    QVERIFY(service.save());
    QTRY_VERIFY(!service.busy());
    QCOMPARE(service.pendingCount(), 0);
    QCOMPARE(h.network.requests[3].operation, QNetworkAccessManager::DeleteOperation);
}

void TaskTests::expiredTokenAndBoundedNetworkRetry()
{
    Harness h(true, true);
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    service.setCompleted("one", "parent", true);
    h.network.responses.enqueue({200, R"({"access_token":"new-token","expires_in":3600})"});
    for (int i = 0; i < 3; ++i)
        h.network.responses.enqueue({503, "{}"});
    QVERIFY(service.save());
    QTRY_VERIFY_WITH_TIMEOUT(!service.busy(), 5000);
    QCOMPARE(h.network.requests.size(), 4);
    QCOMPARE(h.network.requests[0].operation, QNetworkAccessManager::PostOperation);
    QCOMPARE(h.network.requests[1].request.rawHeader("Authorization"), QByteArray("Bearer new-token"));
    QCOMPARE(service.pendingCount(), 1);
    QVERIFY(!service.error().isEmpty());
}

void TaskTests::sharedAuthKeepsScopesSeparate()
{
    Harness h(true, true);
    QSignalSpy ready(h.auth.get(), &GoogleAuth::tokenReady);
    QSignalSpy denied(h.auth.get(), &GoogleAuth::tokenFailed);
    h.network.responses.enqueue({200, R"({"access_token":"shared","expires_in":3600})"});
    h.auth->requestToken(calendarScope);
    h.auth->requestToken(tasksScope);
    h.auth->requestToken("unsupported");
    QTRY_COMPARE(ready.count(), 2);
    QCOMPARE(h.network.requests.size(), 1);
    QSet<QString> readyScopes{ready.at(0).at(0).toString(), ready.at(1).at(0).toString()};
    QCOMPARE(readyScopes, (QSet<QString>{calendarScope, tasksScope}));
    QCOMPARE(denied.count(), 1);
    QCOMPARE(denied.first().first().toString(), QStringLiteral("unsupported"));
}

void TaskTests::remoteConflictsAreExplicit()
{
    Harness h;
    QVERIFY(h.repo.mergeRemote(sample()));
    auto &service = *h.service;
    service.start();
    service.setCompleted("one", "parent", true);
    h.network.responses.enqueue({200, payload("needsAction", "B")});
    QVERIFY(service.save());
    QTRY_VERIFY(!service.conflict().isEmpty());
    QCOMPARE(h.network.requests.size(), 1); // Preflight refused to overwrite the changed task.
    QVERIFY(service.canKeepLocal());
    service.resolveConflict(true);
    QVERIFY(service.conflict().isEmpty());
    QCOMPARE(service.draftCount(), 1);
    QCOMPARE(pending(h.repo).first().baseEtag, QStringLiteral("B"));

    h.network.responses.enqueue({404, "{}"});
    QVERIFY(service.save());
    QTRY_VERIFY(!service.conflict().isEmpty());
    QVERIFY(!service.canKeepLocal());
    service.resolveConflict(false);
    QCOMPARE(service.pendingCount(), 0);
    QVERIFY(service.conflict().isEmpty());
}

QTEST_GUILESS_MAIN(TaskTests)
#include "TaskTests.moc"
