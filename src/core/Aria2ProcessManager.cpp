#include "Aria2ProcessManager.h"
#include "Aria2EngineInstaller.h"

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
    const QStringList candidates = Aria2EngineInstaller::candidateBinaryPaths();
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p) && QFileInfo(p).isExecutable()) {
            return p;
        }
    }
    return {};
}

bool Aria2ProcessManager::startLocalDaemon(int rpcPort,
                                           const QString &secret,
                                           const QString &proxyUrl,
                                           const QString &btTrackers) {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    Q_UNUSED(rpcPort);
    Q_UNUSED(secret);
    Q_UNUSED(proxyUrl);
    Q_UNUSED(btTrackers);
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

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dataDir);
    const QString sessionPath = dataDir + QStringLiteral("/aria2.session");
    if (!QFileInfo::exists(sessionPath)) {
        QFile sessionFile(sessionPath);
        if (sessionFile.open(QIODevice::WriteOnly)) {
            sessionFile.close();
        }
    }

    QStringList args = {
        QStringLiteral("--enable-rpc=true"),
        QStringLiteral("--rpc-listen-all=false"),
        QStringLiteral("--rpc-allow-origin-all=true"),
        QStringLiteral("--rpc-listen-port=%1").arg(rpcPort),
        QStringLiteral("--dir=%1").arg(defaultDir),
        QStringLiteral("--input-file=%1").arg(sessionPath),
        QStringLiteral("--save-session=%1").arg(sessionPath),
        QStringLiteral("--save-session-interval=30"),
        QStringLiteral("--force-save=true"),
        QStringLiteral("--continue=true"),
        QStringLiteral("--max-concurrent-downloads=5"),
        QStringLiteral("--split=16"),
        QStringLiteral("--max-connection-per-server=16"),
        QStringLiteral("--enable-dht=true"),
        QStringLiteral("--enable-dht6=false"),
        QStringLiteral("--dht-listen-port=6881-6999"),
        QStringLiteral("--listen-port=6881-6999"),
        QStringLiteral("--dht-entry-point=dht.transmissionbt.com:6881"),
        QStringLiteral("--bt-enable-lpd=true"),
        QStringLiteral("--enable-peer-exchange=true"),
        QStringLiteral("--bt-max-peers=128"),
        QStringLiteral("--bt-request-peer-speed-limit=10M"),
        QStringLiteral("--bt-save-metadata=true"),
        QStringLiteral("--follow-torrent=true"),
        QStringLiteral("--seed-time=0")
    };
    if (!secret.isEmpty()) {
        args.append(QStringLiteral("--rpc-secret=%1").arg(secret));
    }
    if (!proxyUrl.trimmed().isEmpty()) {
        args.append(QStringLiteral("--http-proxy=%1").arg(proxyUrl.trimmed()));
        args.append(QStringLiteral("--https-proxy=%1").arg(proxyUrl.trimmed()));
    }
    if (!btTrackers.trimmed().isEmpty()) {
        args.append(QStringLiteral("--bt-tracker=%1").arg(btTrackers.trimmed()));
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

bool Aria2ProcessManager::hasLocalBinary() const {
    return !findAria2Binary().isEmpty();
}
