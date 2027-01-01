#include "Aria2ProcessManager.h"
#include "Aria2EngineInstaller.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <QProcessEnvironment>
#endif
#include <QStandardPaths>

namespace {

QString missingEngineHint() {
#ifdef Q_OS_MACOS
    return QStringLiteral("未检测到 aria2c（可一键安装或切换至远程 NAS 节点）");
#elif defined(Q_OS_WIN)
    return QStringLiteral("未检测到 aria2c.exe（可一键自动下载或切换至远程 NAS 节点）");
#else
    return QStringLiteral("未检测到 aria2c（请使用完整 AppImage 或通过包管理器安装 aria2）");
#endif
}

} // namespace

Aria2ProcessManager::Aria2ProcessManager(QObject *parent)
    : QObject(parent) {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    m_process.setStandardOutputFile(QProcess::nullDevice());
    connect(&m_process, &QProcess::readyReadStandardError, this, [this]() {
        const QString chunk = QString::fromUtf8(m_process.readAllStandardError());
        if (!chunk.isEmpty()) {
            m_lastStderr.append(chunk);
            if (m_lastStderr.size() > 2048) {
                m_lastStderr = m_lastStderr.right(2048);
            }
        }
    });
    connect(&m_process, &QProcess::started, this, [this]() {
        m_statusMessage = QStringLiteral("本机 aria2c 已启动");
        emit daemonStatusChanged(true, m_statusMessage);
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart) {
            m_statusMessage = QStringLiteral("本机 aria2c 启动失败：%1").arg(m_process.errorString());
            emit daemonStatusChanged(false, m_statusMessage);
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        if (exitStatus != QProcess::NormalExit || exitCode != 0) {
            const QString errLine = m_lastStderr.trimmed().section(QLatin1Char('\n'), -1).trimmed();
            m_statusMessage = errLine.isEmpty()
                ? QStringLiteral("本机 aria2c 异常退出（代码 %1）").arg(exitCode)
                : QStringLiteral("本机 aria2c 退出：%1").arg(errLine.left(120));
        } else {
            m_statusMessage = QStringLiteral("本机 aria2c 已停止");
        }
        emit daemonStatusChanged(false, m_statusMessage);
    });
#endif
}

Aria2ProcessManager::~Aria2ProcessManager() {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    m_process.disconnect(this);
#endif
    stopLocalDaemon();
}

QString Aria2ProcessManager::systemCaBundlePath() {
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_MACOS
    const QStringList candidates = {
        QDir::cleanPath(appDir + QStringLiteral("/../Resources/cacert.pem")),
        QStringLiteral("/etc/ssl/cert.pem")
    };
    for (const QString &p : candidates) {
        if (QFileInfo::exists(p)) {
            return p;
        }
    }
#elif defined(Q_OS_LINUX)
    QStringList linuxCandidates = {
        QDir::cleanPath(appDir + QStringLiteral("/../share/ariaflow/cacert.pem")),
        QDir::cleanPath(appDir + QStringLiteral("/cacert.pem")),
        QStringLiteral("/etc/ssl/certs/ca-certificates.crt"),
        QStringLiteral("/etc/pki/tls/certs/ca-bundle.crt"),
        QStringLiteral("/etc/ssl/ca-bundle.pem"),
        QStringLiteral("/etc/ssl/cert.pem")
    };
    const QString appImageDir = qEnvironmentVariable("APPDIR").trimmed();
    if (!appImageDir.isEmpty()) {
        linuxCandidates.prepend(QDir::cleanPath(appImageDir + QStringLiteral("/usr/share/ariaflow/cacert.pem")));
    }
    for (const QString &p : linuxCandidates) {
        if (QFileInfo::exists(p)) {
            return p;
        }
    }
#else
    Q_UNUSED(appDir);
#endif
    return {};
}

QString Aria2ProcessManager::findAria2Binary() const {
    const QStringList candidates = Aria2EngineInstaller::candidateBinaryPaths();
    const QStringList bundled = Aria2EngineInstaller::bundledBinaryPaths();
    const QString managed = Aria2EngineInstaller::managedBinaryPath();

    for (const QString &p : candidates) {
        QFileInfo fi(p);
        if (!fi.exists() || !fi.isFile()) {
            continue;
        }
#ifndef Q_OS_WIN
        if (!fi.isExecutable() && (bundled.contains(p) || p == managed)) {
            QFile f(p);
            f.setPermissions(f.permissions() | QFileDevice::ExeOwner | QFileDevice::ExeGroup | QFileDevice::ExeOther);
            fi.refresh();
        }
#endif
        if (fi.isExecutable()) {
            return p;
        }
    }
    return {};
}

void Aria2ProcessManager::refreshBinaryCache() {
    m_binaryPath = findAria2Binary();
    m_cachedHasBinary = !m_binaryPath.isEmpty();
    m_binaryCacheValid = true;
}

bool Aria2ProcessManager::startLocalDaemon(int rpcPort,
                                           const QString &secret,
                                           const QString &btTrackers) {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    Q_UNUSED(rpcPort);
    Q_UNUSED(secret);
    Q_UNUSED(btTrackers);
    m_statusMessage = QStringLiteral("移动端默认连接远程 RPC 节点");
    emit daemonStatusChanged(false, m_statusMessage);
    return false;
#else
    if (m_process.state() != QProcess::NotRunning) {
        return true;
    }
    refreshBinaryCache();
    if (m_binaryPath.isEmpty()) {
        m_statusMessage = missingEngineHint();
        emit daemonStatusChanged(false, m_statusMessage);
        return false;
    }

    QString dlRoot = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dlRoot.isEmpty()) {
        dlRoot = QDir::homePath() + QStringLiteral("/Downloads");
    }
    const QString defaultDir = dlRoot + QStringLiteral("/AriaFlow");
    QDir().mkpath(defaultDir);

    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dataDir.isEmpty()) {
        dataDir = QDir::homePath() + QStringLiteral("/.ariaflow");
    }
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
        QStringLiteral("--rpc-listen-port=%1").arg(rpcPort),
        QStringLiteral("--dir=%1").arg(defaultDir),
        QStringLiteral("--input-file=%1").arg(sessionPath),
        QStringLiteral("--save-session=%1").arg(sessionPath),
        QStringLiteral("--save-session-interval=30"),
        QStringLiteral("--continue=true"),
        QStringLiteral("--max-concurrent-downloads=5"),
        QStringLiteral("--split=16"),
        QStringLiteral("--max-connection-per-server=16"),
        QStringLiteral("--summary-interval=0"),
        QStringLiteral("--console-log-level=warn"),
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
    const QString caBundle = systemCaBundlePath();
    if (!caBundle.isEmpty()) {
        args.append(QStringLiteral("--ca-certificate=%1").arg(caBundle));
    }
    if (!btTrackers.trimmed().isEmpty()) {
        args.append(QStringLiteral("--bt-tracker=%1").arg(btTrackers.trimmed()));
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    if (!caBundle.isEmpty() && env.value(QStringLiteral("SSL_CERT_FILE")).isEmpty()) {
        env.insert(QStringLiteral("SSL_CERT_FILE"), caBundle);
    }

    const QStringList bundled = Aria2EngineInstaller::bundledBinaryPaths();
    if (bundled.contains(m_binaryPath)) {
        const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_MACOS
        const QString fwDir = QDir::cleanPath(appDir + QStringLiteral("/../Frameworks"));
        if (QDir(fwDir).exists()) {
            const QString prev = env.value(QStringLiteral("DYLD_FALLBACK_LIBRARY_PATH"));
            env.insert(QStringLiteral("DYLD_FALLBACK_LIBRARY_PATH"),
                       prev.isEmpty() ? fwDir : (fwDir + QLatin1Char(':') + prev));
        }
#elif defined(Q_OS_LINUX)
        QStringList libDirs;
        const QString localLib = QDir::cleanPath(appDir + QStringLiteral("/lib"));
        if (QDir(localLib).exists()) {
            libDirs.append(localLib);
        }
        const QString siblingLib = QDir::cleanPath(appDir + QStringLiteral("/../lib"));
        if (QDir(siblingLib).exists()) {
            libDirs.append(siblingLib);
        }
        if (!libDirs.isEmpty()) {
            const QString prev = env.value(QStringLiteral("LD_LIBRARY_PATH"));
            const QString joined = libDirs.join(QLatin1Char(':'));
            env.insert(QStringLiteral("LD_LIBRARY_PATH"),
                       prev.isEmpty() ? joined : (joined + QLatin1Char(':') + prev));
        }
#endif
    }

    m_lastStderr.clear();
    m_statusMessage = QStringLiteral("正在启动本机 aria2c 引擎...");
    m_process.setProcessEnvironment(env);
    m_process.start(m_binaryPath, args);
    return m_process.waitForStarted(1500);
#endif
}

bool Aria2ProcessManager::waitForExit(int msecs) {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    Q_UNUSED(msecs);
    return true;
#else
    if (m_process.state() == QProcess::NotRunning) {
        return true;
    }
    return m_process.waitForFinished(msecs);
#endif
}

void Aria2ProcessManager::stopLocalDaemon() {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(1500)) {
            m_process.kill();
            m_process.waitForFinished(1000);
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
    if (!m_binaryCacheValid) {
        const_cast<Aria2ProcessManager *>(this)->refreshBinaryCache();
    }
    return m_cachedHasBinary;
}
