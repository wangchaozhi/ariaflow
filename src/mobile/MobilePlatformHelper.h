#pragma once

#include <QString>

class MobilePlatformHelper {
public:
    static bool isMobilePlatform();
    static bool isAndroid();
    static bool isIos();
    static QString platformName();
    static QString defaultDownloadDirectory();

    static void requestNotificationPermissionIfNeeded();
    static void updateKeepAliveService(int activeTaskCount, const QString &speedText);
    static void stopKeepAliveService();
};
