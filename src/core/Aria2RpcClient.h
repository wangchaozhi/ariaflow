#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <functional>

#ifdef ARIAFLOW_HAS_WEBSOCKETS
#include <QWebSocket>
#endif

#include "DownloadTask.h"

class Aria2RpcClient : public QObject {
    Q_OBJECT
public:
    explicit Aria2RpcClient(QObject *parent = nullptr);
    ~Aria2RpcClient() override;

    void setEndpoint(const QUrl &url, const QString &secret = QString());
    void setExternalNetworkProxy(const QNetworkProxy &proxy);
    QUrl endpoint() const { return m_endpoint; }
    QString secret() const { return m_secret; }
    bool isConnected() const { return m_connected; }
    bool isWebSocketConnected() const { return m_wsConnected; }
    static bool isWebSocketSupported();

    void refreshAll();
    void addUri(const QString &uri, const QString &dir = QString(), int split = 16);
    void pause(const QString &gid);
    void unpause(const QString &gid);
    void remove(const QString &gid, bool isStopped);
    void pauseAll();
    void unpauseAll();
    void shutdown();
    void setGlobalProxy(const QString &proxyUrl, const QString &noProxy = QString());
    void applyProxyToRunningTasks(const QString &proxyUrl, const QString &noProxy = QString());
    void setGlobalSpeedLimits(qint64 maxDownloadBytesPerSec, qint64 maxUploadBytesPerSec);
    void setBtTrackers(const QString &trackers);
    void selectFiles(const QString &gid, const QList<int> &fileIndices);
    void addTorrent(const QByteArray &torrentBytes, const QString &dir, const QList<int> &fileIndices);
    void resolveMagnetMetadata(const QString &magnetUri, const QString &metaDir, bool allowAria2Fallback = true);
    void cancelMagnetResolve();
    void disconnectWebSocket();

    static QString extractMagnetInfoHash(const QString &magnetUri);
    static QUrl deriveWebSocketUrl(const QUrl &httpEndpoint);
    static QString parseNotificationEvent(const QJsonObject &obj, QString &outGid);
    static DownloadTask parseTaskJson(const QJsonObject &obj);

signals:
    void connectionStateChanged(bool connected, const QString &message);
    void webSocketStateChanged(bool connected);
    void taskNotificationReceived(const QString &eventMethod, const QString &gid);
    void globalStatUpdated(qint64 downloadSpeed, qint64 uploadSpeed, int numActive, int numWaiting, int numStopped);
    void tasksUpdated(const QList<DownloadTask> &tasks);
    void rpcError(const QString &message);
    void actionSucceeded(const QString &tag);
    void magnetMetadataReady(const QByteArray &torrentBytes);
    void magnetMetadataFailed(const QString &message);

private:
    using ReplyCallback = std::function<void(bool ok, const QJsonValue &result, const QString &errorMsg)>;

    void sendRequest(const QString &method,
                     const QJsonArray &params,
                     const QString &tag,
                     quint64 expectedPreviewSession = 0,
                     ReplyCallback callback = {});
    void tryFetchTorrentCache(const QString &infoHashUpper,
                              const QString &magnetUri,
                              const QString &metaDir,
                              bool allowAria2Fallback);
    void startAria2MagnetResolve(const QString &magnetUri, const QString &metaDir);
    void emitMergedTasks();
    void connectWebSocket();
    void scheduleWebSocketReconnect();
    QJsonObject buildMulticallEntry(const QString &method, const QJsonArray &params) const;

    QNetworkAccessManager m_nam;
    QNetworkAccessManager m_cacheNam;
    QUrl m_endpoint{QStringLiteral("http://127.0.0.1:6800/jsonrpc")};
    QString m_secret;
    int m_reqCounter = 1;
    quint64 m_endpointGeneration = 0;

    bool m_connected = false;
    bool m_wsConnected = false;
    bool m_refreshInFlight = false;
    QList<DownloadTask> m_activeTasks;
    QList<DownloadTask> m_waitingTasks;
    QList<DownloadTask> m_stoppedTasks;

#ifdef ARIAFLOW_HAS_WEBSOCKETS
    QWebSocket m_ws;
    QTimer m_wsReconnectTimer;
    int m_wsReconnectMs = 1500;
#endif

    QString m_previewGid;
    QString m_previewMetaDir;
    QTimer m_previewTimer;
    int m_previewTicks = 0;
    quint64 m_previewSessionId = 0;
};
