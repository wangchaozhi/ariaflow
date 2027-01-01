#include "AppController.h"
#include "TorrentParser.h"
#include "mobile/MobilePlatformHelper.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QMetaObject>
#include <QNetworkProxy>
#include <QPointer>
#include <QRandomGenerator>
#include <QRunnable>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleHints>
#include <QThreadPool>
#include <QUrl>
#include <algorithm>

#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <QProcess>
#include <QProcessEnvironment>
#endif

#ifndef ARIAFLOW_VERSION
#define ARIAFLOW_VERSION "0.2.0"
#endif

namespace {

bool isPathWithinDirectory(const QString &candidatePath, const QString &baseDir) {
    const QString canonBase = QFileInfo(baseDir).canonicalFilePath();
    const QString canonTarget = QFileInfo(candidatePath).canonicalFilePath();
    if (canonBase.isEmpty() || canonTarget.isEmpty()) {
        return false;
    }
    if (canonTarget == canonBase) {
        return true;
    }
    const QString prefix = canonBase.endsWith(QLatin1Char('/')) ? canonBase : (canonBase + QLatin1Char('/'));
    return canonTarget.startsWith(prefix);
}

#if defined(Q_OS_LINUX) && !defined(Q_OS_ANDROID)
QProcessEnvironment cleanDesktopEnvironment() {
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove(QStringLiteral("LD_LIBRARY_PATH"));
    env.remove(QStringLiteral("QT_PLUGIN_PATH"));
    env.remove(QStringLiteral("QML_IMPORT_PATH"));
    env.remove(QStringLiteral("QML2_IMPORT_PATH"));
    return env;
}
#endif

QNetworkProxy networkProxyFromUrl(const QString &proxyUrl) {
    const QString trimmed = proxyUrl.trimmed();
    if (trimmed.isEmpty()) {
        return QNetworkProxy(QNetworkProxy::NoProxy);
    }
    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || url.port() <= 0) {
        return QNetworkProxy(QNetworkProxy::NoProxy);
    }
    const QString scheme = url.scheme().toLower();
    QNetworkProxy::ProxyType type = QNetworkProxy::HttpProxy;
    if (scheme == QStringLiteral("socks5") || scheme == QStringLiteral("socks5h")) {
        type = QNetworkProxy::Socks5Proxy;
    }
    return QNetworkProxy(type, url.host(), static_cast<quint16>(url.port()), url.userName(), url.password());
}

} // namespace

QString AppController::generateLocalRpcSecret() {
    QByteArray bytes(24, Qt::Uninitialized);
    auto *rng = QRandomGenerator::system();
    for (int i = 0; i < bytes.size(); i += 4) {
        const quint32 v = rng->generate();
        bytes[i] = static_cast<char>(v & 0xFF);
        bytes[i + 1] = static_cast<char>((v >> 8) & 0xFF);
        bytes[i + 2] = static_cast<char>((v >> 16) & 0xFF);
        bytes[i + 3] = static_cast<char>((v >> 24) & 0xFF);
    }
    return QString::fromLatin1(bytes.toHex());
}

AppController::AppController(QObject *parent)
    : QObject(parent), m_localRpcSecret(generateLocalRpcSecret()) {
    m_defaultDownloadDir = MobilePlatformHelper::defaultDownloadDirectory();

    if (MobilePlatformHelper::isMobilePlatform()) {
        m_activeNodeLabel = QStringLiteral("本机 · 内置 HTTP 引擎");
        m_statusBanner = QStringLiteral("本机就绪 · HTTP/HTTPS 直链引擎");
    }

    connect(&m_processManager, &Aria2ProcessManager::daemonStatusChanged, this, [this](bool running, const QString &msg) {
        if (m_activeNodeId == QStringLiteral("local") && !useLocalNativeHttp() && !m_rpcConnected) {
            m_statusBanner = msg;
            emit stateChanged();
        }
        if (running && m_activeNodeId == QStringLiteral("local") && !useLocalNativeHttp()) {
            QTimer::singleShot(250, this, [this]() {
                if (m_activeNodeId == QStringLiteral("local") && !useLocalNativeHttp()) {
                    m_rpc.refreshAll();
                }
            });
        }
    });

    connect(&m_rpc, &Aria2RpcClient::connectionStateChanged, this, [this](bool connected, const QString &msg) {
        if (useLocalNativeHttp()) {
            return;
        }
        const bool newlyConnected = connected && !m_rpcConnected;
        m_rpcConnected = connected;
        if (connected) {
            m_statusBanner = QStringLiteral("已连接 · ") + m_activeNodeLabel;
            if (newlyConnected) {
                const EffectiveSpeedLimits lim = m_speedScheduler.currentEffectiveLimits();
                if (m_activeNodeId == QStringLiteral("local")) {
                    m_rpc.setGlobalProxy(m_effectiveProxyUrl, m_effectiveNoProxy);
                    m_rpc.setBtTrackers(m_trackerManager.cachedOrDefaultTrackers());
                }
                if (m_activeNodeId == QStringLiteral("local") || lim.downloadBytesPerSec > 0 || lim.uploadBytesPerSec > 0) {
                    m_rpc.setGlobalSpeedLimits(lim.downloadBytesPerSec, lim.uploadBytesPerSec);
                }
            }
        } else if (m_activeNodeId == QStringLiteral("local") &&
                   m_processManager.isRunning() &&
                   m_localStartupGrace.isValid() &&
                   m_localStartupGrace.elapsed() < 2800) {
            m_statusBanner = QStringLiteral("正在启动本机 aria2c 引擎...");
        } else if (m_activeNodeId == QStringLiteral("local") &&
                   !m_processManager.isRunning() &&
                   !m_processManager.statusMessage().isEmpty()) {
            m_statusBanner = m_processManager.statusMessage();
        } else {
            m_statusBanner = QStringLiteral("未连接 RPC：") + msg;
        }
        updateAdaptivePollInterval();
        emit stateChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::webSocketStateChanged, this, [this](bool) {
        updateAdaptivePollInterval();
        emit stateChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::taskNotificationReceived, this, [this](const QString &eventMethod, const QString &) {
        if (eventMethod == QStringLiteral("aria2.onDownloadComplete") ||
            eventMethod == QStringLiteral("aria2.onBtDownloadComplete")) {
            emit toastMessage(QStringLiteral("有下载任务已完成"));
        } else if (eventMethod == QStringLiteral("aria2.onDownloadError")) {
            emit toastMessage(QStringLiteral("有下载任务出现错误，请查看任务详情"));
        }
    });

    connect(&m_rpc, &Aria2RpcClient::globalStatUpdated, this, [this](qint64 down, qint64 up, int, int, int) {
        if (useLocalNativeHttp()) {
            return;
        }
        m_aria2DownSpeed = down;
        m_aria2UpSpeed = up;
        const bool includeLt = (m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable());
        m_globalDownSpeed = m_aria2DownSpeed + (includeLt ? m_ltDownSpeed : 0);
        m_globalUpSpeed = m_aria2UpSpeed + (includeLt ? m_ltUpSpeed : 0);
        emit speedChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::tasksUpdated, this, [this](const QList<DownloadTask> &tasks) {
        if (useLocalNativeHttp()) {
            return;
        }
        m_aria2Tasks.clear();
        m_aria2Tasks.reserve(tasks.size());
        for (const DownloadTask &t : tasks) {
            if (!m_removedGids.contains(t.gid)) {
                m_aria2Tasks.append(t);
            }
        }
        if (m_activeNodeId == QStringLiteral("local")) {
            recordCompletedTasks(m_aria2Tasks, QStringLiteral("aria2"));
        }
        syncMergedTasks();
        updateAdaptivePollInterval();
    });

    connect(&m_rpc, &Aria2RpcClient::rpcError, this, [this](const QString &msg) {
        if (msg == m_lastRpcErrorMsg && m_lastRpcErrorToast.isValid() && m_lastRpcErrorToast.elapsed() < 5000) {
            return;
        }
        m_lastRpcErrorMsg = msg;
        m_lastRpcErrorToast.restart();
        emit toastMessage(QStringLiteral("RPC 错误：") + msg);
    });

    connect(&m_rpc, &Aria2RpcClient::actionSucceeded, this, [this](const QString &tag) {
        if (tag == QStringLiteral("addUri") || tag == QStringLiteral("addTorrent")) {
            emit toastMessage(QStringLiteral("已提交下载任务到 aria2"));
        } else if (tag == QStringLiteral("selectFiles")) {
            emit toastMessage(QStringLiteral("已更新 BT 文件选择，立即生效"));
        }
    });

    connect(&m_rpc, &Aria2RpcClient::magnetMetadataReady, this, [this](const QByteArray &bytes) {
        m_previewLoading = false;
        loadPreviewFromBytes(bytes);
    });

    connect(&m_rpc, &Aria2RpcClient::magnetMetadataFailed, this, [this](const QString &msg) {
        m_previewLoading = false;
        m_previewError = msg;
        emit previewChanged();
    });

    // Native HTTP engine signals (mobile on-device downloads)
    connect(&m_nativeHttp, &NativeHttpEngine::tasksChanged, this, [this]() {
        m_nativeHttpTasks = m_nativeHttp.pollTasks(m_nativeDownSpeed);
        recordCompletedTasks(m_nativeHttpTasks, QStringLiteral("native_http"));
        if (useLocalNativeHttp()) {
            m_globalDownSpeed = m_nativeDownSpeed;
            m_globalUpSpeed = 0;
            emit speedChanged();
        }
        syncMergedTasks();
        updateAdaptivePollInterval();
        updateMobileKeepAlive();
    });
    connect(&m_nativeHttp, &NativeHttpEngine::taskCompleted, this, [this](const QString &, const QString &name) {
        emit toastMessage(QStringLiteral("下载完成：") + name);
    });
    connect(&m_nativeHttp, &NativeHttpEngine::taskError, this, [this](const QString &, const QString &message) {
        emit toastMessage(QStringLiteral("下载出错：") + message);
    });

    connect(&m_installer, &Aria2EngineInstaller::installingChanged, this, &AppController::engineInstallChanged);
    connect(&m_installer, &Aria2EngineInstaller::progressMessage, this, [this](const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
    });
    connect(&m_installer, &Aria2EngineInstaller::installFinished, this, [this](bool success, const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
        emit toastMessage(msg);
        m_processManager.refreshBinaryCache();
        if (success) {
            m_localStartupGrace.restart();
            m_processManager.startLocalDaemon(6800, m_localRpcSecret, m_trackerManager.cachedOrDefaultTrackers());
            QTimer::singleShot(300, this, [this]() { m_rpc.refreshAll(); });
        }
        emit stateChanged();
    });

    connect(&m_trackerManager, &BtTrackerManager::trackersUpdated, this, [this](const QString &trackers, int count) {
        if (m_activeNodeId == QStringLiteral("local") && !useLocalNativeHttp() && m_rpcConnected) {
            m_rpc.setBtTrackers(trackers);
        }
        if (LibtorrentEngine::isAvailable()) {
            m_libtorrent.addTrackers(trackers.split(QLatin1Char(','), Qt::SkipEmptyParts));
        }
        if (!MobilePlatformHelper::isMobilePlatform()) {
            emit toastMessage(QStringLiteral("已自动更新 %1 个 BT Tracker 节点").arg(count));
        }
    });

    // Multi-node profiles
    connect(&m_nodeProfiles, &NodeProfileManager::profilesChanged, this, &AppController::nodesChanged);

    // Speed limit scheduler & bandwidth curve
    connect(&m_speedScheduler, &SpeedLimitScheduler::configChanged, this, &AppController::speedSettingsChanged);
    connect(&m_speedScheduler, &SpeedLimitScheduler::historyChanged, this, &AppController::speedHistoryChanged);
    connect(&m_speedScheduler, &SpeedLimitScheduler::effectiveLimitsChanged, this,
            [this](qint64 downBps, qint64 upBps, bool) {
                applyEffectiveSpeedLimits(downBps, upBps);
                emit speedSettingsChanged();
            });

    // Clipboard link monitor
    connect(&m_clipboardMonitor, &ClipboardMonitor::enabledChanged, this, &AppController::clipboardSettingsChanged);
    connect(&m_clipboardMonitor, &ClipboardMonitor::linkDetected, this, [this](const QString &url) {
        if (m_pendingClipboardUrl != url) {
            m_pendingClipboardUrl = url;
            emit clipboardLinkChanged();
        }
    });

    // Browser extension bridge (desktop)
    connect(&m_browserBridge, &BrowserBridgeServer::statusChanged, this, &AppController::bridgeChanged);
    connect(&m_browserBridge, &BrowserBridgeServer::tokenChanged, this, &AppController::bridgeChanged);
    connect(&m_browserBridge, &BrowserBridgeServer::downloadRequested, this,
            [this](const QString &url, const QString &dir, int split, const QString &) {
                addUri(url, dir, split);
                emit toastMessage(QStringLiteral("已接收浏览器扩展提交的下载任务"));
            });

    QSettings settings;
    m_proxyMode = settings.value(QStringLiteral("network/proxyMode"), QStringLiteral("system")).toString();
    m_manualProxyUrl = settings.value(QStringLiteral("network/manualProxyUrl")).toString();
    const QString savedRemoteUrl = settings.value(QStringLiteral("remote/url")).toString().trimmed();
    if (!savedRemoteUrl.isEmpty()) {
        m_remoteRpcUrl = savedRemoteUrl;
    }
    m_remoteRpcSecret = settings.value(QStringLiteral("remote/secret")).toString();
    m_bridgeEnabled = settings.value(QStringLiteral("bridge/enabled"), !MobilePlatformHelper::isMobilePlatform()).toBool();
    m_keepAliveEnabled = settings.value(QStringLiteral("mobile/keepAliveEnabled"), true).toBool();

    if (settings.contains(QStringLiteral("ui/darkMode"))) {
        m_darkMode = settings.value(QStringLiteral("ui/darkMode"), false).toBool();
    } else if (QGuiApplication::styleHints()) {
        m_darkMode = (QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark);
    }

    const QString savedBtEngine = settings.value(QStringLiteral("bt/engine"), QStringLiteral("libtorrent")).toString();
    if (savedBtEngine == QStringLiteral("aria2") || !LibtorrentEngine::isAvailable()) {
        m_btEngine = QStringLiteral("aria2");
    } else {
        m_btEngine = QStringLiteral("libtorrent");
    }

    m_nodeProfiles.load();
    m_speedScheduler.loadSettings();

    m_pollTimer.setInterval(1200);
    connect(&m_pollTimer, &QTimer::timeout, this, [this]() {
        if (useLocalNativeHttp()) {
            m_nativeHttpTasks = m_nativeHttp.pollTasks(m_nativeDownSpeed);
            recordCompletedTasks(m_nativeHttpTasks, QStringLiteral("native_http"));
            m_globalDownSpeed = m_nativeDownSpeed;
            m_globalUpSpeed = 0;
            emit speedChanged();
            syncMergedTasks();
            updateMobileKeepAlive();
            return;
        }

        m_rpc.refreshAll();
        if (m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable()) {
            m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
            recordCompletedTasks(m_libtorrentTasks, QStringLiteral("libtorrent"));
            m_globalDownSpeed = m_aria2DownSpeed + m_ltDownSpeed;
            m_globalUpSpeed = m_aria2UpSpeed + m_ltUpSpeed;
            emit speedChanged();
            syncMergedTasks();
        }
    });

    // Steady 1-second bandwidth curve sampler
    m_speedSampleTimer.setInterval(1000);
    connect(&m_speedSampleTimer, &QTimer::timeout, this, [this]() {
        m_speedScheduler.recordSpeedSample(m_globalDownSpeed, m_globalUpSpeed);
    });
}

AppController::~AppController() {
    m_pollTimer.stop();
    m_speedSampleTimer.stop();
    m_speedScheduler.stopMonitoring();
    m_browserBridge.stop();
    m_rpc.disconnectWebSocket();
    MobilePlatformHelper::stopKeepAliveService();

    if (m_processManager.isRunning()) {
        if (m_activeNodeId == QStringLiteral("local") && m_rpcConnected) {
            m_rpc.shutdown();
            m_processManager.waitForExit(1200);
        }
        m_processManager.stopLocalDaemon();
    }
}

bool AppController::isMobilePlatform() const {
    return MobilePlatformHelper::isMobilePlatform();
}

bool AppController::isAndroid() const {
    return MobilePlatformHelper::isAndroid();
}

bool AppController::isIos() const {
    return MobilePlatformHelper::isIos();
}

bool AppController::useLocalNativeHttp() const {
    return m_activeNodeId == QStringLiteral("local") && MobilePlatformHelper::isMobilePlatform();
}

bool AppController::rpcConnected() const {
    if (useLocalNativeHttp()) {
        return true;
    }
    return m_rpcConnected;
}

QString AppController::localNodeDescription() const {
    if (MobilePlatformHelper::isMobilePlatform()) {
        return QStringLiteral("本机移动端内置引擎 (HTTP/HTTPS 断点续传)");
    }
    return QStringLiteral("本机内置节点 (127.0.0.1:6800 · aria2 + libtorrent)");
}

QString AppController::rpcUrl() const {
    if (useLocalNativeHttp()) {
        return QStringLiteral("本机目录: ") + m_defaultDownloadDir;
    }
    return m_rpc.endpoint().toString();
}

QString AppController::appVersion() const {
    return QStringLiteral(ARIAFLOW_VERSION);
}

void AppController::setDarkMode(bool dark) {
    if (m_darkMode == dark) {
        return;
    }
    m_darkMode = dark;
    QSettings settings;
    settings.setValue(QStringLiteral("ui/darkMode"), m_darkMode);
    emit darkModeChanged();
}

void AppController::setClipboardMonitorEnabled(bool enabled) {
    m_clipboardMonitor.setEnabled(enabled);
    if (!enabled && !m_pendingClipboardUrl.isEmpty()) {
        m_pendingClipboardUrl.clear();
        emit clipboardLinkChanged();
    }
}

void AppController::setBridgeEnabled(bool enabled) {
    if (MobilePlatformHelper::isMobilePlatform()) {
        return;
    }
    if (m_bridgeEnabled == enabled) {
        return;
    }
    m_bridgeEnabled = enabled;
    QSettings settings;
    settings.setValue(QStringLiteral("bridge/enabled"), m_bridgeEnabled);
    if (m_bridgeEnabled) {
        m_browserBridge.start(BrowserBridgeServer::kDefaultPort);
    } else {
        m_browserBridge.stop();
    }
    emit bridgeChanged();
}

void AppController::regenerateBridgeToken() {
    m_browserBridge.regenerateToken();
    emit toastMessage(QStringLiteral("已重新生成浏览器扩展配对令牌"));
}

void AppController::setKeepAliveEnabled(bool enabled) {
    if (m_keepAliveEnabled == enabled) {
        return;
    }
    m_keepAliveEnabled = enabled;
    QSettings settings;
    settings.setValue(QStringLiteral("mobile/keepAliveEnabled"), m_keepAliveEnabled);
    emit mobileSettingsChanged();
    updateMobileKeepAlive();
}

void AppController::dismissClipboardLink() {
    if (!m_pendingClipboardUrl.isEmpty()) {
        m_clipboardMonitor.ignoreText(m_pendingClipboardUrl);
        m_pendingClipboardUrl.clear();
        emit clipboardLinkChanged();
    }
}

void AppController::checkClipboardNow() {
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        const QString candidate = ClipboardMonitor::extractDownloadableUrl(cb->text());
        if (!candidate.isEmpty()) {
            m_pendingClipboardUrl = candidate;
            emit clipboardLinkChanged();
        } else {
            emit toastMessage(QStringLiteral("剪贴板中未检测到可下载链接或磁力链"));
        }
    }
}

void AppController::setSpeedLimitConfig(int globalDownKbps,
                                        int globalUpKbps,
                                        bool scheduleEnabled,
                                        const QString &startHHMM,
                                        const QString &endHHMM,
                                        int scheduledDownKbps,
                                        int scheduledUpKbps) {
    const int startMin = SpeedLimitScheduler::parseHHMM(startHHMM, m_speedScheduler.startMinutes());
    const int endMin = SpeedLimitScheduler::parseHHMM(endHHMM, m_speedScheduler.endMinutes());
    m_speedScheduler.setGlobalLimitsKbps(globalDownKbps, globalUpKbps);
    m_speedScheduler.setScheduleConfig(scheduleEnabled, startMin, endMin, scheduledDownKbps, scheduledUpKbps);
    emit toastMessage(QStringLiteral("速度与定时限速配置已生效：") + m_speedScheduler.summaryBadge());
}

void AppController::applyEffectiveSpeedLimits(qint64 downBytesPerSec, qint64 upBytesPerSec) {
    m_nativeHttp.setDownloadSpeedLimit(downBytesPerSec);
    if (LibtorrentEngine::isAvailable()) {
        m_libtorrent.setGlobalSpeedLimits(downBytesPerSec, upBytesPerSec);
    }
    if (!useLocalNativeHttp() && m_rpcConnected) {
        m_rpc.setGlobalSpeedLimits(downBytesPerSec, upBytesPerSec);
    }
}

QString AppController::btEngineLabel() const {
    return (m_btEngine == QStringLiteral("libtorrent") && LibtorrentEngine::isAvailable())
        ? QStringLiteral("BT: libtorrent")
        : QStringLiteral("BT: aria2");
}

void AppController::setBtEngine(const QString &engine) {
    QString target = engine.trimmed().toLower();
    if (target == QStringLiteral("libtorrent") && !LibtorrentEngine::isAvailable()) {
        emit toastMessage(QStringLiteral("当前构建未内置 libtorrent，已保持使用 aria2"));
        target = QStringLiteral("aria2");
    } else if (target != QStringLiteral("aria2")) {
        target = QStringLiteral("libtorrent");
    }

    if (m_btEngine == target) {
        return;
    }
    m_btEngine = target;
    QSettings settings;
    settings.setValue(QStringLiteral("bt/engine"), m_btEngine);
    emit btEngineChanged();
    emit toastMessage(m_btEngine == QStringLiteral("libtorrent")
                          ? QStringLiteral("BT 下载引擎已切换为 libtorrent (uTP)，新任务生效")
                          : QStringLiteral("BT 下载引擎已切换为 aria2，新任务生效"));
}

bool AppController::useLocalLibtorrent() const {
    return m_activeNodeId == QStringLiteral("local")
        && LibtorrentEngine::isAvailable()
        && m_btEngine == QStringLiteral("libtorrent");
}

void AppController::recordCompletedTasks(const QList<DownloadTask> &tasks, const QString &engine) {
    if (!m_historyDb.isOpen()) {
        return;
    }
    QList<DownloadTask> toInsert;
    for (const DownloadTask &t : tasks) {
        const QString gid = t.gid.trimmed();
        if (t.status == QStringLiteral("complete") &&
            !gid.isEmpty() &&
            !m_recordedCompletedGids.contains(gid) &&
            !m_failedHistoryGids.contains(gid)) {
            toInsert.append(t);
        }
    }
    if (toInsert.isEmpty()) {
        return;
    }
    if (m_historyDb.upsertCompletedTasks(toInsert, engine)) {
        for (const DownloadTask &t : toInsert) {
            m_recordedCompletedGids.insert(t.gid.trimmed());
            m_historyTasks.erase(std::remove_if(m_historyTasks.begin(), m_historyTasks.end(),
                                                [&t](const DownloadTask &h) { return h.gid == t.gid; }),
                                 m_historyTasks.end());
            DownloadTask copy = t;
            copy.status = QStringLiteral("complete");
            copy.completedLength = copy.totalLength;
            copy.downloadSpeed = 0;
            copy.uploadSpeed = 0;
            m_historyTasks.prepend(copy);
        }
        while (m_historyTasks.size() > 200) {
            m_historyTasks.removeLast();
        }
    } else {
        for (const DownloadTask &t : toInsert) {
            m_failedHistoryGids.insert(t.gid.trimmed());
        }
    }
}

void AppController::syncMergedTasks() {
    QList<DownloadTask> combined;
    QSet<QString> seenGids;
    if (useLocalNativeHttp()) {
        for (const DownloadTask &t : m_nativeHttpTasks) {
            combined.append(t);
            seenGids.insert(t.gid);
        }
    } else {
        if (m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable()) {
            for (const DownloadTask &t : m_libtorrentTasks) {
                combined.append(t);
                seenGids.insert(t.gid);
            }
        }
        for (const DownloadTask &t : m_aria2Tasks) {
            if (!seenGids.contains(t.gid)) {
                combined.append(t);
                seenGids.insert(t.gid);
            }
        }
    }
    if (m_activeNodeId == QStringLiteral("local")) {
        for (const DownloadTask &h : m_historyTasks) {
            if (!seenGids.contains(h.gid)) {
                combined.append(h);
                seenGids.insert(h.gid);
            }
        }
    }
    m_taskModel.setAllTasks(combined);
}

void AppController::updateAdaptivePollInterval() {
    int intervalMs = 1200;
    if (useLocalNativeHttp()) {
        intervalMs = (m_nativeHttp.activeCount() > 0) ? 800 : 2500;
    } else {
        bool hasActive = false;
        for (const DownloadTask &t : m_aria2Tasks) {
            if (t.status == QStringLiteral("active") || t.status == QStringLiteral("waiting")) {
                hasActive = true;
                break;
            }
        }
        if (!hasActive && m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable()) {
            for (const DownloadTask &t : m_libtorrentTasks) {
                if (t.status == QStringLiteral("active") || t.status == QStringLiteral("waiting")) {
                    hasActive = true;
                    break;
                }
            }
        }
        if (hasActive) {
            intervalMs = 1000;
        } else if (m_rpc.isWebSocketConnected()) {
            intervalMs = 5000; // WebSocket push delivers instant notifications when idle
        } else {
            intervalMs = 2000;
        }
    }

    if (m_pollTimer.interval() != intervalMs) {
        m_pollTimer.setInterval(intervalMs);
    }
}

void AppController::updateMobileKeepAlive() {
    if (!MobilePlatformHelper::isAndroid()) {
        return;
    }
    if (!m_keepAliveEnabled) {
        MobilePlatformHelper::stopKeepAliveService();
        return;
    }
    const int active = m_nativeHttp.activeCount();
    if (active > 0) {
        MobilePlatformHelper::updateKeepAliveService(active, formatSpeed(m_nativeDownSpeed));
    } else {
        MobilePlatformHelper::updateKeepAliveService(0, QString());
    }
}

void AppController::initialize() {
    if (m_initialized) {
        return;
    }
    m_initialized = true;

    if (m_historyDb.open()) {
        m_historyTasks = m_historyDb.loadAllCompleted();
        for (const DownloadTask &h : m_historyTasks) {
            m_recordedCompletedGids.insert(h.gid);
        }
    }

    if (MobilePlatformHelper::isMobilePlatform()) {
        m_nativeHttp.restoreSavedTasks();
        m_nativeHttpTasks = m_nativeHttp.pollTasks(m_nativeDownSpeed);
        if (MobilePlatformHelper::isAndroid()) {
            MobilePlatformHelper::requestNotificationPermissionIfNeeded();
        }
    } else {
        if (LibtorrentEngine::isAvailable()) {
            m_libtorrent.restoreSavedTasks();
            m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        }
        m_localStartupGrace.restart();
        m_processManager.refreshBinaryCache();
        m_processManager.startLocalDaemon(6800, m_localRpcSecret, m_trackerManager.cachedOrDefaultTrackers());
        if (m_bridgeEnabled) {
            m_browserBridge.start(BrowserBridgeServer::kDefaultPort);
        }
    }

    QSettings settings;
    const QString lastNodeId = settings.value(QStringLiteral("nodes/lastActiveId"), QStringLiteral("local")).toString();
    if (lastNodeId != QStringLiteral("local") && !m_nodeProfiles.findById(lastNodeId).id.isEmpty()) {
        switchToNodeById(lastNodeId);
    } else {
        switchToLocalNode();
    }

    resolveAndApplyProxy(false);
    m_speedScheduler.startMonitoring();
    m_clipboardMonitor.start();
    if (!MobilePlatformHelper::isMobilePlatform()) {
        m_trackerManager.fetchLatestTrackers();
    }
    m_pollTimer.start();
    m_speedSampleTimer.start();
}

bool AppController::engineMissing() const {
    if (MobilePlatformHelper::isMobilePlatform()) {
        return false;
    }
    return m_activeNodeId == QStringLiteral("local") && !m_rpcConnected && !m_processManager.hasLocalBinary();
}

bool AppController::engineStopped() const {
    if (MobilePlatformHelper::isMobilePlatform()) {
        return false;
    }
    return m_activeNodeId == QStringLiteral("local") && !m_rpcConnected && m_processManager.hasLocalBinary() && !m_processManager.isRunning();
}

void AppController::installLocalEngine() {
    m_installer.install();
}

void AppController::startLocalEngine() {
    if (MobilePlatformHelper::isMobilePlatform()) {
        return;
    }
    m_localStartupGrace.restart();
    m_processManager.refreshBinaryCache();
    m_processManager.startLocalDaemon(6800, m_localRpcSecret, m_trackerManager.cachedOrDefaultTrackers());
    QTimer::singleShot(300, this, [this]() { m_rpc.refreshAll(); });
    emit stateChanged();
}

void AppController::loadPreviewFromBytes(const QByteArray &torrentBytes) {
    m_previewTorrentBytes.clear();
    m_previewName.clear();
    m_previewFiles.clear();
    m_previewError.clear();

    const ParsedTorrent parsed = TorrentParser::parseBytes(torrentBytes);
    if (!parsed.valid) {
        m_previewError = parsed.errorMessage.isEmpty() ? QStringLiteral("解析种子失败") : parsed.errorMessage;
        emit previewChanged();
        return;
    }

    m_previewTorrentBytes = torrentBytes;
    m_previewName = parsed.name;
    for (const TaskFile &f : parsed.files) {
        m_previewFiles.append(QVariantMap{
            {QStringLiteral("index"), f.index},
            {QStringLiteral("name"), f.name},
            {QStringLiteral("path"), f.path},
            {QStringLiteral("length"), f.length},
            {QStringLiteral("selected"), true}
        });
    }
    emit previewChanged();
}

void AppController::parseTorrentFile(const QUrl &fileUrl) {
    cancelPreview();
    const QString localPath = urlToLocalPath(fileUrl);
    QFile f(localPath);
    if (!f.exists()) {
        m_previewError = QStringLiteral("无法找到种子文件");
        emit previewChanged();
        return;
    }
    if (f.size() > TorrentParser::kMaxTorrentFileSize) {
        m_previewError = QStringLiteral("种子文件过大（超过 32 MB 限制）");
        emit previewChanged();
        return;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        m_previewError = QStringLiteral("无法打开种子文件");
        emit previewChanged();
        return;
    }
    loadPreviewFromBytes(f.read(TorrentParser::kMaxTorrentFileSize + 1));
}

void AppController::startMagnetPreview(const QString &magnetUri) {
    const QString trimmed = magnetUri.trimmed();
    if (trimmed.isEmpty()) {
        m_previewError = QStringLiteral("请输入磁力链接");
        emit previewChanged();
        return;
    }
    if (useLocalNativeHttp()) {
        m_previewError = QStringLiteral("移动端本机引擎仅支持 HTTP/HTTPS 直链；请切换至远程 NAS 节点下载磁力/BT 任务");
        emit previewChanged();
        return;
    }
    m_previewTorrentBytes.clear();
    m_previewName.clear();
    m_previewFiles.clear();
    m_previewError.clear();
    m_previewLoading = true;
    emit previewChanged();

    const QString metaDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation) + QStringLiteral("/ariaflow_meta");
    const bool allowAria2Fallback = (m_activeNodeId == QStringLiteral("local") && m_rpcConnected);
    m_rpc.resolveMagnetMetadata(trimmed, metaDir, allowAria2Fallback);
}

void AppController::cancelPreview() {
    m_rpc.cancelMagnetResolve();
    if (m_previewLoading) {
        m_previewLoading = false;
        emit previewChanged();
    }
}

void AppController::clearPreview() {
    m_rpc.cancelMagnetResolve();
    m_previewLoading = false;
    m_previewTorrentBytes.clear();
    m_previewName.clear();
    m_previewFiles.clear();
    m_previewError.clear();
    emit previewChanged();
}

QString AppController::normalizeTargetDir(const QString &dir) const {
    QString cleaned = dir.trimmed();
    if (cleaned.startsWith(QStringLiteral("file://"), Qt::CaseInsensitive)) {
        cleaned = QUrl(cleaned).toLocalFile();
    }
    if (cleaned.isEmpty() && m_activeNodeId == QStringLiteral("local")) {
        return m_defaultDownloadDir;
    }
    return cleaned;
}

void AppController::submitPreviewDownload(const QString &dir, const QVariantList &selectedIndices) {
    if (m_previewTorrentBytes.isEmpty()) {
        emit toastMessage(QStringLiteral("请先解析种子或磁力链接"));
        return;
    }
    if (useLocalNativeHttp()) {
        emit toastMessage(QStringLiteral("移动端本机引擎暂不支持 BT 种子，请切换至远程 NAS 节点"));
        return;
    }
    QList<int> indices;
    indices.reserve(selectedIndices.size());
    for (const QVariant &v : selectedIndices) {
        const int idx = v.toInt();
        if (idx > 0) {
            indices.append(idx);
        }
    }
    if (indices.isEmpty()) {
        emit toastMessage(QStringLiteral("请至少勾选一个要下载的文件"));
        return;
    }

    const QString targetDir = normalizeTargetDir(dir);
    if (useLocalLibtorrent()) {
        const QStringList trackers = m_trackerManager.cachedOrDefaultTrackers().split(QLatin1Char(','), Qt::SkipEmptyParts);
        QString err;
        if (m_libtorrent.addTorrentBytes(m_previewTorrentBytes, targetDir, indices, trackers, err)) {
            m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
            syncMergedTasks();
            clearPreview();
            emit toastMessage(QStringLiteral("已通过 libtorrent (uTP) 开始下载选中文件"));
        } else {
            emit toastMessage(QStringLiteral("libtorrent 添加失败：") + err);
        }
        return;
    }

    if (!m_rpcConnected) {
        emit toastMessage(QStringLiteral("当前未连接到 aria2 RPC"));
        return;
    }
    m_rpc.addTorrent(m_previewTorrentBytes, targetDir, indices);
    clearPreview();
}

QString AppController::proxyBadgeLabel() const {
    if (m_proxyMode == QStringLiteral("none")) {
        return QStringLiteral("直连");
    }
    if (m_proxyMode == QStringLiteral("manual")) {
        if (!m_effectiveProxyUrl.isEmpty()) {
            return QStringLiteral("手动代理");
        }
        if (!m_effectiveLtProxyUrl.isEmpty()) {
            return QStringLiteral("手动 SOCKS5");
        }
        return QStringLiteral("手动代理(未生效)");
    }
    if (!m_effectiveProxyUrl.isEmpty()) {
        return QStringLiteral("系统代理");
    }
    if (!m_effectiveLtProxyUrl.isEmpty()) {
        return QStringLiteral("系统 SOCKS5");
    }
    return QStringLiteral("系统代理(直连)");
}

QString AppController::validateManualProxy(const QString &rawInput) const {
    const QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty()) {
        return QStringLiteral("请填写代理地址，例如 http://127.0.0.1:7890");
    }
    const QString normalized = SystemProxyHelper::normalizeManualProxy(trimmed);
    if (normalized.isEmpty()) {
        return QStringLiteral("代理格式无效，请使用 http://host:port 或 socks5://host:port");
    }
    return {};
}

void AppController::setProxyConfig(const QString &mode, const QString &manualUrl) {
    if (mode == QStringLiteral("system") || mode == QStringLiteral("manual") || mode == QStringLiteral("none")) {
        m_proxyMode = mode;
    } else {
        m_proxyMode = QStringLiteral("system");
    }
    m_manualProxyUrl = manualUrl.trimmed();

    QSettings settings;
    settings.setValue(QStringLiteral("network/proxyMode"), m_proxyMode);
    settings.setValue(QStringLiteral("network/manualProxyUrl"), m_manualProxyUrl);

    resolveAndApplyProxy(true);
}

void AppController::refreshSystemProxy() {
    resolveAndApplyProxy(true);
}

void AppController::detectSystemProxyPreview() {
    const quint64 gen = ++m_proxyPreviewGen;
    m_systemProxyPreview = QStringLiteral("正在检测系统代理...");
    emit proxyChanged();

    QPointer<AppController> self(this);
    QThreadPool::globalInstance()->start(QRunnable::create([self, gen]() {
        const ProxyDetectionResult detected = SystemProxyHelper::detectSystemProxy();
        if (!self) {
            return;
        }
        QMetaObject::invokeMethod(self, [self, gen, detected]() {
            if (!self || gen != self->m_proxyPreviewGen) {
                return;
            }
            self->m_systemProxyPreview = detected.summary;
            emit self->proxyChanged();
        }, Qt::QueuedConnection);
    }));
}

void AppController::resolveAndApplyProxy(bool notifyUser) {
    if (m_proxyMode == QStringLiteral("none")) {
        ++m_proxyDetectGen;
        ProxyDetectionResult direct;
        direct.summary = QStringLiteral("已关闭代理（直连下载）");
        applyResolvedProxy(direct, notifyUser);
        return;
    }

    if (m_proxyMode == QStringLiteral("manual")) {
        ++m_proxyDetectGen;
        ProxyDetectionResult manual;
        const QString normalized = SystemProxyHelper::normalizeManualProxy(m_manualProxyUrl);
        if (normalized.isEmpty()) {
            manual.summary = m_manualProxyUrl.isEmpty()
                ? QStringLiteral("未填写手动代理地址（当前直连）")
                : QStringLiteral("手动代理格式无效（当前已回退直连）");
        } else if (normalized.startsWith(QStringLiteral("socks"), Qt::CaseInsensitive)) {
            manual.isSocksOnly = true;
            manual.socks5ProxyUrl = normalized;
            manual.summary = QStringLiteral("手动 SOCKS5 代理：%1（libtorrent / 本机 HTTP 引擎生效）")
                                 .arg(SystemProxyHelper::redactProxyUrl(normalized));
        } else {
            manual.proxyUrl = normalized;
            manual.summary = QStringLiteral("手动代理：%1").arg(SystemProxyHelper::redactProxyUrl(normalized));
        }
        applyResolvedProxy(manual, notifyUser);
        return;
    }

    const quint64 gen = ++m_proxyDetectGen;
    m_proxyStatusSummary = QStringLiteral("正在检测系统代理...");
    m_systemProxyPreview = m_proxyStatusSummary;
    emit proxyChanged();

    QPointer<AppController> self(this);
    QThreadPool::globalInstance()->start(QRunnable::create([self, gen, notifyUser]() {
        const ProxyDetectionResult detected = SystemProxyHelper::detectSystemProxy();
        if (!self) {
            return;
        }
        QMetaObject::invokeMethod(self, [self, gen, detected, notifyUser]() {
            if (!self || gen != self->m_proxyDetectGen) {
                return;
            }
            self->m_systemProxyPreview = detected.summary;
            self->applyResolvedProxy(detected, notifyUser);
        }, Qt::QueuedConnection);
    }));
}

void AppController::updateAuxiliaryNetworkProxies() {
    QNetworkProxy auxProxy(QNetworkProxy::NoProxy);
    if (!m_effectiveProxyUrl.isEmpty()) {
        auxProxy = networkProxyFromUrl(m_effectiveProxyUrl);
    } else if (!m_effectiveLtProxyUrl.isEmpty()) {
        auxProxy = networkProxyFromUrl(m_effectiveLtProxyUrl);
    }
    m_rpc.setExternalNetworkProxy(auxProxy);
    m_trackerManager.setNetworkProxy(auxProxy);
    m_installer.setNetworkProxy(auxProxy);
    m_nativeHttp.setProxy(auxProxy);
}

void AppController::applyResolvedProxy(const ProxyDetectionResult &detected, bool notifyUser) {
    m_effectiveProxyUrl = detected.proxyUrl;
    m_effectiveLtProxyUrl = !detected.proxyUrl.isEmpty() ? detected.proxyUrl : detected.socks5ProxyUrl;
    m_effectiveNoProxy = detected.noProxy;
    m_proxyStatusSummary = detected.summary;

    updateAuxiliaryNetworkProxies();

    if (LibtorrentEngine::isAvailable()) {
        m_libtorrent.setProxy(m_effectiveLtProxyUrl);
    }

    if (m_activeNodeId == QStringLiteral("local") && !useLocalNativeHttp() && m_rpcConnected) {
        m_rpc.setGlobalProxy(m_effectiveProxyUrl, m_effectiveNoProxy);
        if (notifyUser) {
            m_rpc.applyProxyToRunningTasks(m_effectiveProxyUrl, m_effectiveNoProxy);
        }
    }

    emit proxyChanged();
    if (notifyUser) {
        emit toastMessage(m_proxyStatusSummary);
    }
}

void AppController::switchToLocalNode() {
    m_activeNodeId = QStringLiteral("local");
    m_removedGids.clear();
    m_aria2Tasks.clear();
    m_aria2DownSpeed = 0;
    m_aria2UpSpeed = 0;
    m_speedScheduler.clearHistory();

    QSettings settings;
    settings.setValue(QStringLiteral("nodes/lastActiveId"), m_activeNodeId);

    if (MobilePlatformHelper::isMobilePlatform()) {
        m_rpc.disconnectWebSocket();
        m_rpcConnected = false;
        m_activeNodeLabel = QStringLiteral("本机 · 内置 HTTP 引擎");
        m_statusBanner = QStringLiteral("本机就绪 · HTTP/HTTPS 断点续传");
        m_nativeHttpTasks = m_nativeHttp.pollTasks(m_nativeDownSpeed);
        m_globalDownSpeed = m_nativeDownSpeed;
        m_globalUpSpeed = 0;
        m_browserBridge.setActiveNodeSummary(m_activeNodeLabel);
        syncMergedTasks();
        updateAdaptivePollInterval();
        emit speedChanged();
        emit stateChanged();
        return;
    }

    m_activeNodeLabel = QStringLiteral("本机 · 127.0.0.1:6800");
    m_browserBridge.setActiveNodeSummary(m_activeNodeLabel);
    m_rpc.setEndpoint(QUrl(QStringLiteral("http://127.0.0.1:6800/jsonrpc")), m_localRpcSecret);
    if (!m_processManager.isRunning() && m_processManager.hasLocalBinary()) {
        m_localStartupGrace.restart();
        m_processManager.startLocalDaemon(6800, m_localRpcSecret, m_trackerManager.cachedOrDefaultTrackers());
        QTimer::singleShot(300, this, [this]() {
            if (m_activeNodeId == QStringLiteral("local")) {
                m_rpc.refreshAll();
            }
        });
    } else {
        m_rpc.refreshAll();
    }
    syncMergedTasks();
    updateAdaptivePollInterval();
    emit stateChanged();
}

void AppController::switchToRemoteNode(const QString &url, const QString &secret, const QString &name) {
    const QString normUrl = NodeProfileManager::normalizeRpcUrl(url.trimmed().isEmpty() ? m_remoteRpcUrl : url);
    if (normUrl.isEmpty()) {
        emit toastMessage(QStringLiteral("远程 RPC 地址格式无效，例如 http://192.168.1.100:6800/jsonrpc"));
        return;
    }
    const QString profileId = m_nodeProfiles.saveProfile(QString(), name, normUrl, secret.trimmed());
    switchToNodeById(profileId);
}

QString AppController::saveRemoteNode(const QString &id,
                                      const QString &name,
                                      const QString &url,
                                      const QString &secret) {
    const QString savedId = m_nodeProfiles.saveProfile(id, name, url, secret);
    if (savedId.isEmpty()) {
        emit toastMessage(QStringLiteral("节点 RPC 地址格式无效，请检查 http(s)://host:port/jsonrpc"));
        return {};
    }
    if (m_activeNodeId == savedId) {
        switchToNodeById(savedId);
    } else {
        emit toastMessage(QStringLiteral("已保存远程节点配置"));
    }
    return savedId;
}

void AppController::deleteRemoteNode(const QString &id) {
    if (id == QStringLiteral("local") || id.trimmed().isEmpty()) {
        return;
    }
    const bool wasActive = (m_activeNodeId == id);
    if (m_nodeProfiles.removeProfile(id)) {
        emit toastMessage(QStringLiteral("已删除远程节点"));
        if (wasActive) {
            switchToLocalNode();
        }
    }
}

void AppController::switchToNodeById(const QString &nodeId) {
    if (nodeId == QStringLiteral("local") || nodeId.trimmed().isEmpty()) {
        switchToLocalNode();
        return;
    }
    const RemoteNodeProfile profile = m_nodeProfiles.findById(nodeId);
    if (profile.id.isEmpty()) {
        emit toastMessage(QStringLiteral("未找到该远程节点配置"));
        return;
    }

    const QUrl parsed(profile.url, QUrl::StrictMode);
    if (!parsed.isValid() || parsed.host().isEmpty()) {
        emit toastMessage(QStringLiteral("远程 RPC 地址格式无效"));
        return;
    }

    m_remoteRpcUrl = profile.url;
    m_remoteRpcSecret = profile.secret;
    QSettings settings;
    settings.setValue(QStringLiteral("remote/url"), m_remoteRpcUrl);
    settings.setValue(QStringLiteral("remote/secret"), m_remoteRpcSecret);
    settings.setValue(QStringLiteral("nodes/lastActiveId"), profile.id);

    m_activeNodeId = profile.id;
    m_activeNodeLabel = QStringLiteral("远程 · ") + profile.name;
    m_browserBridge.setActiveNodeSummary(m_activeNodeLabel);
    m_removedGids.clear();
    m_aria2Tasks.clear();
    m_aria2DownSpeed = 0;
    m_aria2UpSpeed = 0;
    m_globalDownSpeed = 0;
    m_globalUpSpeed = 0;
    m_speedScheduler.clearHistory();
    m_rpc.setEndpoint(parsed, m_remoteRpcSecret);
    m_rpc.refreshAll();
    syncMergedTasks();
    updateAdaptivePollInterval();
    emit speedChanged();
    emit stateChanged();
}

void AppController::setFilter(const QString &filter) {
    m_taskModel.setFilter(filter);
}

void AppController::setSearchQuery(const QString &query) {
    m_taskModel.setSearchQuery(query);
}

void AppController::addUris(const QString &rawText, const QString &dir, int split) {
    const QStringList lines = rawText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    int submitted = 0;
    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (!trimmed.isEmpty()) {
            addUri(trimmed, dir, split);
            ++submitted;
        }
    }
    if (submitted == 0) {
        emit toastMessage(QStringLiteral("请输入有效的下载链接"));
    }
}

void AppController::addUri(const QString &uri, const QString &dir, int split) {
    const QString trimmed = uri.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    const QString targetDir = normalizeTargetDir(dir);

    if (useLocalNativeHttp()) {
        if (trimmed.startsWith(QStringLiteral("magnet:"), Qt::CaseInsensitive)) {
            emit toastMessage(QStringLiteral("移动端本机引擎支持 HTTP/HTTPS 直链；BT/磁力任务请切换至远程 NAS 节点"));
            return;
        }
        const QString gid = m_nativeHttp.addUri(trimmed, targetDir);
        if (!gid.isEmpty()) {
            emit toastMessage(QStringLiteral("已开始本机下载任务"));
        } else {
            emit toastMessage(QStringLiteral("仅支持有效的 HTTP / HTTPS 下载链接"));
        }
        return;
    }

    if (useLocalLibtorrent() && trimmed.startsWith(QStringLiteral("magnet:"), Qt::CaseInsensitive)) {
        const QStringList trackers = m_trackerManager.cachedOrDefaultTrackers().split(QLatin1Char(','), Qt::SkipEmptyParts);
        QString err;
        if (m_libtorrent.addMagnetUri(trimmed, targetDir, trackers, err)) {
            m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
            syncMergedTasks();
            emit toastMessage(QStringLiteral("已通过 libtorrent (uTP) 开始磁力下载"));
        } else {
            emit toastMessage(QStringLiteral("磁力添加失败：") + err);
        }
        return;
    }
    if (!m_rpcConnected) {
        emit toastMessage(QStringLiteral("当前未连接到 aria2 RPC，请先启动本机引擎或配置远程节点"));
        return;
    }
    m_rpc.addUri(trimmed, targetDir, split);
}

void AppController::toggleTask(const QString &gid, const QString &status) {
    if (status == QStringLiteral("error")) {
        retryTask(gid);
        return;
    }
    if (NativeHttpEngine::isNativeGid(gid)) {
        if (status == QStringLiteral("active") || status == QStringLiteral("waiting")) {
            m_nativeHttp.pauseTask(gid);
            emit toastMessage(QStringLiteral("已暂停任务"));
        } else if (status == QStringLiteral("paused")) {
            m_nativeHttp.resumeTask(gid);
            emit toastMessage(QStringLiteral("已断点续传"));
        }
        return;
    }
    if (LibtorrentEngine::isLibtorrentGid(gid)) {
        if (status == QStringLiteral("active") || status == QStringLiteral("waiting")) {
            m_libtorrent.pauseTask(gid);
            emit toastMessage(QStringLiteral("已暂停 BT 任务"));
        } else if (status == QStringLiteral("paused")) {
            m_libtorrent.resumeTask(gid);
            emit toastMessage(QStringLiteral("已继续 BT 下载"));
        }
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
        return;
    }
    if (status == QStringLiteral("active") || status == QStringLiteral("waiting")) {
        m_rpc.pause(gid);
        emit toastMessage(QStringLiteral("已暂停任务"));
    } else if (status == QStringLiteral("paused")) {
        m_rpc.unpause(gid);
        emit toastMessage(QStringLiteral("已继续下载"));
    }
}

void AppController::retryTask(const QString &gid) {
    if (gid.trimmed().isEmpty()) {
        return;
    }
    if (NativeHttpEngine::isNativeGid(gid)) {
        m_nativeHttp.retryTask(gid);
        emit toastMessage(QStringLiteral("正在重试下载任务"));
        return;
    }
    if (LibtorrentEngine::isLibtorrentGid(gid)) {
        m_libtorrent.clearErrorAndResume(gid);
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
        emit toastMessage(QStringLiteral("正在重试 BT 任务"));
        return;
    }
    const QVariantMap info = m_taskModel.taskByGid(gid);
    const QString uri = info.value(QStringLiteral("uri")).toString().trimmed();
    const QString dir = info.value(QStringLiteral("dir")).toString().trimmed();
    if (uri.isEmpty()) {
        emit toastMessage(QStringLiteral("该任务缺少源链接，无法自动重试"));
        return;
    }
    removeTask(gid, QStringLiteral("error"), false);
    addUri(uri, dir, 16);
}

void AppController::deleteLocalTaskFiles(const DownloadTask &task) {
    if (m_activeNodeId != QStringLiteral("local") || task.dir.trimmed().isEmpty()) {
        return;
    }
    const QString baseDir = task.dir.trimmed();
    for (const TaskFile &f : task.files) {
        if (f.path.trimmed().isEmpty()) {
            continue;
        }
        QString full = f.path.trimmed();
        if (!QFileInfo(full).isAbsolute()) {
            full = QDir(baseDir).filePath(full);
        }
        if (QFileInfo::exists(full) && QFileInfo(full).isFile() && isPathWithinDirectory(full, baseDir)) {
            QFile::remove(full);
            const QString aria2Ctrl = full + QStringLiteral(".aria2");
            if (QFileInfo::exists(aria2Ctrl) && isPathWithinDirectory(aria2Ctrl, baseDir)) {
                QFile::remove(aria2Ctrl);
            }
        }
    }
}

void AppController::removeTask(const QString &gid, const QString &status, bool deleteFiles) {
    if (gid.trimmed().isEmpty()) {
        return;
    }

    DownloadTask snapshot;
    bool foundSnapshot = false;
    auto findInList = [&](const QList<DownloadTask> &list) {
        for (const DownloadTask &t : list) {
            if (t.gid == gid) {
                snapshot = t;
                foundSnapshot = true;
                return;
            }
        }
    };
    findInList(m_aria2Tasks);
    if (!foundSnapshot) findInList(m_nativeHttpTasks);
    if (!foundSnapshot) findInList(m_historyTasks);

    if (m_activeNodeId == QStringLiteral("local") && m_historyDb.isOpen()) {
        m_historyDb.removeByGid(gid);
        m_recordedCompletedGids.remove(gid);
        m_failedHistoryGids.remove(gid);
        m_historyTasks.erase(std::remove_if(m_historyTasks.begin(), m_historyTasks.end(),
                                            [&gid](const DownloadTask &h) { return h.gid == gid; }),
                             m_historyTasks.end());
    }

    if (NativeHttpEngine::isNativeGid(gid)) {
        m_nativeHttp.removeTask(gid, deleteFiles);
        if (deleteFiles && foundSnapshot) {
            deleteLocalTaskFiles(snapshot);
        }
        emit toastMessage(deleteFiles ? QStringLiteral("已移除任务并删除本地文件") : QStringLiteral("已移除任务"));
        return;
    }

    if (LibtorrentEngine::isLibtorrentGid(gid)) {
        m_libtorrent.removeTask(gid, deleteFiles);
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
        emit toastMessage(deleteFiles ? QStringLiteral("已移除 BT 任务并删除本地文件") : QStringLiteral("已移除 BT 任务"));
        return;
    }

    bool presentInAria2 = false;
    for (const DownloadTask &t : m_aria2Tasks) {
        if (t.gid == gid) {
            presentInAria2 = true;
            break;
        }
    }

    m_aria2Tasks.erase(std::remove_if(m_aria2Tasks.begin(), m_aria2Tasks.end(),
                                      [&gid](const DownloadTask &t) { return t.gid == gid; }),
                       m_aria2Tasks.end());

    if (presentInAria2 && m_rpcConnected) {
        m_removedGids.insert(gid);
        const bool stopped = (status == QStringLiteral("complete") ||
                              status == QStringLiteral("error") ||
                              status == QStringLiteral("removed"));
        m_rpc.remove(gid, stopped);
    }

    if (deleteFiles && foundSnapshot) {
        deleteLocalTaskFiles(snapshot);
    }

    syncMergedTasks();
    emit toastMessage(deleteFiles ? QStringLiteral("已移除任务并删除本地文件") : QStringLiteral("已移除任务"));
}

void AppController::updateSelectedFiles(const QString &gid, const QVariantList &selectedIndices) {
    QList<int> indices;
    indices.reserve(selectedIndices.size());
    for (const QVariant &v : selectedIndices) {
        const int idx = v.toInt();
        if (idx > 0) {
            indices.append(idx);
        }
    }
    if (indices.isEmpty()) {
        emit toastMessage(QStringLiteral("请至少勾选一个要下载的文件"));
        return;
    }
    if (LibtorrentEngine::isLibtorrentGid(gid)) {
        m_libtorrent.selectFiles(gid, indices);
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
        emit toastMessage(QStringLiteral("已更新 BT 文件选择，立即生效"));
        return;
    }
    m_rpc.selectFiles(gid, indices);
}

void AppController::pauseAll() {
    if (useLocalNativeHttp()) {
        m_nativeHttp.pauseAll();
        return;
    }
    if (m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable()) {
        m_libtorrent.pauseAll();
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
    }
    if (m_rpcConnected) {
        m_rpc.pauseAll();
    }
}

void AppController::unpauseAll() {
    if (useLocalNativeHttp()) {
        m_nativeHttp.resumeAll();
        return;
    }
    if (m_activeNodeId == QStringLiteral("local") && LibtorrentEngine::isAvailable()) {
        m_libtorrent.resumeAll();
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
    }
    if (m_rpcConnected) {
        m_rpc.unpauseAll();
    }
}

void AppController::openTaskLocation(const QString &dir, const QString &filePath) {
    if (m_activeNodeId != QStringLiteral("local")) {
        emit toastMessage(QStringLiteral("远程 NAS 节点的文件路径无法在本机直接打开"));
        return;
    }

    const QString targetDir = dir.trimmed().isEmpty() ? m_defaultDownloadDir : dir.trimmed();
    QString resolvedFile = filePath.trimmed();
    if (!resolvedFile.isEmpty() && !QFileInfo(resolvedFile).isAbsolute() && !targetDir.isEmpty()) {
        resolvedFile = QDir(targetDir).filePath(resolvedFile);
    }

#if defined(Q_OS_IOS)
    emit toastMessage(QStringLiteral("文件已保存至「文件 App › 我的 iPhone › AriaFlow」"));
    return;
#elif defined(Q_OS_ANDROID)
    if (!resolvedFile.isEmpty() && QFileInfo::exists(resolvedFile)) {
        if (QDesktopServices::openUrl(QUrl::fromLocalFile(resolvedFile))) {
            return;
        }
    }
    emit toastMessage(QStringLiteral("保存路径：") + targetDir);
    return;
#else
    if (!resolvedFile.isEmpty() && QFileInfo::exists(resolvedFile) &&
        (targetDir.isEmpty() || isPathWithinDirectory(resolvedFile, targetDir))) {
#ifdef Q_OS_MACOS
        if (QProcess::startDetached(QStringLiteral("open"), {QStringLiteral("-R"), resolvedFile})) {
            return;
        }
#elif defined(Q_OS_WIN)
        QProcess proc;
        proc.setProgram(QStringLiteral("explorer.exe"));
        proc.setNativeArguments(QStringLiteral("/select,\"%1\"").arg(QDir::toNativeSeparators(resolvedFile)));
        if (proc.startDetached()) {
            return;
        }
#elif defined(Q_OS_LINUX)
        const QString fileUri = QUrl::fromLocalFile(QFileInfo(resolvedFile).canonicalFilePath()).toString();
        QProcess dbusProc;
        dbusProc.setProcessEnvironment(cleanDesktopEnvironment());
        dbusProc.setProgram(QStringLiteral("dbus-send"));
        dbusProc.setArguments({
            QStringLiteral("--session"),
            QStringLiteral("--dest=org.freedesktop.FileManager1"),
            QStringLiteral("--type=method_call"),
            QStringLiteral("/org/freedesktop/FileManager1"),
            QStringLiteral("org.freedesktop.FileManager1.ShowItems"),
            QStringLiteral("array:string:") + fileUri,
            QStringLiteral("string:")
        });
        if (dbusProc.startDetached()) {
            return;
        }
        QProcess xdgProc;
        xdgProc.setProcessEnvironment(cleanDesktopEnvironment());
        xdgProc.setProgram(QStringLiteral("xdg-open"));
        xdgProc.setArguments({QFileInfo(resolvedFile).absolutePath()});
        if (xdgProc.startDetached()) {
            return;
        }
#endif
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(resolvedFile).absolutePath()));
        return;
    }

    if (QFileInfo::exists(targetDir)) {
#ifdef Q_OS_LINUX
        QProcess xdgProc;
        xdgProc.setProcessEnvironment(cleanDesktopEnvironment());
        xdgProc.setProgram(QStringLiteral("xdg-open"));
        xdgProc.setArguments({targetDir});
        if (xdgProc.startDetached()) {
            return;
        }
#endif
        QDesktopServices::openUrl(QUrl::fromLocalFile(targetDir));
    } else {
        emit toastMessage(QStringLiteral("目录不存在：") + targetDir);
    }
#endif
}

void AppController::copyToClipboard(const QString &text, const QString &label) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    m_clipboardMonitor.ignoreText(trimmed);
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(trimmed);
        emit toastMessage(QStringLiteral("已复制%1到剪贴板").arg(label));
    }
}

QString AppController::urlToLocalPath(const QUrl &url) const {
    if (url.isLocalFile()) {
        return QDir::toNativeSeparators(url.toLocalFile());
    }
    return url.toString();
}

void AppController::notifyToast(const QString &message) {
    if (!message.trimmed().isEmpty()) {
        emit toastMessage(message);
    }
}

QString AppController::downloadSpeedText() const {
    return formatSpeed(m_globalDownSpeed);
}

QString AppController::uploadSpeedText() const {
    return formatSpeed(m_globalUpSpeed);
}

QString AppController::formatBytes(qint64 bytes) const {
    if (bytes < 0) return QStringLiteral("0 B");
    const double kb = 1024.0;
    const double mb = kb * 1024.0;
    const double gb = mb * 1024.0;
    const double tb = gb * 1024.0;
    if (bytes >= tb) return QString::number(bytes / tb, 'f', 2) + QStringLiteral(" TB");
    if (bytes >= gb) return QString::number(bytes / gb, 'f', 2) + QStringLiteral(" GB");
    if (bytes >= mb) return QString::number(bytes / mb, 'f', 1) + QStringLiteral(" MB");
    if (bytes >= kb) return QString::number(bytes / kb, 'f', 0) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

QString AppController::formatSpeed(qint64 bytesPerSec) const {
    return formatBytes(bytesPerSec) + QStringLiteral("/s");
}
