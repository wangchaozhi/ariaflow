#include "HistoryDatabase.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

HistoryDatabase::HistoryDatabase(const QString &connectionName)
    : m_connectionName(connectionName) {}

HistoryDatabase::~HistoryDatabase() {
    close();
}

bool HistoryDatabase::open(const QString &dbPath) {
    close();

    QString resolvedPath = dbPath.trimmed();
    if (resolvedPath.isEmpty()) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(dataDir);
        resolvedPath = dataDir + QStringLiteral("/ariaflow.db");
    } else {
        QDir().mkpath(QFileInfo(resolvedPath).absolutePath());
    }

    QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    db.setDatabaseName(resolvedPath);
    if (!db.open()) {
        return false;
    }

    m_open = ensureSchema();
    if (!m_open) {
        close();
    }
    return m_open;
}

void HistoryDatabase::close() {
    if (QSqlDatabase::contains(m_connectionName)) {
        {
            QSqlDatabase db = QSqlDatabase::database(m_connectionName, false);
            if (db.isOpen()) {
                db.close();
            }
        }
        QSqlDatabase::removeDatabase(m_connectionName);
    }
    m_open = false;
}

bool HistoryDatabase::ensureSchema() {
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    return query.exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS download_history ("
        "  gid TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL,"
        "  protocol TEXT NOT NULL,"
        "  total_length INTEGER NOT NULL DEFAULT 0,"
        "  dir TEXT NOT NULL DEFAULT '',"
        "  uri TEXT NOT NULL DEFAULT '',"
        "  primary_file TEXT NOT NULL DEFAULT '',"
        "  engine TEXT NOT NULL DEFAULT 'aria2',"
        "  completed_at INTEGER NOT NULL DEFAULT 0"
        ")"
    ));
}

bool HistoryDatabase::upsertCompletedTask(const DownloadTask &task, const QString &engine) {
    if (!m_open || task.gid.trimmed().isEmpty()) {
        return false;
    }

    QString primaryFile;
    for (const TaskFile &f : task.files) {
        if (f.selected && !f.path.isEmpty()) {
            primaryFile = f.path;
            break;
        }
    }
    if (primaryFile.isEmpty() && !task.files.isEmpty()) {
        primaryFile = task.files.first().path;
    }

    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO download_history "
        "(gid, name, protocol, total_length, dir, uri, primary_file, engine, completed_at) "
        "VALUES (:gid, :name, :protocol, :total_length, :dir, :uri, :primary_file, :engine, :completed_at) "
        "ON CONFLICT(gid) DO UPDATE SET "
        "  name = excluded.name,"
        "  total_length = excluded.total_length,"
        "  dir = excluded.dir,"
        "  uri = excluded.uri,"
        "  primary_file = CASE WHEN excluded.primary_file != '' THEN excluded.primary_file ELSE download_history.primary_file END,"
        "  engine = excluded.engine"
    ));
    auto safeStr = [](const QString &s) { return s.isNull() ? QStringLiteral("") : s; };
    query.bindValue(QStringLiteral(":gid"), safeStr(task.gid));
    query.bindValue(QStringLiteral(":name"), safeStr(task.name));
    query.bindValue(QStringLiteral(":protocol"), task.protocol.isEmpty() ? QStringLiteral("HTTP") : task.protocol);
    query.bindValue(QStringLiteral(":total_length"), task.totalLength);
    query.bindValue(QStringLiteral(":dir"), safeStr(task.dir));
    query.bindValue(QStringLiteral(":uri"), safeStr(task.uri));
    query.bindValue(QStringLiteral(":primary_file"), safeStr(primaryFile));
    query.bindValue(QStringLiteral(":engine"), safeStr(engine));
    query.bindValue(QStringLiteral(":completed_at"), QDateTime::currentMSecsSinceEpoch());
    return query.exec();
}

bool HistoryDatabase::removeByGid(const QString &gid) {
    if (!m_open || gid.trimmed().isEmpty()) {
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    query.prepare(QStringLiteral("DELETE FROM download_history WHERE gid = :gid"));
    query.bindValue(QStringLiteral(":gid"), gid);
    return query.exec();
}

QList<DownloadTask> HistoryDatabase::loadAllCompleted() const {
    QList<DownloadTask> list;
    if (!m_open) {
        return list;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral(
            "SELECT gid, name, protocol, total_length, dir, uri, primary_file "
            "FROM download_history ORDER BY completed_at DESC LIMIT 200"))) {
        return list;
    }

    while (query.next()) {
        DownloadTask t;
        t.gid = query.value(0).toString();
        t.name = query.value(1).toString();
        t.protocol = query.value(2).toString();
        t.status = QStringLiteral("complete");
        t.totalLength = query.value(3).toLongLong();
        t.completedLength = t.totalLength;
        t.dir = query.value(4).toString();
        t.uri = query.value(5).toString();
        const QString primaryFile = query.value(6).toString();
        if (!primaryFile.isEmpty()) {
            TaskFile f;
            f.index = 1;
            f.path = primaryFile;
            f.name = QFileInfo(primaryFile).fileName();
            if (f.name.isEmpty()) {
                f.name = primaryFile;
            }
            f.length = t.totalLength;
            f.completedLength = t.totalLength;
            f.selected = true;
            t.files.append(f);
        }
        list.append(t);
    }
    return list;
}
