#include "Database.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

Database::~Database()
{
    close();
}

bool Database::open(const QString &path)
{
    close();
    if (path.isEmpty())
        return false;
    if (path != QStringLiteral(":memory:")) {
        const auto folder = QFileInfo(path).absolutePath();
        if (!QDir().mkpath(folder))
            return false;
    }

    connection_ = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"),
                                            QUuid::createUuid().toString());
    connection_.setDatabaseName(path);
    // A second application instance should not block the UI on a locked cache.
    connection_.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=0"));
    if (connection_.open() &&
        (path == QStringLiteral(":memory:") ||
         QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) &&
        migrate())
        return true;

    close();
    return false;
}

bool Database::migrate()
{
    int version = 0;
    {
        QSqlQuery query(connection_);
        if (!query.exec(QStringLiteral("PRAGMA foreign_keys = ON")) ||
            !query.exec(QStringLiteral("PRAGMA synchronous = FULL")) ||
            !query.exec(QStringLiteral("PRAGMA user_version")) || !query.next())
            return false;
        version = query.value(0).toInt();
    }

    constexpr int latestVersion = 2;
    if (version < 0 || version > latestVersion)
        return false;
    if (version == latestVersion)
        return true;

    if (!connection_.transaction())
        return false;
    bool migrated = true;
    {
        QSqlQuery query(connection_);
        if (version == 0) {
            migrated = query.exec(QStringLiteral(R"(
            CREATE TABLE calendar_sync (
                calendar_id TEXT NOT NULL,
                day TEXT NOT NULL,
                synced_at_ms INTEGER NOT NULL,
                PRIMARY KEY (calendar_id, day)
            ) )")) &&
            query.exec(QStringLiteral(R"(
            CREATE TABLE calendar_events (
                calendar_id TEXT NOT NULL,
                day TEXT NOT NULL,
                position INTEGER NOT NULL,
                event_id TEXT NOT NULL,
                title TEXT NOT NULL,
                start_ms INTEGER NOT NULL,
                end_ms INTEGER NOT NULL,
                all_day INTEGER NOT NULL,
                zone TEXT NOT NULL,
                PRIMARY KEY (calendar_id, day, position),
                FOREIGN KEY (calendar_id, day) REFERENCES calendar_sync (calendar_id, day)
                    ON DELETE CASCADE
            ) )")) &&
            query.exec(QStringLiteral("PRAGMA user_version = 1"));
        }
        if (migrated && version < 2) {
            migrated = query.exec(QStringLiteral(R"(
                CREATE TABLE task_lists (
                    list_id TEXT PRIMARY KEY NOT NULL,
                    title TEXT NOT NULL,
                    ordinal INTEGER NOT NULL,
                    remote_exists INTEGER NOT NULL
                )
            )")) && query.exec(QStringLiteral(R"(
                CREATE TABLE tasks (
                    list_id TEXT NOT NULL,
                    task_id TEXT NOT NULL,
                    title TEXT NOT NULL,
                    due TEXT NOT NULL,
                    parent_id TEXT NOT NULL,
                    position TEXT NOT NULL,
                    etag TEXT NOT NULL,
                    ordinal INTEGER NOT NULL,
                    completed INTEGER NOT NULL,
                    remote_exists INTEGER NOT NULL,
                    PRIMARY KEY (list_id, task_id),
                    FOREIGN KEY (list_id) REFERENCES task_lists(list_id)
                )
            )")) && query.exec(QStringLiteral(R"(
                CREATE TABLE task_outbox (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    list_id TEXT NOT NULL,
                    task_id TEXT NOT NULL,
                    kind INTEGER NOT NULL CHECK(kind IN (0,1,2)),
                    base_etag TEXT NOT NULL,
                    committed INTEGER NOT NULL DEFAULT 0,
                    attempted INTEGER NOT NULL DEFAULT 0,
                    conflict TEXT NOT NULL DEFAULT '',
                    FOREIGN KEY (list_id, task_id) REFERENCES tasks(list_id, task_id)
                )
            )")) && query.exec(QStringLiteral(
                "CREATE INDEX task_outbox_by_task ON task_outbox(list_id,task_id,id)")) &&
                query.exec(QStringLiteral("PRAGMA user_version = 2"));
        }
    }

    if (migrated && connection_.commit())
        return true;
    connection_.rollback();
    return false;
}

void Database::close()
{
    if (!connection_.isValid())
        return;
    const auto name = connection_.connectionName();
    connection_.close();
    connection_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}
