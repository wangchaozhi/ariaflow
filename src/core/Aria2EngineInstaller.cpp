#include "Aria2EngineInstaller.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkReply>
#include <QNetworkRequest>
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
#include <QProcessEnvironment>
#endif
#include <QStandardPaths>
#include <QUrl>

namespace {
QString binaryFileName() {
#ifdef Q_OS_WIN
    return QStringLiteral("aria2c.exe");
#else
    return QStringLiteral("aria2c");
#endif
}

constexpr const char *kWinAria2Url =
    "https://github.com/aria2/aria2/releases/download/release-1.37.0/aria2-1.37.0-win-64bit-build1.zip";
constexpr const char *kWinAria2Sha256 =
    "67d015301eef0b612191212d564c5bb0a14b5b9c4796b76454276a4d28d9b288";
} // namespace

Aria2EngineInstaller::Aria2EngineInstaller(QObject *parent)
    : QObject(parent) {}

Aria2EngineInstaller::~Aria2EngineInstaller() {
#if !defined(Q_OS_ANDROID) && !defined(Q_OS_IOS)
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.terminate();
        if (!m_process.waitForFinished(1000)) {
            m_process.kill();
            m_process.waitForFinished(500);
        }
    }
#endif
}

void Aria2EngineInstaller::setNetworkProxy(const QNetworkProxy &proxy) {
    m_nam.setProxy(proxy);
}

QStringList Aria2EngineInstaller::bundledBinaryPaths() {
    const QString appDir = QCoreApplication::applicationDirPath();
    const QString exeName = binaryFileName();
    QStringList paths;
#ifdef Q_OS_MACOS
    paths.append(QDir::cleanPath(appDir + QStringLiteral("/../Resources/bin/") + exeName));
    paths.append(QDir::cleanPath(appDir + QLatin1Char('/') + exeName));
#elif defined(Q_OS_WIN)
    paths.append(QDir::cleanPath(appDir + QStringLiteral("/bin/") + exeName));
    paths.append(QDir::cleanPath(appDir + QLatin1Char('/') + exeName));
#else
    paths.append(QDir::cleanPath(appDir + QStringLiteral("/bin/") + exeName));
    paths.append(QDir::cleanPath(appDir + QLatin1Char('/') + exeName));
    const QString appImageDir = qEnvironmentVariable("APPDIR").trimmed();
    if (!appImageDir.isEmpty()) {
        paths.append(QDir::cleanPath(appImageDir + QStringLiteral("/usr/bin/") + exeName));
    }
#endif
    paths.removeDuplicates();
    return paths;
}

QString Aria2EngineInstaller::bundledBinaryPath() {
    const QStringList paths = bundledBinaryPaths();
    for (const QString &p : paths) {
        if (QFileInfo::exists(p)) {
            return p;
        }
    }
    return paths.isEmpty() ? QString() : paths.first();
}

QString Aria2EngineInstaller::managedBinaryPath() {
    QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (dataDir.isEmpty()) {
        dataDir = QDir::homePath() + QStringLiteral("/.ariaflow");
    }
    return QDir::cleanPath(dataDir + QStringLiteral("/bin/") + binaryFileName());
}

QStringList Aria2EngineInstaller::candidateBinaryPaths() {
    QStringList list;
    const QString primaryBundled = bundledBinaryPath();
    if (!primaryBundled.isEmpty()) {
        list.append(primaryBundled);
    }
    list.append(managedBinaryPath());
    for (const QString &p : bundledBinaryPaths()) {
        if (!list.contains(p)) {
            list.append(p);
        }
    }
    const QString inPath = QStandardPaths::findExecutable(QStringLiteral("aria2c"));
    if (!inPath.isEmpty()) {
        list.append(inPath);
    }
#ifdef Q_OS_MACOS
    list.append(QStringLiteral("/opt/homebrew/bin/aria2c"));
    list.append(QStringLiteral("/usr/local/bin/aria2c"));
#elif defined(Q_OS_LINUX)
    list.append(QStringLiteral("/usr/bin/aria2c"));
    list.append(QStringLiteral("/usr/local/bin/aria2c"));
#endif
    list.removeDuplicates();
    return list;
}

void Aria2EngineInstaller::install() {
    if (m_installing) {
        return;
    }

#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    finish(false, QStringLiteral("移动端请直接连接远程 NAS / 桌面 aria2 RPC 节点"));
    return;
#elif defined(Q_OS_MACOS)
    setInstalling(true);
    QString brewPath = QStandardPaths::findExecutable(QStringLiteral("brew"));
    if (brewPath.isEmpty() && QFileInfo::exists(QStringLiteral("/opt/homebrew/bin/brew"))) {
        brewPath = QStringLiteral("/opt/homebrew/bin/brew");
    } else if (brewPath.isEmpty() && QFileInfo::exists(QStringLiteral("/usr/local/bin/brew"))) {
        brewPath = QStringLiteral("/usr/local/bin/brew");
    }

    if (brewPath.isEmpty()) {
        finish(false, QStringLiteral("未检测到 Homebrew，建议使用官方完整安装包或手动安装 aria2c"));
        return;
    }

    emit progressMessage(QStringLiteral("正在通过 Homebrew 自动安装适配当前 Mac 的 aria2 引擎..."));
    m_process.disconnect(this);
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError) {
        if (m_installing) {
            finish(false, QStringLiteral("无法启动 Homebrew：%1").arg(m_process.errorString()));
        }
    });
    connect(&m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        if (!m_installing) {
            return;
        }
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            finish(true, QStringLiteral("aria2 引擎安装成功，正在启动本地服务..."));
        } else {
            const QString err = QString::fromUtf8(m_process.readAllStandardError()).trimmed();
            finish(false, QStringLiteral("aria2 安装失败：%1")
                              .arg(err.isEmpty() ? QStringLiteral("请检查网络或代理设置") : err.left(120)));
        }
    });
    m_process.start(brewPath, {QStringLiteral("install"), QStringLiteral("aria2")});
#elif defined(Q_OS_WIN)
    setInstalling(true);
    const QUrl url(QString::fromLatin1(kWinAria2Url));
    emit progressMessage(QStringLiteral("正在下载 aria2 1.37.0 (Windows x64)..."));

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(60000);
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (!m_installing) {
            return;
        }
        if (reply->error() != QNetworkReply::NoError) {
            finish(false, QStringLiteral("下载失败：%1").arg(reply->errorString()));
            return;
        }
        const QByteArray payload = reply->readAll();
        const QByteArray sha256 = QCryptographicHash::hash(payload, QCryptographicHash::Sha256).toHex().toLower();
        if (sha256 != QByteArray(kWinAria2Sha256)) {
            finish(false, QStringLiteral("aria2 安装包校验失败（SHA-256 不匹配），已中止安装"));
            return;
        }

        const QString targetBin = managedBinaryPath();
        const QString binDir = QFileInfo(targetBin).absolutePath();
        if (!QDir().mkpath(binDir)) {
            finish(false, QStringLiteral("无法创建本地引擎目录"));
            return;
        }
        const QString zipPath = binDir + QStringLiteral("/aria2.zip");
        const QString tmpDir = binDir + QStringLiteral("/tmp");
        QFile f(zipPath);
        if (!f.open(QIODevice::WriteOnly)) {
            finish(false, QStringLiteral("无法写入临时安装包"));
            return;
        }
        f.write(payload);
        f.close();

        emit progressMessage(QStringLiteral("正在解压 aria2c.exe..."));
        m_process.disconnect(this);
        connect(&m_process, &QProcess::errorOccurred, this, [this, zipPath](QProcess::ProcessError) {
            QFile::remove(zipPath);
            if (m_installing) {
                finish(false, QStringLiteral("无法启动 PowerShell 解压工具：%1").arg(m_process.errorString()));
            }
        });
        connect(&m_process, &QProcess::finished, this, [this, zipPath, targetBin](int code, QProcess::ExitStatus exitStatus) {
            QFile::remove(zipPath);
            if (!m_installing) {
                return;
            }
            if (exitStatus == QProcess::NormalExit && code == 0 && QFileInfo::exists(targetBin)) {
                finish(true, QStringLiteral("aria2c.exe 已安装就绪"));
            } else {
                finish(false, QStringLiteral("解压 aria2 安装包失败"));
            }
        });

        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        env.insert(QStringLiteral("ARIAFLOW_ZIP"), zipPath);
        env.insert(QStringLiteral("ARIAFLOW_TMP"), tmpDir);
        env.insert(QStringLiteral("ARIAFLOW_OUT"), targetBin);
        m_process.setProcessEnvironment(env);

        const QString psCmd = QStringLiteral(
            "$ErrorActionPreference = 'Stop'; "
            "Expand-Archive -Force -LiteralPath $env:ARIAFLOW_ZIP -DestinationPath $env:ARIAFLOW_TMP; "
            "$bin = Get-ChildItem -LiteralPath $env:ARIAFLOW_TMP -Filter 'aria2c.exe' -Recurse | Select-Object -First 1; "
            "if (-not $bin) { throw 'aria2c.exe not found' }; "
            "Copy-Item -LiteralPath $bin.FullName -Destination $env:ARIAFLOW_OUT -Force; "
            "Remove-Item -Recurse -Force -LiteralPath $env:ARIAFLOW_TMP"
        );
        m_process.start(QStringLiteral("powershell"), {QStringLiteral("-NoProfile"), QStringLiteral("-Command"), psCmd});
    });
#else
    setInstalling(true);
    finish(false, QStringLiteral("Linux 请使用官方 AppImage 安装包，或通过包管理器安装 aria2（如 sudo apt install aria2）"));
#endif
}

void Aria2EngineInstaller::setInstalling(bool installing) {
    if (m_installing == installing) {
        return;
    }
    m_installing = installing;
    emit installingChanged(m_installing);
}

void Aria2EngineInstaller::finish(bool success, const QString &message) {
    setInstalling(false);
    emit progressMessage(message);
    emit installFinished(success, message);
}
