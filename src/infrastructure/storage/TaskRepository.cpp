#include "TaskRepository.h"
#include "Database.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <utility>

namespace {
bool run(QSqlQuery &query, const QString &sql, const QVariantList &values = {})
{
    if (!query.prepare(sql))
        return false;
    for (const auto &value : values)
        query.addBindValue(value);
    return query.exec();
}

template <typename Action>
bool transact(QSqlDatabase db, Action action)
{
    if (!db.isOpen() || !db.transaction())
        return false;
    if (action(db) && db.commit())
        return true;
    db.rollback();
    return false;
}

QString nonNull(const QString &value)
{
    return value.isNull() ? QStringLiteral("") : value;
}

bool storeTask(QSqlQuery &query, const GoogleTask &task)
{
    return run(query, QStringLiteral(R"(
        INSERT INTO tasks(list_id, task_id, title, due, parent_id, position, etag, ordinal,
                          completed, remote_exists)
        VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, 1)
        ON CONFLICT(list_id, task_id) DO UPDATE SET title=excluded.title, due=excluded.due,
          parent_id=excluded.parent_id, position=excluded.position, etag=excluded.etag,
          ordinal=excluded.ordinal, completed=excluded.completed, remote_exists=1
    )"), {task.listId, task.id, nonNull(task.title), nonNull(task.due.toString(Qt::ISODate)),
          nonNull(task.parentId), nonNull(task.position), nonNull(task.etag), task.ordinal, task.completed});
}

bool updateKnownTask(QSqlDatabase db, const TaskOperation &operation, GoogleTask remote)
{
    QSqlQuery query(db);
    if (remote.id.isEmpty()) {
        return run(query, QStringLiteral("UPDATE tasks SET remote_exists=0 WHERE list_id=? AND task_id=?"),
                   {operation.listId, operation.taskId});
    }

    if (!run(query, QStringLiteral("SELECT ordinal FROM tasks WHERE list_id=? AND task_id=?"),
             {operation.listId, operation.taskId}) || !query.next())
        return false;
    remote.ordinal = query.value(0).toInt();
    query.finish();
    return storeTask(query, remote);
}

bool pruneMissing(QSqlDatabase db)
{
    QSqlQuery query(db);
    return query.exec(QStringLiteral(R"(
        DELETE FROM tasks WHERE remote_exists=0 AND NOT EXISTS (
          SELECT 1 FROM task_outbox o WHERE o.list_id=tasks.list_id AND o.task_id=tasks.task_id)
    )")) && query.exec(QStringLiteral(R"(
        DELETE FROM task_lists WHERE remote_exists=0 AND NOT EXISTS (
          SELECT 1 FROM tasks t WHERE t.list_id=task_lists.list_id)
    )"));
}
}

TaskRepository::TaskRepository(Database &database) : database_(database) {}

bool TaskRepository::load(TaskState &state) const
{
    if (!database_.isOpen())
        return false;
    TaskState loaded;
    QSqlQuery query(database_.connection());
    if (!query.exec(QStringLiteral("SELECT list_id,title,ordinal,remote_exists FROM task_lists ORDER BY ordinal,list_id")))
        return false;
    while (query.next()) {
        loaded.remote.lists.append({query.value(0).toString(), query.value(1).toString(),
                                    query.value(2).toInt(), query.value(3).toBool()});
    }
    if (query.lastError().isValid() ||
        !query.exec(QStringLiteral(R"(
            SELECT list_id,task_id,title,due,parent_id,position,etag,ordinal,completed,remote_exists
            FROM tasks ORDER BY list_id,ordinal,task_id
        )")))
        return false;
    while (query.next()) {
        loaded.remote.tasks.append({query.value(0).toString(), query.value(1).toString(),
            query.value(2).toString(), QDate::fromString(query.value(3).toString(), Qt::ISODate),
            query.value(4).toString(), query.value(5).toString(), query.value(6).toString(),
            query.value(7).toInt(), query.value(8).toBool(), query.value(9).toBool()});
    }
    if (query.lastError().isValid() || !query.exec(QStringLiteral(R"(
        SELECT id,list_id,task_id,kind,base_etag,committed,attempted,conflict
        FROM task_outbox ORDER BY id
    )")))
        return false;
    while (query.next()) {
        loaded.operations.append({query.value(0).toLongLong(), query.value(1).toString(),
            query.value(2).toString(), TaskChange(query.value(3).toInt()), query.value(4).toString(),
            query.value(5).toBool(), query.value(6).toBool(), query.value(7).toString()});
    }
    if (query.lastError().isValid())
        return false;
    state = std::move(loaded);
    return true;
}

bool TaskRepository::mergeRemote(const TaskSnapshot &snapshot)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery query(db);
        if (!query.exec(QStringLiteral("UPDATE task_lists SET remote_exists=0")) ||
            !query.exec(QStringLiteral("UPDATE tasks SET remote_exists=0")))
            return false;

        for (const auto &list : snapshot.lists) {
            if (!run(query, QStringLiteral(R"(
                INSERT INTO task_lists(list_id,title,ordinal,remote_exists) VALUES(?,?,?,1)
                ON CONFLICT(list_id) DO UPDATE SET title=excluded.title, ordinal=excluded.ordinal, remote_exists=1
            )"), {list.id, nonNull(list.title), list.ordinal}))
                return false;
        }
        for (const auto &task : snapshot.tasks) {
            if (!storeTask(query, task))
                return false;
        }

        // Only the oldest pending operation on a task may conflict with its remote baseline.
        // A satisfied status/delete is left queued until a committed network operation confirms it.
        if (!query.exec(QStringLiteral(R"(
            UPDATE task_outbox SET conflict=(
              SELECT CASE WHEN t.remote_exists=0 THEN 'Removed in Google'
                          ELSE 'Changed in Google' END
              FROM tasks t WHERE t.list_id=task_outbox.list_id AND t.task_id=task_outbox.task_id
            )
            WHERE conflict='' AND NOT EXISTS (
              SELECT 1 FROM task_outbox earlier WHERE earlier.list_id=task_outbox.list_id
              AND earlier.task_id=task_outbox.task_id AND earlier.id<task_outbox.id
            ) AND EXISTS (
              SELECT 1 FROM tasks t WHERE t.list_id=task_outbox.list_id AND t.task_id=task_outbox.task_id
              AND ((t.remote_exists=0 AND task_outbox.kind<>2) OR
                   (t.remote_exists=1 AND t.etag<>task_outbox.base_etag
                    AND (task_outbox.kind=2 OR t.completed<>task_outbox.kind)))
            )
        )")))
            return false;
        return pruneMissing(db);
    });
}

bool TaskRepository::stage(const QString &listId, const QString &taskId, TaskChange change)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery query(db);
        if (!run(query, QStringLiteral(R"(
            SELECT etag,completed FROM tasks
            WHERE list_id=? AND task_id=? AND remote_exists=1
        )"), {listId, taskId}) || !query.next())
            return false;

        auto etag = query.value(0).toString();
        bool baseline = query.value(1).toBool();
        query.finish();
        if (!run(query, QStringLiteral(R"(
            SELECT id,kind,committed,attempted,conflict,base_etag FROM task_outbox
            WHERE list_id=? AND task_id=? ORDER BY id DESC
        )"), {listId, taskId}))
            return false;

        qint64 previousDraft = 0;
        if (query.next()) {
            const auto previous = TaskChange(query.value(1).toInt());
            if (previous == TaskChange::Delete)
                return false;
            if (!query.value(4).toString().isEmpty())
                return false;

            if (change != TaskChange::Delete && !query.value(2).toBool() && !query.value(3).toBool()) {
                previousDraft = query.value(0).toLongLong();
                etag = query.value(5).toString();
                if (query.next())
                    baseline = TaskChange(query.value(1).toInt()) == TaskChange::Complete;
            } else {
                baseline = previous == TaskChange::Complete;
            }
        }
        query.finish();

        if (change != TaskChange::Delete && baseline == (change == TaskChange::Complete)) {
            return previousDraft == 0 || run(query, QStringLiteral("DELETE FROM task_outbox WHERE id=?"),
                                              {previousDraft});
        }
        if (previousDraft != 0) {
            return run(query, QStringLiteral("UPDATE task_outbox SET kind=? WHERE id=?"),
                       {int(change), previousDraft});
        }
        return run(query, QStringLiteral("INSERT INTO task_outbox(list_id,task_id,kind,base_etag) VALUES(?,?,?,?)"),
                   {listId, taskId, int(change), nonNull(etag)});
    });
}

bool TaskRepository::undoDeletion(qint64 id)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery query(database_.connection());
    return run(query, QStringLiteral("DELETE FROM task_outbox WHERE id=? AND kind=2 AND committed=0"),
               {id}) && query.numRowsAffected() == 1;
}

bool TaskRepository::commitDrafts()
{
    return transact(database_.connection(), [](QSqlDatabase db) {
        QSqlQuery query(db);
        // A newer draft may supersede an older unsent operation. Never rewrite attempted or
        // conflicting operations, including those interrupted by a previous process exit.
        return query.exec(QStringLiteral(R"(
            DELETE FROM task_outbox WHERE attempted=0 AND conflict='' AND EXISTS (
              SELECT 1 FROM task_outbox newer WHERE newer.list_id=task_outbox.list_id
              AND newer.task_id=task_outbox.task_id AND newer.id>task_outbox.id
              AND newer.committed=0 AND newer.conflict=''
            )
        )")) && query.exec(QStringLiteral("UPDATE task_outbox SET committed=1 WHERE committed=0"));
    });
}

bool TaskRepository::markAttempted(qint64 id)
{
    if (!database_.isOpen())
        return false;
    QSqlQuery query(database_.connection());
    return run(query, QStringLiteral("UPDATE task_outbox SET attempted=1 WHERE id=? AND committed=1 AND conflict=''"),
               {id}) && query.numRowsAffected() == 1;
}

bool TaskRepository::acknowledge(const TaskOperation &operation, const GoogleTask &remote,
                                 bool confirmedWrite)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery query(db);
        if (!updateKnownTask(db, operation, remote))
            return false;
        if (confirmedWrite && !remote.id.isEmpty() && !run(query, QStringLiteral(R"(
            UPDATE task_outbox SET base_etag=? WHERE list_id=? AND task_id=? AND id>? AND base_etag=?
        )"), {nonNull(remote.etag), operation.listId, operation.taskId, operation.id, operation.baseEtag}))
            return false;
        return run(query, QStringLiteral("DELETE FROM task_outbox WHERE id=? AND committed=1"), {operation.id}) &&
            query.numRowsAffected() == 1 && pruneMissing(db);
    });
}

bool TaskRepository::recordConflict(const TaskOperation &operation, const GoogleTask &remote,
                                    const QString &message)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery query(db);
        return updateKnownTask(db, operation, remote) &&
            run(query, QStringLiteral("UPDATE task_outbox SET conflict=? WHERE id=?"),
                {message, operation.id}) && query.numRowsAffected() == 1;
    });
}

bool TaskRepository::resolveConflict(const TaskOperation &operation, bool keepLocal)
{
    return transact(database_.connection(), [&](QSqlDatabase db) {
        QSqlQuery query(db);
        if (!run(query, QStringLiteral("SELECT 1 FROM task_outbox WHERE id=? AND conflict<>''"), {operation.id}) ||
            !query.next())
            return false;
        query.finish();

        const QVariantList key{operation.listId, operation.taskId};
        if (keepLocal) {
            if (!run(query, QStringLiteral(R"(
                SELECT t.etag, o.kind FROM tasks t JOIN task_outbox o USING(list_id,task_id)
                WHERE t.list_id=? AND t.task_id=? AND t.remote_exists=1 ORDER BY o.id DESC LIMIT 1
            )"), key) || !query.next())
                return false;

            const auto etag = query.value(0).toString();
            const int kind = query.value(1).toInt();
            query.finish();
            return run(query, QStringLiteral("DELETE FROM task_outbox WHERE list_id=? AND task_id=?"), key) &&
                run(query, QStringLiteral("INSERT INTO task_outbox(list_id,task_id,kind,base_etag) VALUES(?,?,?,?)"),
                    {operation.listId, operation.taskId, kind, nonNull(etag)});
        }
        return run(query, QStringLiteral("DELETE FROM task_outbox WHERE list_id=? AND task_id=?"), key) &&
            pruneMissing(db);
    });
}
