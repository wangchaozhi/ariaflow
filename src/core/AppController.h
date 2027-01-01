#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

#include "Aria2EngineInstaller.h"
#include "Aria2ProcessManager.h"
#include "Aria2RpcClient.h"
#include "BrowserBridgeServer.h"
#include "BtTrackerManager.h"
#include "ClipboardMonitor.h"
#include "HistoryDatabase.h"
#include "LibtorrentEngine.h"
#include "NativeHttpEngine.h"
#include "NodeProfileManager.h"
#include "SpeedLimitScheduler.h"
#include "SystemProxyHelper.h"
#include "TaskListModel.h"

class AppController : public QObject {
    Q_OBJECT
    Q_PROPERTY(TaskListModel* taskModel READ taskModel CONSTANT)
    Q_PROPERTY(bool rpcConnected READ rpcConnected NOTIFY stateChanged)
    Q_PROPERTY(bool wsConnected READ wsConnected NOTIFY stateChanged)
    Q_PROPERTY(bool wsSupported READ wsSupported CONSTANT)
    Q_PROPERTY(bool isMobilePlatform READ isMobilePlatform CONSTANT)
    Q_PROPERTY(bool isAndroid READ isAndroid CONSTANT)
    Q_PROPERTY(bool isIos READ isIos CONSTANT)
    Q_PROPERTY(QString statusBanner READ statusBanner NOTIFY stateChanged)
    Q_PROPERTY(QString activeNodeId READ activeNodeId NOTIFY stateChanged)
    Q_PROPERTY(QString activeNodeLabel READ activeNodeLabel NOTIFY stateChanged)
    Q_PROPERTY(QString localNodeDescription READ localNodeDescription CONSTANT)
    Q_PROPERTY(QString rpcUrl READ rpcUrl NOTIFY stateChanged)
    Q_PROPERTY(QString remoteRpcUrl READ remoteRpcUrl NOTIFY stateChanged)
    Q_PROPERTY(QString remoteRpcSecret READ remoteRpcSecret NOTIFY stateChanged)
    Q_PROPERTY(QVariantList remoteNodes READ remoteNodes NOTIFY nodesChanged)
    Q_PROPERTY(QString downloadSpeedText READ downloadSpeedText NOTIFY speedChanged)
    Q_PROPERTY(QString uploadSpeedText READ uploadSpeedText NOTIFY speedChanged)
    Q_PROPERTY(qint64 globalDownSpeed READ globalDownSpeed NOTIFY speedChanged)
    Q_PROPERTY(qint64 globalUpSpeed READ globalUpSpeed NOTIFY speedChanged)
    Q_PROPERTY(QVariantList downSpeedHistory READ downSpeedHistory NOTIFY speedHistoryChanged)
    Q_PROPERTY(QVariantList upSpeedHistory READ upSpeedHistory NOTIFY speedHistoryChanged)
    Q_PROPERTY(qint64 peakHistorySpeed READ peakHistorySpeed NOTIFY speedHistoryChanged)
    Q_PROPERTY(int globalDownLimitKbps READ globalDownLimitKbps NOTIFY speedSettingsChanged)
    Q_PROPERTY(int globalUpLimitKbps READ globalUpLimitKbps NOTIFY speedSettingsChanged)
    Q_PROPERTY(bool scheduleLimitEnabled READ scheduleLimitEnabled NOTIFY speedSettingsChanged)
    Q_PROPERTY(QString scheduleStartTime READ scheduleStartTime NOTIFY speedSettingsChanged)
    Q_PROPERTY(QString scheduleEndTime READ scheduleEndTime NOTIFY speedSettingsChanged)
    Q_PROPERTY(int scheduledDownLimitKbps READ scheduledDownLimitKbps NOTIFY speedSettingsChanged)
    Q_PROPERTY(int scheduledUpLimitKbps READ scheduledUpLimitKbps NOTIFY speedSettingsChanged)
    Q_PROPERTY(bool scheduleLimitActive READ scheduleLimitActive NOTIFY speedSettingsChanged)
    Q_PROPERTY(QString speedLimitBadge READ speedLimitBadge NOTIFY speedSettingsChanged)
    Q_PROPERTY(bool clipboardMonitorEnabled READ clipboardMonitorEnabled WRITE setClipboardMonitorEnabled NOTIFY clipboardSettingsChanged)
    Q_PROPERTY(QString pendingClipboardUrl READ pendingClipboardUrl NOTIFY clipboardLinkChanged)
    Q_PROPERTY(bool bridgeEnabled READ bridgeEnabled WRITE setBridgeEnabled NOTIFY bridgeChanged)
    Q_PROPERTY(bool bridgeRunning READ bridgeRunning NOTIFY bridgeChanged)
    Q_PROPERTY(int bridgePort READ bridgePort NOTIFY bridgeChanged)
    Q_PROPERTY(QString bridgeToken READ bridgeToken NOTIFY bridgeChanged)
    Q_PROPERTY(bool keepAliveEnabled READ keepAliveEnabled WRITE setKeepAliveEnabled NOTIFY mobileSettingsChanged)
    Q_PROPERTY(QString defaultDownloadDir READ defaultDownloadDir CONSTANT)
    Q_PROPERTY(QString proxyMode READ proxyMode NOTIFY proxyChanged)
    Q_PROPERTY(QString manualProxyUrl READ manualProxyUrl NOTIFY proxyChanged)
    Q_PROPERTY(QString effectiveProxyUrl READ effectiveProxyUrl NOTIFY proxyChanged)
    Q_PROPERTY(bool proxyActive READ proxyActive NOTIFY proxyChanged)
    Q_PROPERTY(QString proxyStatusSummary READ proxyStatusSummary NOTIFY proxyChanged)
    Q_PROPERTY(QString systemProxyPreview READ systemProxyPreview NOTIFY proxyChanged)
    Q_PROPERTY(QString proxyBadgeLabel READ proxyBadgeLabel NOTIFY proxyChanged)
    Q_PROPERTY(bool engineMissing READ engineMissing NOTIFY stateChanged)
    Q_PROPERTY(bool engineStopped READ engineStopped NOTIFY stateChanged)
    Q_PROPERTY(bool engineInstalling READ engineInstalling NOTIFY engineInstallChanged)
    Q_PROPERTY(QString engineInstallStatus READ engineInstallStatus NOTIFY engineInstallChanged)
    Q_PROPERTY(bool previewLoading READ previewLoading NOTIFY previewChanged)
    Q_PROPERTY(QString previewName READ previewName NOTIFY previewChanged)
    Q_PROPERTY(QVariantList previewFiles READ previewFiles NOTIFY previewChanged)
    Q_PROPERTY(QString previewError READ previewError NOTIFY previewChanged)
    Q_PROPERTY(QString btEngine READ btEngine NOTIFY btEngineChanged)
    Q_PROPERTY(QString btEngineLabel READ btEngineLabel NOTIFY btEngineChanged)
    Q_PROPERTY(bool libtorrentAvailable READ libtorrentAvailable CONSTANT)
    Q_PROPERTY(bool darkMode READ darkMode WRITE setDarkMode NOTIFY darkModeChanged)
    Q_PROPERTY(QString appVersion READ appVersion CONSTANT)
public:
    explicit AppController(QObject *parent = nullptr);
    ~AppController() override;

    TaskListModel *taskModel() { return &m_taskModel; }
    bool rpcConnected() const;
    bool wsConnected() const { return !useLocalNativeHttp() && m_rpc.isWebSocketConnected(); }
    bool wsSupported() const { return Aria2RpcClient::isWebSocketSupported(); }
    bool isMobilePlatform() const;
    bool isAndroid() const;
    bool isIos() const;
    QString statusBanner() const { return m_statusBanner; }
    QString activeNodeId() const { return m_activeNodeId; }
    QString activeNodeLabel() const { return m_activeNodeLabel; }
    QString localNodeDescription() const;
    QString rpcUrl() const;
    QString remoteRpcUrl() const { return m_remoteRpcUrl; }
    QString remoteRpcSecret() const { return m_remoteRpcSecret; }
    QVariantList remoteNodes() const { return m_nodeProfiles.toVariantList(); }
    QString downloadSpeedText() const;
    QString uploadSpeedText() const;
    qint64 globalDownSpeed() const { return m_globalDownSpeed; }
    qint64 globalUpSpeed() const { return m_globalUpSpeed; }
    QVariantList downSpeedHistory() const { return m_speedScheduler.downSpeedHistory(); }
    QVariantList upSpeedHistory() const { return m_speedScheduler.upSpeedHistory(); }
    qint64 peakHistorySpeed() const { return m_speedScheduler.peakHistorySpeed(); }
    int globalDownLimitKbps() const { return m_speedScheduler.globalDownLimitKbps(); }
    int globalUpLimitKbps() const { return m_speedScheduler.globalUpLimitKbps(); }
    bool scheduleLimitEnabled() const { return m_speedScheduler.scheduleEnabled(); }
    QString scheduleStartTime() const { return SpeedLimitScheduler::formatMinutesHHMM(m_speedScheduler.startMinutes()); }
    QString scheduleEndTime() const { return SpeedLimitScheduler::formatMinutesHHMM(m_speedScheduler.endMinutes()); }
    int scheduledDownLimitKbps() const { return m_speedScheduler.scheduledDownLimitKbps(); }
    int scheduledUpLimitKbps() const { return m_speedScheduler.scheduledUpLimitKbps(); }
    bool scheduleLimitActive() const { return m_speedScheduler.isScheduleCurrentlyActive(); }
    QString speedLimitBadge() const { return m_speedScheduler.summaryBadge(); }
    bool clipboardMonitorEnabled() const { return m_clipboardMonitor.isEnabled(); }
    void setClipboardMonitorEnabled(bool enabled);
    QString pendingClipboardUrl() const { return m_pendingClipboardUrl; }
    bool bridgeEnabled() const { return m_bridgeEnabled; }
    void setBridgeEnabled(bool enabled);
    bool bridgeRunning() const { return m_browserBridge.isListening(); }
    int bridgePort() const { return m_browserBridge.isListening() ? m_browserBridge.port() : BrowserBridgeServer::kDefaultPort; }
    QString bridgeToken() const { return m_browserBridge.token(); }
    bool keepAliveEnabled() const { return m_keepAliveEnabled; }
    void setKeepAliveEnabled(bool enabled);
    QString defaultDownloadDir() const { return m_defaultDownloadDir; }
    QString proxyMode() const { return m_proxyMode; }
    QString manualProxyUrl() const { return m_manualProxyUrl; }
    QString effectiveProxyUrl() const { return m_effectiveProxyUrl; }
    bool proxyActive() const { return !m_effectiveProxyUrl.isEmpty() || !m_effectiveLtProxyUrl.isEmpty(); }
    QString proxyStatusSummary() const { return m_proxyStatusSummary; }
    QString systemProxyPreview() const { return m_systemProxyPreview; }
    QString proxyBadgeLabel() const;
    bool engineMissing() const;
    bool engineStopped() const;
    bool engineInstalling() const { return m_installer.isInstalling(); }
    QString engineInstallStatus() const { return m_engineInstallStatus; }
    bool previewLoading() const { return m_previewLoading; }
    QString previewName() const { return m_previewName; }
    QVariantList previewFiles() const { return m_previewFiles; }
    QString previewError() const { return m_previewError; }
    QString btEngine() const { return m_btEngine; }
    QString btEngineLabel() const;
    bool libtorrentAvailable() const { return LibtorrentEngine::isAvailable(); }
    bool darkMode() const { return m_darkMode; }
    void setDarkMode(bool dark);
    QString appVersion() const;

    Q_INVOKABLE void initialize();
    Q_INVOKABLE void setBtEngine(const QString &engine);
    Q_INVOKABLE void installLocalEngine();
    Q_INVOKABLE void startLocalEngine();
    Q_INVOKABLE void parseTorrentFile(const QUrl &fileUrl);
    Q_INVOKABLE void startMagnetPreview(const QString &magnetUri);
    Q_INVOKABLE void cancelPreview();
    Q_INVOKABLE void clearPreview();
    Q_INVOKABLE void submitPreviewDownload(const QString &dir, const QVariantList &selectedIndices);
    Q_INVOKABLE void switchToLocalNode();
    Q_INVOKABLE void switchToRemoteNode(const QString &url, const QString &secret, const QString &name = QString());
    Q_INVOKABLE void switchToNodeById(const QString &nodeId);
    Q_INVOKABLE QString saveRemoteNode(const QString &id, const QString &name, const QString &url, const QString &secret);
    Q_INVOKABLE void deleteRemoteNode(const QString &id);
    Q_INVOKABLE void setSpeedLimitConfig(int globalDownKbps,
                                         int globalUpKbps,
                                         bool scheduleEnabled,
                                         const QString &startHHMM,
                                         const QString &endHHMM,
                                         int scheduledDownKbps,
                                         int scheduledUpKbps);
    Q_INVOKABLE void dismissClipboardLink();
    Q_INVOKABLE void checkClipboardNow();
    Q_INVOKABLE void regenerateBridgeToken();
    Q_INVOKABLE void setProxyConfig(const QString &mode, const QString &manualUrl);
    Q_INVOKABLE void refreshSystemProxy();
    Q_INVOKABLE void detectSystemProxyPreview();
    Q_INVOKABLE QString validateManualProxy(const QString &rawInput) const;
    Q_INVOKABLE void setFilter(const QString &filter);
    Q_INVOKABLE void setSearchQuery(const QString &query);
    Q_INVOKABLE void addUri(const QString &uri, const QString &dir, int split);
    Q_INVOKABLE void addUris(const QString &rawText, const QString &dir, int split);
    Q_INVOKABLE void toggleTask(const QString &gid, const QString &status);
    Q_INVOKABLE void retryTask(const QString &gid);
    Q_INVOKABLE void removeTask(const QString &gid, const QString &status, bool deleteFiles = false);
    Q_INVOKABLE void updateSelectedFiles(const QString &gid, const QVariantList &selectedIndices);
    Q_INVOKABLE void pauseAll();
    Q_INVOKABLE void unpauseAll();
    Q_INVOKABLE void openTaskLocation(const QString &dir, const QString &filePath = QString());
    Q_INVOKABLE void copyToClipboard(const QString &text, const QString &label = QStringLiteral("链接"));
    Q_INVOKABLE QString urlToLocalPath(const QUrl &url) const;
    Q_INVOKABLE void notifyToast(const QString &message);
    Q_INVOKABLE QString formatBytes(qint64 bytes) const;
    Q_INVOKABLE QString formatSpeed(qint64 bytesPerSec) const;

signals:
    void stateChanged();
    void nodesChanged();
    void speedChanged();
    void speedHistoryChanged();
    void speedSettingsChanged();
    void clipboardSettingsChanged();
    void clipboardLinkChanged();
    void bridgeChanged();
    void mobileSettingsChanged();
    void proxyChanged();
    void engineInstallChanged();
    void previewChanged();
    void btEngineChanged();
    void darkModeChanged();
    void toastMessage(const QString &message);

private:
    void resolveAndApplyProxy(bool notifyUser);
    void applyResolvedProxy(const ProxyDetectionResult &detected, bool notifyUser);
    void applyEffectiveSpeedLimits(qint64 downBytesPerSec, qint64 upBytesPerSec);
    void updateAuxiliaryNetworkProxies();
    void loadPreviewFromBytes(const QByteArray &torrentBytes);
    void syncMergedTasks();
    void updateAdaptivePollInterval();
    void updateMobileKeepAlive();
    void recordCompletedTasks(const QList<DownloadTask> &tasks, const QString &engine);
    void deleteLocalTaskFiles(const DownloadTask &task);
    bool useLocalLibtorrent() const;
    bool useLocalNativeHttp() const;
    QString normalizeTargetDir(const QString &dir) const;
    static QString generateLocalRpcSecret();

    TaskListModel m_taskModel;
    Aria2RpcClient m_rpc;
    Aria2ProcessManager m_processManager;
    Aria2EngineInstaller m_installer;
    BtTrackerManager m_trackerManager;
    LibtorrentEngine m_libtorrent;
    NativeHttpEngine m_nativeHttp;
    HistoryDatabase m_historyDb;
    SpeedLimitScheduler m_speedScheduler;
    ClipboardMonitor m_clipboardMonitor;
    NodeProfileManager m_nodeProfiles;
    BrowserBridgeServer m_browserBridge;

    QTimer m_pollTimer;
    QTimer m_speedSampleTimer;
    QElapsedTimer m_localStartupGrace;
    QElapsedTimer m_lastRpcErrorToast;
    QString m_lastRpcErrorMsg;

    QList<DownloadTask> m_aria2Tasks;
    QList<DownloadTask> m_libtorrentTasks;
    QList<DownloadTask> m_nativeHttpTasks;
    QList<DownloadTask> m_historyTasks;
    QSet<QString> m_recordedCompletedGids;
    QSet<QString> m_failedHistoryGids;
    QSet<QString> m_removedGids;
    qint64 m_aria2DownSpeed = 0;
    qint64 m_aria2UpSpeed = 0;
    qint64 m_ltDownSpeed = 0;
    qint64 m_ltUpSpeed = 0;
    qint64 m_nativeDownSpeed = 0;

    bool m_rpcConnected = false;
    bool m_initialized = false;
    bool m_bridgeEnabled = true;
    bool m_keepAliveEnabled = true;
    QString m_localRpcSecret;
    QString m_statusBanner{QStringLiteral("正在启动本机引擎...")};
    QString m_activeNodeId{QStringLiteral("local")};
    QString m_activeNodeLabel{QStringLiteral("本机 · 127.0.0.1:6800")};
    QString m_remoteRpcUrl{QStringLiteral("http://192.168.1.100:6800/jsonrpc")};
    QString m_remoteRpcSecret;
    QString m_defaultDownloadDir;
    qint64 m_globalDownSpeed = 0;
    qint64 m_globalUpSpeed = 0;
    QString m_pendingClipboardUrl;
    QString m_proxyMode{QStringLiteral("system")};
    QString m_manualProxyUrl;
    QString m_effectiveProxyUrl;   // HTTP/HTTPS for aria2 & external fetches
    QString m_effectiveLtProxyUrl; // HTTP/HTTPS or SOCKS5 for libtorrent
    QString m_effectiveNoProxy;
    QString m_proxyStatusSummary;
    QString m_systemProxyPreview{QStringLiteral("正在检测系统代理...")};
    QString m_engineInstallStatus;
    quint64 m_proxyDetectGen = 0;
    quint64 m_proxyPreviewGen = 0;

    bool m_previewLoading = false;
    QByteArray m_previewTorrentBytes;
    QString m_previewName;
    QVariantList m_previewFiles;
    QString m_previewError;
    QString m_btEngine{QStringLiteral("libtorrent")};
    bool m_darkMode = false;
};
