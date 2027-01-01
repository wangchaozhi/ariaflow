#include "AppController.h"

#include <QStandardPaths>
#include <QUrl>

AppController::AppController(QObject *parent)
    : QObject(parent) {
    m_defaultDownloadDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/AriaFlow");

    connect(&m_rpc, &Aria2RpcClient::connectionStateChanged, this, [this](bool connected, const QString &msg) {
        m_rpcConnected = connected;
        if (connected) {
            m_statusBanner = QStringLiteral("已连接 · ") + m_activeNodeLabel;
        } else if (m_activeNodeId == QStringLiteral("local") && !m_processManager.isRunning() && !m_processManager.statusMessage().isEmpty()) {
            m_statusBanner = m_processManager.statusMessage();
        } else {
            m_statusBanner = QStringLiteral("未连接 RPC：") + msg;
        }
        emit stateChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::globalStatUpdated, this, [this](qint64 down, qint64 up, int, int, int) {
        m_globalDownSpeed = down;
        m_globalUpSpeed = up;
        emit speedChanged();
    });

    connect(&m_rpc, &Aria2RpcClient::tasksUpdated, this, [this](const QList<DownloadTask> &tasks) {
        m_taskModel.setAllTasks(tasks);
    });

    connect(&m_rpc, &Aria2RpcClient::rpcError, this, [this](const QString &msg) {
        emit toastMessage(QStringLiteral("RPC 错误：") + msg);
    });

    connect(&m_rpc, &Aria2RpcClient::actionSucceeded, this, [this](const QString &tag) {
        if (tag == QStringLiteral("addUri")) {
            emit toastMessage(QStringLiteral("已提交下载任务到 aria2"));
        }
    });

    m_pollTimer.setInterval(1200);
    connect(&m_pollTimer, &QTimer::timeout, &m_rpc, &Aria2RpcClient::refreshAll);
}

void AppController::initialize() {
    m_processManager.startLocalDaemon(6800);
    switchToLocalNode();
    m_pollTimer.start();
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
    if (!m_rpcConnected) {
        emit toastMessage(QStringLiteral("当前未连接到 aria2 RPC，请先安装本机 aria2 或配置远程节点"));
        return;
    }
    m_rpc.addUri(uri, dir, split);
}

void AppController::toggleTask(const QString &gid, const QString &status) {
    if (status == QStringLiteral("active") || status == QStringLiteral("waiting")) {
        m_rpc.pause(gid);
    } else if (status == QStringLiteral("paused")) {
        m_rpc.unpause(gid);
    }
}

void AppController::removeTask(const QString &gid, const QString &status) {
    const bool stopped = (status == QStringLiteral("complete") || status == QStringLiteral("error") || status == QStringLiteral("removed"));
    m_rpc.remove(gid, stopped);
}

void AppController::pauseAll() {
    m_rpc.pauseAll();
}

void AppController::unpauseAll() {
    m_rpc.unpauseAll();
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
