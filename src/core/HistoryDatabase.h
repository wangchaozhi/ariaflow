#pragma once

#include <QList>
#include <QString>

#include "DownloadTask.h"

class HistoryDatabase {
public:
    explicit HistoryDatabase(const QString &connectionName = QStringLiteral("ariaflow_history"));
    ~HistoryDatabase();

    bool open(const QString &dbPath = QString());
    void close();
    bool isOpen() const { return m_open; }

    bool upsertCompletedTask(const DownloadTask &task, const QString &engine);
    bool removeByGid(const QString &gid);
    QList<DownloadTask> loadAllCompleted() const;

private:
    bool ensureSchema();

    QString m_connectionName;
    bool m_open = false;
};
