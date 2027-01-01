#include "HistoryDatabase.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>
#include <atomic>

namespace {

std::atomic<quint64> g_connCounter{0};

QString nextDefaultConnectionName() {
    return QStringLiteral("ariaflow_history_%1").arg(++g_connCounter);
}

QString serializeFiles(const QList<TaskFile> &files) {
    if (files.isEmpty()) {
        return {};
    }
    QJsonArray arr;
    for (const TaskFile &f : files) {
        QJsonObject obj;
        obj.insert(QStringLiteral("index"), f.index);
        obj.insert(QStringLiteral("name"), f.name);
        obj.insert(QStringLiteral("path"), f.path);
        obj.insert(QStringLiteral("length"), f.length);
        obj.insert(QStringLiteral("completedLength"), f.completedLength);
        obj.insert(QStringLiteral("selected"), f.selected);
        arr.append(obj);
    }
    return QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QList<TaskFile> deserializeFiles(const QString &json) {
    QList<TaskFile> list;
    if (json.trimmed().isEmpty()) {
        return list;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(json.toUtf8());
    if (!doc.isArray()) {
        return list;
    }
    const QJsonArray arr = doc.array();
    list.reserve(arr.size());
    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        TaskFile f;
        f.index = obj.value(QStringLiteral("index")).toInt(list.size() + 1);
        f.path = obj.value(QStringLiteral("path")).toString();
        f.name = obj.value(QStringLiteral("name")).toString();
        if (f.name.isEmpty()) {
            f.name = QFileInfo(f.path).fileName();
            if (f.name.isEmpty()) {
                f.name = f.path;
            }
        }
        f.length = obj.value(QStringLiteral("length")).toInteger();
        f.completedLength = obj.value(QStringLiteral("completedLength")).toInteger(f.length);
        f.selected = obj.value(QStringLiteral("selected")).toBool(true);
        list.append(f);
    }
    return list;
}

} // namespace

HistoryDatabase::HistoryDatabase(const QString &connectionName)
    : m_connectionName(connectionName.trimmed().isEmpty() ? nextDefaultConnectionName() : connectionName.trimmed()) {}

HistoryDatabase::~HistoryDatabase() {
    close();
}

bool HistoryDatabase::open(const QString &dbPath) {
    close();
    m_lastError.clear();

    QString resolvedPath = dbPath.trimmed();
    if (resolvedPath.isEmpty()) {
        QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (dataDir.isEmpty()) {
            dataDir = QDir::homePath() + QStringLiteral("/.ariaflow");
        }
        if (!QDir().mkpath(dataDir)) {
            m_lastError = QStringLiteral("Failed to create data directory: %1").arg(dataDir);
            qWarning() << "HistoryDatabase:" << m_lastError;
            return false;
        }
        resolvedPath = dataDir + QStringLiteral("/ariaflow.db");
    } else if (resolvedPath != QStringLiteral(":memory:") && !resolvedPath.startsWith(QStringLiteral("file:"))) {
        const QString parentDir = QFileInfo(resolvedPath).absolutePath();
        if (!parentDir.isEmpty() && !QDir().mkpath(parentDir)) {
            m_lastError = QStringLiteral("Failed to create DB directory: %1").arg(parentDir);
            qWarning() << "HistoryDatabase:" << m_lastError;
            return false;
        }
    }

    bool openedOk = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
        db.setDatabaseName(resolvedPath);
        if (!db.open()) {
            m_lastError = db.lastError().text();
            qWarning() << "HistoryDatabase open failed:" << m_lastError;
        } else {
            openedOk = true;
        }
    }

    if (!openedOk) {
        close();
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

    query.exec(QStringLiteral("PRAGMA journal_mode=WAL"));
    query.exec(QStringLiteral("PRAGMA synchronous=NORMAL"));
    query.exec(QStringLiteral("PRAGMA busy_timeout=5000"));

    if (!query.exec(QStringLiteral(
            "CREATE TABLE IF NOT EXISTS download_history ("
            "  gid TEXT PRIMARY KEY,"
            "  name TEXT NOT NULL,"
            "  protocol TEXT NOT NULL,"
            "  total_length INTEGER NOT NULL DEFAULT 0,"
            "  dir TEXT NOT NULL DEFAULT '',"
            "  uri TEXT NOT NULL DEFAULT '',"
            "  primary_file TEXT NOT NULL DEFAULT '',"
            "  files_json TEXT NOT NULL DEFAULT '',"
            "  engine TEXT NOT NULL DEFAULT 'aria2',"
            "  completed_at INTEGER NOT NULL DEFAULT 0"
            ")"))) {
        m_lastError = query.lastError().text();
        qWarning() << "HistoryDatabase schema creation failed:" << m_lastError;
        return false;
    }

    // Upgrade existing tables lacking files_json column
    bool hasFilesJson = false;
    if (query.exec(QStringLiteral("PRAGMA table_info(download_history)"))) {
        while (query.next()) {
            if (query.value(1).toString() == QStringLiteral("files_json")) {
                hasFilesJson = true;
                break;
            }
        }
    }
    if (!hasFilesJson) {
        if (!query.exec(QStringLiteral("ALTER TABLE download_history ADD COLUMN files_json TEXT NOT NULL DEFAULT ''"))) {
            m_lastError = query.lastError().text();
            qWarning() << "HistoryDatabase migration failed:" << m_lastError;
            return false;
        }
    }

    query.exec(QStringLiteral(
        "CREATE INDEX IF NOT EXISTS idx_history_completed_at ON download_history(completed_at DESC)"));
    return true;
}

bool HistoryDatabase::bindAndExecUpsert(QSqlQuery &query, const DownloadTask &task, const QString &engine, qint64 nowMs) {
    const QString cleanGid = task.gid.trimmed();
    if (cleanGid.isEmpty()) {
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

    const QString filesJson = serializeFiles(task.files);
    auto safeStr = [](const QString &s) { return s.isNull() ? QStringLiteral("") : s; };

    query.bindValue(QStringLiteral(":gid"), cleanGid);
    query.bindValue(QStringLiteral(":name"), safeStr(task.name));
    query.bindValue(QStringLiteral(":protocol"), task.protocol.isEmpty() ? QStringLiteral("HTTP") : task.protocol);
    query.bindValue(QStringLiteral(":total_length"), task.totalLength);
    query.bindValue(QStringLiteral(":dir"), safeStr(task.dir));
    query.bindValue(QStringLiteral(":uri"), safeStr(task.uri));
    query.bindValue(QStringLiteral(":primary_file"), safeStr(primaryFile));
    query.bindValue(QStringLiteral(":files_json"), safeStr(filesJson));
    query.bindValue(QStringLiteral(":engine"), safeStr(engine));
    query.bindValue(QStringLiteral(":completed_at"), nowMs);

    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qWarning() << "HistoryDatabase upsert failed:" << m_lastError;
        return false;
    }
    return true;
}

bool HistoryDatabase::upsertCompletedTask(const DownloadTask &task, const QString &engine) {
    if (!m_open || task.gid.trimmed().isEmpty()) {
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO download_history "
        "(gid, name, protocol, total_length, dir, uri, primary_file, files_json, engine, completed_at) "
        "VALUES (:gid, :name, :protocol, :total_length, :dir, :uri, :primary_file, :files_json, :engine, :completed_at) "
        "ON CONFLICT(gid) DO UPDATE SET "
        "  name = CASE WHEN excluded.name != '' THEN excluded.name ELSE download_history.name END,"
        "  protocol = CASE WHEN excluded.protocol != '' THEN excluded.protocol ELSE download_history.protocol END,"
        "  total_length = CASE WHEN excluded.total_length > 0 THEN excluded.total_length ELSE download_history.total_length END,"
        "  dir = CASE WHEN excluded.dir != '' THEN excluded.dir ELSE download_history.dir END,"
        "  uri = CASE WHEN excluded.uri != '' THEN excluded.uri ELSE download_history.uri END,"
        "  primary_file = CASE WHEN excluded.primary_file != '' THEN excluded.primary_file ELSE download_history.primary_file END,"
        "  files_json = CASE WHEN excluded.files_json != '' THEN excluded.files_json ELSE download_history.files_json END,"
        "  engine = excluded.engine,"
        "  completed_at = excluded.completed_at"
    ));
    return bindAndExecUpsert(query, task, engine, QDateTime::currentMSecsSinceEpoch());
}

bool HistoryDatabase::upsertCompletedTasks(const QList<DownloadTask> &tasks, const QString &engine) {
    if (!m_open || tasks.isEmpty()) {
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    const bool inTx = db.transaction();
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO download_history "
        "(gid, name, protocol, total_length, dir, uri, primary_file, files_json, engine, completed_at) "
        "VALUES (:gid, :name, :protocol, :total_length, :dir, :uri, :primary_file, :files_json, :engine, :completed_at) "
        "ON CONFLICT(gid) DO UPDATE SET "
        "  name = CASE WHEN excluded.name != '' THEN excluded.name ELSE download_history.name END,"
        "  protocol = CASE WHEN excluded.protocol != '' THEN excluded.protocol ELSE download_history.protocol END,"
        "  total_length = CASE WHEN excluded.total_length > 0 THEN excluded.total_length ELSE download_history.total_length END,"
        "  dir = CASE WHEN excluded.dir != '' THEN excluded.dir ELSE download_history.dir END,"
        "  uri = CASE WHEN excluded.uri != '' THEN excluded.uri ELSE download_history.uri END,"
        "  primary_file = CASE WHEN excluded.primary_file != '' THEN excluded.primary_file ELSE download_history.primary_file END,"
        "  files_json = CASE WHEN excluded.files_json != '' THEN excluded.files_json ELSE download_history.files_json END,"
        "  engine = excluded.engine,"
        "  completed_at = excluded.completed_at"
    ));

    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    bool allOk = true;
    for (const DownloadTask &t : tasks) {
        if (!bindAndExecUpsert(query, t, engine, nowMs)) {
            allOk = false;
            break;
        }
    }
    if (inTx) {
        if (allOk) {
            if (!db.commit()) {
                m_lastError = db.lastError().text();
                qWarning() << "HistoryDatabase commit failed:" << m_lastError;
                return false;
            }
        } else {
            db.rollback();
        }
    }
    return allOk;
}

bool HistoryDatabase::removeByGid(const QString &gid) {
    const QString cleanGid = gid.trimmed();
    if (!m_open || cleanGid.isEmpty()) {
        return false;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    query.prepare(QStringLiteral("DELETE FROM download_history WHERE gid = :gid"));
    query.bindValue(QStringLiteral(":gid"), cleanGid);
    if (!query.exec()) {
        m_lastError = query.lastError().text();
        qWarning() << "HistoryDatabase delete failed:" << m_lastError;
        return false;
    }
    return true;
}

QList<DownloadTask> HistoryDatabase::loadAllCompleted() const {
    QList<DownloadTask> list;
    if (!m_open) {
        return list;
    }
    QSqlDatabase db = QSqlDatabase::database(m_connectionName);
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral(
            "SELECT gid, name, protocol, total_length, dir, uri, primary_file, files_json "
            "FROM download_history ORDER BY completed_at DESC, rowid DESC LIMIT 200"))) {
        qWarning() << "HistoryDatabase load failed:" << query.lastError().text();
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
        const QString filesJson = query.value(7).toString();
        t.files = deserializeFiles(filesJson);
        if (t.files.isEmpty() && !primaryFile.isEmpty()) {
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
