#pragma once

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>
#include <QStringList>
#include <memory>

#include "DownloadTask.h"

class LibtorrentEngine : public QObject {
    Q_OBJECT
public:
    explicit LibtorrentEngine(QObject *parent = nullptr);
    ~LibtorrentEngine() override;

    static bool isAvailable();
    static bool isLibtorrentGid(const QString &gid) { return gid.startsWith(QStringLiteral("lt:")); }

    bool addTorrentBytes(const QByteArray &torrentBytes,
                         const QString &saveDir,
                         const QList<int> &selectedIndices1Based,
                         const QStringList &extraTrackers,
                         QString &errorOut);
    bool addMagnetUri(const QString &magnetUri,
                      const QString &saveDir,
                      const QStringList &extraTrackers,
                      QString &errorOut);

    void pauseTask(const QString &gid);
    void resumeTask(const QString &gid);
    void removeTask(const QString &gid);
    void pauseAll();
    void resumeAll();
    void selectFiles(const QString &gid, const QList<int> &selectedIndices1Based);
    void restoreSavedTasks();

    QList<DownloadTask> pollTasks(qint64 &outDownSpeed, qint64 &outUpSpeed);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
