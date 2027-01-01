#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>

#include "DownloadTask.h"

class Aria2RpcClient : public QObject {
    Q_OBJECT
public:
    explicit Aria2RpcClient(QObject *parent = nullptr);

    void setEndpoint(const QUrl &url, const QString &secret = QString());
    QUrl endpoint() const { return m_endpoint; }
    QString secret() const { return m_secret; }

    void refreshAll();
    void addUri(const QString &uri, const QString &dir = QString(), int split = 16);
    void pause(const QString &gid);
    void unpause(const QString &gid);
    void remove(const QString &gid, bool isStopped);
    void pauseAll();
    void unpauseAll();
    void setGlobalProxy(const QString &proxyUrl);
    void applyProxyToRunningTasks(const QString &proxyUrl);
    void setBtTrackers(const QString &trackers);
    void selectFiles(const QString &gid, const QList<int> &fileIndices);
    void addTorrent(const QByteArray &torrentBytes, const QString &dir, const QList<int> &fileIndices);
    void resolveMagnetMetadata(const QString &magnetUri, const QString &metaDir);
    void cancelMagnetResolve();

signals:
    void connectionStateChanged(bool connected, const QString &message);
    void globalStatUpdated(qint64 downloadSpeed, qint64 uploadSpeed, int numActive, int numWaiting, int numStopped);
    void tasksUpdated(const QList<DownloadTask> &tasks);
    void rpcError(const QString &message);
    void actionSucceeded(const QString &message);
    void magnetMetadataReady(const QByteArray &torrentBytes);
    void magnetMetadataFailed(const QString &message);

private:
    void sendRequest(const QString &method, const QJsonArray &params, const QString &tag);
    void tryFetchTorrentCache(const QString &infoHashUpper, const QString &magnetUri, const QString &metaDir, int sourceIndex);
    void startAria2MagnetResolve(const QString &magnetUri, const QString &metaDir);
    static QString extractMagnetInfoHash(const QString &magnetUri);
    DownloadTask parseTask(const QJsonObject &obj) const;
    void emitMergedTasks();

    QNetworkAccessManager m_nam;
    QNetworkAccessManager m_cacheNam;
    QUrl m_endpoint{QStringLiteral("http://127.0.0.1:6800/jsonrpc")};
    QString m_secret;
    int m_reqCounter = 1;

    bool m_connected = false;
    QList<DownloadTask> m_activeTasks;
    QList<DownloadTask> m_waitingTasks;
    QList<DownloadTask> m_stoppedTasks;

    QString m_previewGid;
    QString m_previewMetaDir;
    QTimer m_previewTimer;
    int m_previewTicks = 0;
    quint64 m_previewSessionId = 0;
};
