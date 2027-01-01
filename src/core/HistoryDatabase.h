#pragma once

#include <QList>
#include <QString>
#include <QtGlobal>

#include "DownloadTask.h"

class HistoryDatabase {
    Q_DISABLE_COPY_MOVE(HistoryDatabase)
public:
    explicit HistoryDatabase(const QString &connectionName = QString());
    ~HistoryDatabase();

    bool open(const QString &dbPath = QString());
    void close();
    bool isOpen() const { return m_open; }
    QString lastError() const { return m_lastError; }

    bool upsertCompletedTask(const DownloadTask &task, const QString &engine);
    bool upsertCompletedTasks(const QList<DownloadTask> &tasks, const QString &engine);
    bool removeByGid(const QString &gid);
    QList<DownloadTask> loadAllCompleted() const;

private:
    bool ensureSchema();
    bool bindAndExecUpsert(class QSqlQuery &query, const DownloadTask &task, const QString &engine, qint64 nowMs);

    QString m_connectionName;
    QString m_lastError;
    bool m_open = false;
};
