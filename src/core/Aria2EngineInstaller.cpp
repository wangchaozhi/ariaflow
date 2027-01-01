#include "Aria2EngineInstaller.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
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
} // namespace

Aria2EngineInstaller::Aria2EngineInstaller(QObject *parent)
    : QObject(parent) {
    QNetworkProxyFactory::setUseSystemConfiguration(true);
}

QString Aria2EngineInstaller::bundledBinaryPath() {
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_MACOS
    return QDir::cleanPath(appDir + QStringLiteral("/../Resources/bin/") + binaryFileName());
#else
    return QDir::cleanPath(appDir + QStringLiteral("/bin/") + binaryFileName());
#endif
}

QString Aria2EngineInstaller::managedBinaryPath() {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    return QDir::cleanPath(dataDir + QStringLiteral("/bin/") + binaryFileName());
}

QStringList Aria2EngineInstaller::candidateBinaryPaths() {
    QStringList list;
    list.append(bundledBinaryPath());
    list.append(managedBinaryPath());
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
        finish(false, QStringLiteral("未检测到 Homebrew，请先安装 Homebrew 或手动将 aria2c 放入应用数据目录"));
        return;
    }

    emit progressMessage(QStringLiteral("正在通过 Homebrew 自动安装适配当前 Mac 的 aria2 引擎..."));
    m_process.disconnect(this);
    connect(&m_process, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus exitStatus) {
        if (exitStatus == QProcess::NormalExit && exitCode == 0) {
            finish(true, QStringLiteral("aria2 引擎安装成功，正在启动本地服务..."));
        } else {
            const QString err = QString::fromUtf8(m_process.readAllStandardError()).trimmed();
            finish(false, QStringLiteral("aria2 安装失败：%1").arg(err.isEmpty() ? QStringLiteral("请检查网络或代理设置") : err.left(120)));
        }
    });
    m_process.start(brewPath, {QStringLiteral("install"), QStringLiteral("aria2")});
#elif defined(Q_OS_WIN)
    setInstalling(true);
    const QUrl url(QStringLiteral("https://github.com/aria2/aria2/releases/download/release-1.37.0/aria2-1.37.0-win-64bit-build1.zip"));
    emit progressMessage(QStringLiteral("正在下载 aria2 1.37.0 (Windows x64)..."));

    QNetworkRequest req(url);
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            finish(false, QStringLiteral("下载失败：%1").arg(reply->errorString()));
            return;
        }
        const QString targetBin = managedBinaryPath();
        const QString binDir = QFileInfo(targetBin).absolutePath();
        QDir().mkpath(binDir);
        const QString zipPath = binDir + QStringLiteral("/aria2.zip");
        QFile f(zipPath);
        if (!f.open(QIODevice::WriteOnly)) {
            finish(false, QStringLiteral("无法写入临时安装包"));
            return;
        }
        f.write(reply->readAll());
        f.close();

        emit progressMessage(QStringLiteral("正在解压 aria2c.exe..."));
        m_process.disconnect(this);
        connect(&m_process, &QProcess::finished, this, [this, binDir, zipPath, targetBin](int code, QProcess::ExitStatus) {
            QFile::remove(zipPath);
            if (code == 0 && QFileInfo::exists(targetBin)) {
                finish(true, QStringLiteral("aria2c.exe 已安装就绪"));
            } else {
                finish(false, QStringLiteral("解压 aria2 安装包失败"));
            }
        });
        const QString psCmd = QStringLiteral(
            "Expand-Archive -Force '%1' '%2/tmp'; "
            "Get-ChildItem -Path '%2/tmp' -Filter aria2c.exe -Recurse | Select-Object -First 1 | Copy-Item -Destination '%3' -Force; "
            "Remove-Item -Recurse -Force '%2/tmp'"
        ).arg(zipPath, binDir, targetBin);
        m_process.start(QStringLiteral("powershell"), {QStringLiteral("-NoProfile"), QStringLiteral("-Command"), psCmd});
    });
#else
    setInstalling(true);
    finish(false, QStringLiteral("Linux 请通过系统包管理器安装 aria2（如 sudo apt install aria2）"));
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
