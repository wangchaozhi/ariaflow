#include "AppController.h"
#include "SystemProxyHelper.h"
#include "TorrentParser.h"

#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QProcess>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

AppController::AppController(QObject *parent)
    : QObject(parent) {
    m_defaultDownloadDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/AriaFlow");

    connect(&m_rpc, &Aria2RpcClient::connectionStateChanged, this, [this](bool connected, const QString &msg) {
        const bool newlyConnected = connected && !m_rpcConnected;
        m_rpcConnected = connected;
        if (connected) {
            m_statusBanner = QStringLiteral("已连接 · ") + m_activeNodeLabel;
            if (newlyConnected) {
                m_rpc.setGlobalProxy(m_effectiveProxyUrl);
                m_rpc.setBtTrackers(m_trackerManager.cachedOrDefaultTrackers());
            }
        } else if (m_activeNodeId == QStringLiteral("local") && !m_processManager.isRunning() && !m_processManager.statusMessage().isEmpty()) {
            m_statusBanner = m_processManager.statusMessage();
        } else {
            m_statusBanner = QStringLiteral("未连接 RPC：") + msg;
        }
        emit stateChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::globalStatUpdated, this, [this](qint64 down, qint64 up, int, int, int) {
        m_aria2DownSpeed = down;
        m_aria2UpSpeed = up;
        m_globalDownSpeed = m_aria2DownSpeed + (useLocalLibtorrent() ? m_ltDownSpeed : 0);
        m_globalUpSpeed = m_aria2UpSpeed + (useLocalLibtorrent() ? m_ltUpSpeed : 0);
        emit speedChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::tasksUpdated, this, [this](const QList<DownloadTask> &tasks) {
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
    });

    connect(&m_rpc, &Aria2RpcClient::rpcError, this, [this](const QString &msg) {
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

    connect(&m_installer, &Aria2EngineInstaller::installingChanged, this, &AppController::engineInstallChanged);
    connect(&m_installer, &Aria2EngineInstaller::progressMessage, this, [this](const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
    });
    connect(&m_installer, &Aria2EngineInstaller::installFinished, this, [this](bool success, const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
        emit toastMessage(msg);
        if (success) {
            m_processManager.startLocalDaemon(6800, QString(), m_effectiveProxyUrl, m_trackerManager.cachedOrDefaultTrackers());
            m_rpc.refreshAll();
        }
        emit stateChanged();
    });

    connect(&m_trackerManager, &BtTrackerManager::trackersUpdated, this, [this](const QString &trackers, int count) {
        if (m_rpcConnected) {
            m_rpc.setBtTrackers(trackers);
        }
        emit toastMessage(QStringLiteral("已自动更新 %1 个 BT Tracker 节点").arg(count));
    });

    QSettings settings;
    m_proxyMode = settings.value(QStringLiteral("network/proxyMode"), QStringLiteral("system")).toString();
    m_manualProxyUrl = settings.value(QStringLiteral("network/manualProxyUrl")).toString();
    const QString savedBtEngine = settings.value(QStringLiteral("bt/engine"), QStringLiteral("libtorrent")).toString();
    if (savedBtEngine == QStringLiteral("aria2") || !LibtorrentEngine::isAvailable()) {
        m_btEngine = QStringLiteral("aria2");
    } else {
        m_btEngine = QStringLiteral("libtorrent");
    }

    m_pollTimer.setInterval(1200);
    connect(&m_pollTimer, &QTimer::timeout, this, [this]() {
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
    bool changed = false;
    for (const DownloadTask &t : tasks) {
        if (t.status == QStringLiteral("complete") && !t.gid.isEmpty() && !m_recordedCompletedGids.contains(t.gid)) {
            if (m_historyDb.upsertCompletedTask(t, engine)) {
                m_recordedCompletedGids.insert(t.gid);
                changed = true;
            }
        }
    }
    if (changed) {
        m_historyTasks = m_historyDb.loadAllCompleted();
    }
}

void AppController::syncMergedTasks() {
    QList<DownloadTask> combined;
    QSet<QString> seenGids;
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

void AppController::initialize() {
    resolveAndApplyProxy(false);
    if (m_historyDb.open()) {
        m_historyTasks = m_historyDb.loadAllCompleted();
        for (const DownloadTask &h : m_historyTasks) {
            m_recordedCompletedGids.insert(h.gid);
        }
    }
    if (LibtorrentEngine::isAvailable()) {
        m_libtorrent.restoreSavedTasks();
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
    }
    m_processManager.startLocalDaemon(6800, QString(), m_effectiveProxyUrl, m_trackerManager.cachedOrDefaultTrackers());
    switchToLocalNode();
    syncMergedTasks();
    m_trackerManager.fetchLatestTrackers();
    m_pollTimer.start();
}

bool AppController::engineMissing() const {
    return m_activeNodeId == QStringLiteral("local") && !m_rpcConnected && !m_processManager.hasLocalBinary();
}

bool AppController::engineStopped() const {
    return m_activeNodeId == QStringLiteral("local") && !m_rpcConnected && m_processManager.hasLocalBinary() && !m_processManager.isRunning();
}

void AppController::installLocalEngine() {
    m_installer.install();
}

void AppController::startLocalEngine() {
    m_processManager.startLocalDaemon(6800, QString(), m_effectiveProxyUrl, m_trackerManager.cachedOrDefaultTrackers());
    m_rpc.refreshAll();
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
    const QString localPath = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    QFile f(localPath);
    if (!f.open(QIODevice::ReadOnly)) {
        m_previewError = QStringLiteral("无法打开种子文件");
        emit previewChanged();
        return;
    }
    loadPreviewFromBytes(f.readAll());
}

void AppController::startMagnetPreview(const QString &magnetUri) {
    if (!m_rpcConnected) {
        m_previewError = QStringLiteral("当前未连接到 aria2 RPC，请先启动本机引擎");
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
    m_rpc.resolveMagnetMetadata(magnetUri, metaDir);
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

void AppController::submitPreviewDownload(const QString &dir, const QVariantList &selectedIndices) {
    if (m_previewTorrentBytes.isEmpty()) {
        emit toastMessage(QStringLiteral("请先解析种子或磁力链接"));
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

    if (useLocalLibtorrent()) {
        const QStringList trackers = m_trackerManager.cachedOrDefaultTrackers().split(QLatin1Char(','), Qt::SkipEmptyParts);
        QString err;
        if (m_libtorrent.addTorrentBytes(m_previewTorrentBytes, dir, indices, trackers, err)) {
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
    m_rpc.addTorrent(m_previewTorrentBytes, dir, indices);
    clearPreview();
}

QString AppController::proxyBadgeLabel() const {
    if (m_proxyMode == QStringLiteral("none")) {
        return QStringLiteral("直连");
    }
    if (m_proxyMode == QStringLiteral("manual")) {
        return m_effectiveProxyUrl.isEmpty() ? QStringLiteral("手动代理") : QStringLiteral("手动代理");
    }
    return m_effectiveProxyUrl.isEmpty() ? QStringLiteral("系统代理(直连)") : QStringLiteral("系统代理");
}

void AppController::setProxyConfig(const QString &mode, const QString &manualUrl) {
    if (mode == QStringLiteral("system") || mode == QStringLiteral("manual") || mode == QStringLiteral("none")) {
        m_proxyMode = mode;
    } else {
        m_proxyMode = QStringLiteral("system");
    }
    m_manualProxyUrl = manualUrl.trimmed();

    connect(&m_installer, &Aria2EngineInstaller::installingChanged, this, &AppController::engineInstallChanged);
    connect(&m_installer, &Aria2EngineInstaller::progressMessage, this, [this](const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
    });
    connect(&m_installer, &Aria2EngineInstaller::installFinished, this, [this](bool success, const QString &msg) {
        m_engineInstallStatus = msg;
        emit engineInstallChanged();
        emit toastMessage(msg);
        if (success) {
            m_processManager.startLocalDaemon(6800, QString(), m_effectiveProxyUrl, m_trackerManager.cachedOrDefaultTrackers());
            m_rpc.refreshAll();
        }
        emit stateChanged();
    });

    connect(&m_trackerManager, &BtTrackerManager::trackersUpdated, this, [this](const QString &trackers, int count) {
        if (m_rpcConnected) {
            m_rpc.setBtTrackers(trackers);
        }
        emit toastMessage(QStringLiteral("已自动更新 %1 个 BT Tracker 节点").arg(count));
    });

    QSettings settings;
    settings.setValue(QStringLiteral("network/proxyMode"), m_proxyMode);
    settings.setValue(QStringLiteral("network/manualProxyUrl"), m_manualProxyUrl);

    resolveAndApplyProxy(true);
}

void AppController::refreshSystemProxy() {
    resolveAndApplyProxy(true);
}

void AppController::resolveAndApplyProxy(bool notifyUser) {
    if (m_proxyMode == QStringLiteral("none")) {
        m_effectiveProxyUrl.clear();
        m_proxyStatusSummary = QStringLiteral("已关闭代理（直连下载）");
    } else if (m_proxyMode == QStringLiteral("manual")) {
        m_effectiveProxyUrl = SystemProxyHelper::normalizeManualProxy(m_manualProxyUrl);
        if (m_effectiveProxyUrl.isEmpty()) {
            m_proxyStatusSummary = QStringLiteral("未填写手动代理地址（当前直连）");
        } else if (m_effectiveProxyUrl.startsWith(QStringLiteral("socks"), Qt::CaseInsensitive)) {
            m_proxyStatusSummary = QStringLiteral("aria2 原生仅支持 HTTP/HTTPS 代理，建议改填 HTTP/混合端口");
            m_effectiveProxyUrl.clear();
        } else {
            m_proxyStatusSummary = QStringLiteral("手动代理：%1").arg(m_effectiveProxyUrl);
        }
    } else {
        const ProxyDetectionResult detected = SystemProxyHelper::detectSystemProxy();
        m_effectiveProxyUrl = detected.proxyUrl;
        m_proxyStatusSummary = detected.summary;
    }

    if (m_rpcConnected) {
        m_rpc.setGlobalProxy(m_effectiveProxyUrl);
        if (notifyUser) {
            m_rpc.applyProxyToRunningTasks(m_effectiveProxyUrl);
        }
    }

    emit proxyChanged();
    if (notifyUser) {
        emit toastMessage(m_proxyStatusSummary);
    }
}

void AppController::switchToLocalNode() {
    m_activeNodeId = QStringLiteral("local");
    m_activeNodeLabel = QStringLiteral("本机 · 127.0.0.1:6800");
    m_rpc.setEndpoint(QUrl(QStringLiteral("http://127.0.0.1:6800/jsonrpc")));
    m_rpc.refreshAll();
    emit stateChanged();
}

void AppController::switchToRemoteNode(const QString &url, const QString &secret) {
    const QString cleanUrl = url.trimmed().isEmpty() ? QStringLiteral("http://192.168.1.10:6800/jsonrpc") : url.trimmed();
    m_activeNodeId = QStringLiteral("nas");
    m_activeNodeLabel = QStringLiteral("远程 · ") + QUrl(cleanUrl).host();
    m_rpc.setEndpoint(QUrl(cleanUrl), secret.trimmed());
    m_rpc.refreshAll();
    emit stateChanged();
}

void AppController::setFilter(const QString &filter) {
    m_taskModel.setFilter(filter);
}

void AppController::setSearchQuery(const QString &query) {
    m_taskModel.setSearchQuery(query);
}

void AppController::addUri(const QString &uri, const QString &dir, int split) {
    if (useLocalLibtorrent() && uri.trimmed().startsWith(QStringLiteral("magnet:"), Qt::CaseInsensitive)) {
        const QStringList trackers = m_trackerManager.cachedOrDefaultTrackers().split(QLatin1Char(','), Qt::SkipEmptyParts);
        QString err;
        if (m_libtorrent.addMagnetUri(uri, dir, trackers, err)) {
            m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
            syncMergedTasks();
            emit toastMessage(QStringLiteral("已通过 libtorrent (uTP) 开始磁力下载"));
        } else {
            emit toastMessage(QStringLiteral("磁力添加失败：") + err);
        }
        return;
    }
    if (!m_rpcConnected) {
        emit toastMessage(QStringLiteral("当前未连接到 aria2 RPC，请先安装本机 aria2 或配置远程节点"));
        return;
    }
    m_rpc.addUri(uri, dir, split);
}

void AppController::toggleTask(const QString &gid, const QString &status) {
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

void AppController::removeTask(const QString &gid, const QString &status) {
    m_removedGids.insert(gid);
    if (m_historyDb.isOpen()) {
        m_historyDb.removeByGid(gid);
        m_recordedCompletedGids.remove(gid);
        m_historyTasks = m_historyDb.loadAllCompleted();
    }
    if (LibtorrentEngine::isLibtorrentGid(gid)) {
        m_libtorrent.removeTask(gid);
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
        emit toastMessage(QStringLiteral("已移除 BT 任务"));
        return;
    }
    m_aria2Tasks.erase(std::remove_if(m_aria2Tasks.begin(), m_aria2Tasks.end(),
                                      [&gid](const DownloadTask &t) { return t.gid == gid; }),
                       m_aria2Tasks.end());
    const bool stopped = (status == QStringLiteral("complete") || status == QStringLiteral("error") || status == QStringLiteral("removed"));
    m_rpc.remove(gid, stopped);
    syncMergedTasks();
    emit toastMessage(QStringLiteral("已移除任务"));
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
    if (useLocalLibtorrent()) {
        m_libtorrent.pauseAll();
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
    }
    m_rpc.pauseAll();
}

void AppController::unpauseAll() {
    if (useLocalLibtorrent()) {
        m_libtorrent.resumeAll();
        m_libtorrentTasks = m_libtorrent.pollTasks(m_ltDownSpeed, m_ltUpSpeed);
        syncMergedTasks();
    }
    m_rpc.unpauseAll();
}

void AppController::openTaskLocation(const QString &dir, const QString &filePath) {
    QString resolvedFile = filePath.trimmed();
    if (!resolvedFile.isEmpty() && !QFileInfo(resolvedFile).isAbsolute() && !dir.trimmed().isEmpty()) {
        resolvedFile = QDir(dir.trimmed()).filePath(resolvedFile);
    }

    if (!resolvedFile.isEmpty() && QFileInfo::exists(resolvedFile)) {
#ifdef Q_OS_MACOS
        if (QProcess::startDetached(QStringLiteral("open"), {QStringLiteral("-R"), resolvedFile})) {
            return;
        }
#elif defined(Q_OS_WIN)
        if (QProcess::startDetached(QStringLiteral("explorer.exe"),
                                    {QStringLiteral("/select,") + QDir::toNativeSeparators(resolvedFile)})) {
            return;
        }
#endif
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(resolvedFile).absolutePath()));
        return;
    }

    const QString targetDir = dir.trimmed().isEmpty() ? m_defaultDownloadDir : dir.trimmed();
    if (QFileInfo::exists(targetDir)) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(targetDir));
    } else {
        emit toastMessage(QStringLiteral("目录不存在：") + targetDir);
    }
}

void AppController::copyToClipboard(const QString &text, const QString &label) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(trimmed);
        emit toastMessage(QStringLiteral("已复制%1到剪贴板").arg(label));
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
    if (bytes >= gb) return QString::number(bytes / gb, 'f', 2) + QStringLiteral(" GB");
    if (bytes >= mb) return QString::number(bytes / mb, 'f', 1) + QStringLiteral(" MB");
    if (bytes >= kb) return QString::number(bytes / kb, 'f', 0) + QStringLiteral(" KB");
    return QString::number(bytes) + QStringLiteral(" B");
}

QString AppController::formatSpeed(qint64 bytesPerSec) const {
    return formatBytes(bytesPerSec) + QStringLiteral("/s");
}
