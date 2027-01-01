#pragma once

#include <QNetworkProxy>
#include <QString>

struct ProxyDetectionResult {
    QString proxyUrl;
    QString summary;
    bool isSocksOnly = false;
};

class SystemProxyHelper {
public:
    static ProxyDetectionResult detectSystemProxy();
    static ProxyDetectionResult fromNetworkProxy(const QNetworkProxy &proxy);
    static QString normalizeManualProxy(const QString &rawInput);
};
