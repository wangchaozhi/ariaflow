#include "Aria2ProcessManager.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

Aria2ProcessManager::Aria2ProcessManager(QObject *parent)
    : QObject(parent) {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    connect(&m_process, &QProcess::started, this, [this]() {
        m_statusMessage = QStringLiteral("本机 aria2c 已启动");
        emit daemonStatusChanged(true, m_statusMessage);
    });
    connect(&m_process, &QProcess::finished, this, [this](int, QProcess::ExitStatus) {
        m_statusMessage = QStringLiteral("本机 aria2c 已停止");
        emit daemonStatusChanged(false, m_statusMessage);
    });
#endif
}

Aria2ProcessManager::~Aria2ProcessManager() {
    stopLocalDaemon();
}

QString Aria2ProcessManager::findAria2Binary() const {
    const QString fromPath = QStandardPaths::findExecutable(QStringLiteral("aria2c"));
    if (!fromPath.isEmpty()) {
        return fromPath;
    }
    const QStringList candidates = {
        QStringLiteral("/opt/homebrew/bin/aria2c"),
        QStringLiteral("/usr/local/bin/aria2c"),
        QStringLiteral("/usr/bin/aria2c")
    };
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p) && QFileInfo(p).isExecutable()) {
            return p;
        }
    }
    return {};
}

bool Aria2ProcessManager::startLocalDaemon(int rpcPort, const QString &secret, const QString &proxyUrl) {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    Q_UNUSED(rpcPort);
    Q_UNUSED(secret);
    Q_UNUSED(proxyUrl);
    m_statusMessage = QStringLiteral("移动端默认连接远程 RPC 节点");
    emit daemonStatusChanged(false, m_statusMessage);
    return false;
#else
    if (m_process.state() != QProcess::NotRunning) {
        return true;
    }
    m_binaryPath = findAria2Binary();
    if (m_binaryPath.isEmpty()) {
        m_statusMessage = QStringLiteral("未检测到 aria2c（可 brew install aria2 或切换至远程 NAS 节点）");
        emit daemonStatusChanged(false, m_statusMessage);
        return false;
    }

    const QString defaultDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) + QStringLiteral("/AriaFlow");
    QDir().mkpath(defaultDir);

    QStringList args = {
        QStringLiteral("--enable-rpc=true"),
        QStringLiteral("--rpc-listen-all=false"),
        QStringLiteral("--rpc-allow-origin-all=true"),
        QStringLiteral("--rpc-listen-port=%1").arg(rpcPort),
        QStringLiteral("--dir=%1").arg(defaultDir),
        QStringLiteral("--continue=true"),
        QStringLiteral("--max-concurrent-downloads=5"),
        QStringLiteral("--split=16"),
        QStringLiteral("--max-connection-per-server=16")
    };
    if (!secret.isEmpty()) {
        args.append(QStringLiteral("--rpc-secret=%1").arg(secret));
    }
    if (!proxyUrl.trimmed().isEmpty()) {
        args.append(QStringLiteral("--all-proxy=%1").arg(proxyUrl.trimmed()));
    }

    m_process.start(m_binaryPath, args);
    return m_process.waitForStarted(2000);
#endif
}

void Aria2ProcessManager::stopLocalDaemon() {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(1500)) {
            m_process.kill();
        }
    }
#endif
}

bool Aria2ProcessManager::isRunning() const {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    return false;
#else
    return m_process.state() == QProcess::Running;
#endif
}
