#pragma once

#include <QNetworkProxy>
#include <QString>

struct ProxyDetectionResult {
    QString proxyUrl;       // HTTP/HTTPS proxy URL suitable for aria2 & libtorrent
    QString socks5ProxyUrl; // SOCKS5 proxy URL suitable for libtorrent
    QString noProxy;        // Comma-separated bypass hosts/CIDRs
    QString summary;        // Credential-redacted human-readable status
    bool isSocksOnly = false;
};

class SystemProxyHelper {
public:
    static ProxyDetectionResult detectSystemProxy();
    static ProxyDetectionResult fromNetworkProxy(const QNetworkProxy &proxy);
    static QString normalizeManualProxy(const QString &rawInput);
    static QString redactProxyUrl(const QString &rawUrl);
};
