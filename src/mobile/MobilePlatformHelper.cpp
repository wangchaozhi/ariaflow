#include "MobilePlatformHelper.h"

#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#ifdef Q_OS_ANDROID
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#endif

bool MobilePlatformHelper::isMobilePlatform() {
#if defined(Q_OS_ANDROID) || defined(Q_OS_IOS)
    return true;
#else
    return false;
#endif
}

bool MobilePlatformHelper::isAndroid() {
#ifdef Q_OS_ANDROID
    return true;
#else
    return false;
#endif
}

bool MobilePlatformHelper::isIos() {
#ifdef Q_OS_IOS
    return true;
#else
    return false;
#endif
}

QString MobilePlatformHelper::platformName() {
#ifdef Q_OS_ANDROID
    return QStringLiteral("android");
#elif defined(Q_OS_IOS)
    return QStringLiteral("ios");
#elif defined(Q_OS_MACOS)
    return QStringLiteral("macos");
#elif defined(Q_OS_WIN)
    return QStringLiteral("windows");
#else
    return QStringLiteral("linux");
#endif
}

QString MobilePlatformHelper::defaultDownloadDirectory() {
#ifdef Q_OS_IOS
    // Documents/ is exposed directly in Apple's Files app when UIFileSharingEnabled=true
    QString base = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (base.isEmpty()) {
        base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    }
    const QString target = QDir::cleanPath(base + QStringLiteral("/AriaFlow"));
    QDir().mkpath(target);
    return target;
#elif defined(Q_OS_ANDROID)
    QString dlRoot = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (!dlRoot.isEmpty()) {
        const QString target = QDir::cleanPath(dlRoot + QStringLiteral("/AriaFlow"));
        if (QDir().mkpath(target) && QFileInfo(target).isWritable()) {
            return target;
        }
    }
    QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (appData.isEmpty()) {
        appData = QDir::homePath();
    }
    const QString fallback = QDir::cleanPath(appData + QStringLiteral("/Downloads"));
    QDir().mkpath(fallback);
    return fallback;
#else
    QString dlRoot = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    if (dlRoot.isEmpty()) {
        dlRoot = QDir::homePath() + QStringLiteral("/Downloads");
    }
    return QDir::cleanPath(dlRoot + QStringLiteral("/AriaFlow"));
#endif
}

#ifdef Q_OS_ANDROID
namespace {
constexpr const char *kServiceClass = "io/github/wangchaozhi/ariaflow/AriaFlowForegroundService";
bool s_permissionRequested = false;
bool s_serviceRunning = false;
int s_lastActiveCount = -1;
QString s_lastSpeedText;
} // namespace
#endif

void MobilePlatformHelper::requestNotificationPermissionIfNeeded() {
#ifdef Q_OS_ANDROID
    if (s_permissionRequested) {
        return;
    }
    s_permissionRequested = true;
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        return;
    }
    QJniObject::callStaticMethod<void>(
        kServiceClass,
        "requestNotificationPermission",
        "(Landroid/content/Context;)V",
        context.object<jobject>());
    QJniEnvironment env;
    if (env.checkAndClearExceptions()) {
        // Ignore gracefully on restricted ROMs or headless test runs
    }
#endif
}

void MobilePlatformHelper::updateKeepAliveService(int activeTaskCount, const QString &speedText) {
#ifdef Q_OS_ANDROID
    const int count = qMax(0, activeTaskCount);
    if (count == 0) {
        if (s_serviceRunning) {
            stopKeepAliveService();
        }
        return;
    }

    if (s_serviceRunning && count == s_lastActiveCount && speedText == s_lastSpeedText) {
        return;
    }

    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        return;
    }
    QJniObject jSpeed = QJniObject::fromString(speedText);
    QJniObject::callStaticMethod<void>(
        kServiceClass,
        "startOrUpdate",
        "(Landroid/content/Context;ILjava/lang/String;)V",
        context.object<jobject>(),
        static_cast<jint>(count),
        jSpeed.object<jstring>());

    QJniEnvironment env;
    if (!env.checkAndClearExceptions()) {
        s_serviceRunning = true;
        s_lastActiveCount = count;
        s_lastSpeedText = speedText;
    }
#else
    Q_UNUSED(activeTaskCount);
    Q_UNUSED(speedText);
#endif
}

void MobilePlatformHelper::stopKeepAliveService() {
#ifdef Q_OS_ANDROID
    QJniObject context = QNativeInterface::QAndroidApplication::context();
    if (!context.isValid()) {
        s_serviceRunning = false;
        return;
    }
    QJniObject::callStaticMethod<void>(
        kServiceClass,
        "stop",
        "(Landroid/content/Context;)V",
        context.object<jobject>());
    QJniEnvironment env;
    env.checkAndClearExceptions();
    s_serviceRunning = false;
    s_lastActiveCount = 0;
    s_lastSpeedText.clear();
#endif
}
