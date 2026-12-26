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

    constexpr int latestVersion = 5;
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
        if (migrated && version < 3) {
            migrated = query.exec(QStringLiteral(R"(
                CREATE TABLE alarms (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    minute INTEGER NOT NULL CHECK(minute BETWEEN 0 AND 1439),
                    weekdays INTEGER NOT NULL CHECK(weekdays BETWEEN 0 AND 127),
                    label TEXT NOT NULL,
                    enabled INTEGER NOT NULL CHECK(enabled IN (0,1)),
                    one_time_date TEXT NOT NULL,
                    armed_from INTEGER NOT NULL,
                    revision INTEGER NOT NULL DEFAULT 0
                )
            )")) && query.exec(QStringLiteral(R"(
                CREATE TABLE alarm_occurrences (
                    id INTEGER PRIMARY KEY AUTOINCREMENT,
                    alarm_id INTEGER NOT NULL REFERENCES alarms(id) ON DELETE CASCADE,
                    local_date TEXT,
                    scheduled INTEGER NOT NULL,
                    label TEXT NOT NULL,
                    state INTEGER NOT NULL DEFAULT 0 CHECK(state IN (0,1,2,3)),
                    started_at INTEGER NOT NULL DEFAULT 0,
                    activation INTEGER NOT NULL DEFAULT 0,
                    UNIQUE(alarm_id,local_date,activation)
                )
            )")) && query.exec(QStringLiteral(
                "CREATE UNIQUE INDEX alarm_one_ringing ON alarm_occurrences(state) WHERE state=1")) &&
                query.exec(QStringLiteral(
                "CREATE INDEX alarm_ready_idx ON alarm_occurrences(scheduled,id) WHERE state IN (0,1)")) &&
                query.exec(QStringLiteral("PRAGMA user_version = 3"));
        }
        if (migrated && version < 4) {
            migrated = query.exec("ALTER TABLE calendar_events ADD COLUMN notify_eligible INTEGER NOT NULL DEFAULT 0") &&
                query.exec("CREATE TABLE calendars (id TEXT PRIMARY KEY NOT NULL, name TEXT NOT NULL, "
                           "is_primary INTEGER NOT NULL, show_home INTEGER NOT NULL, notify INTEGER NOT NULL)") &&
                query.exec("CREATE TABLE calendar_notified (calendar_id TEXT NOT NULL, event_id TEXT NOT NULL, "
                           "PRIMARY KEY(calendar_id,event_id))") &&
                query.exec("PRAGMA user_version = 4");
        }
        if (migrated && version < 5) {
            migrated = query.exec("CREATE TABLE calendar_wakeups (calendar_id TEXT NOT NULL, event_id TEXT NOT NULL, "
                                  "alarm_id INTEGER NOT NULL UNIQUE REFERENCES alarms(id), "
                                  "PRIMARY KEY(calendar_id,event_id))") &&
                query.exec("CREATE TABLE wakeup_settings (id INTEGER PRIMARY KEY CHECK(id=1), "
                           "enabled INTEGER NOT NULL, calendar_id TEXT NOT NULL, title TEXT NOT NULL)") &&
                query.exec("PRAGMA user_version = 5");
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
