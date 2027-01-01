#include "SystemProxyHelper.h"

#include <QNetworkProxyFactory>
#include <QNetworkProxyQuery>
#include <QUrl>

ProxyDetectionResult SystemProxyHelper::fromNetworkProxy(const QNetworkProxy &proxy) {
    ProxyDetectionResult res;
    if (proxy.type() == QNetworkProxy::NoProxy || proxy.hostName().trimmed().isEmpty() || proxy.port() == 0) {
        res.summary = QStringLiteral("未检测到系统代理（直连）");
        return res;
    }

    if (proxy.type() == QNetworkProxy::HttpProxy || proxy.type() == QNetworkProxy::HttpCachingProxy) {
        QUrl url;
        url.setScheme(QStringLiteral("http"));
        url.setHost(proxy.hostName().trimmed());
        url.setPort(proxy.port());
        if (!proxy.user().isEmpty()) {
            url.setUserName(proxy.user());
            url.setPassword(proxy.password());
        }
        res.proxyUrl = url.toString(QUrl::FullyEncoded);
        res.summary = QStringLiteral("已检测到系统 HTTP 代理：%1:%2").arg(proxy.hostName().trimmed()).arg(proxy.port());
        return res;
    }

    if (proxy.type() == QNetworkProxy::Socks5Proxy) {
        res.isSocksOnly = true;
        res.summary = QStringLiteral("检测到系统 SOCKS5 代理 %1:%2（aria2 原生仅支持 HTTP 代理，请使用 HTTP/混合端口）")
                          .arg(proxy.hostName().trimmed())
                          .arg(proxy.port());
        return res;
    }

    res.summary = QStringLiteral("未检测到可用的系统 HTTP 代理（直连）");
    return res;
}

ProxyDetectionResult SystemProxyHelper::detectSystemProxy() {
    const QList<QUrl> probeUrls = {
        QUrl(QStringLiteral("https://www.google.com")),
        QUrl(QStringLiteral("http://example.com"))
    };

    ProxyDetectionResult socksFallback;
    for (const QUrl &probeUrl : probeUrls) {
        const QList<QNetworkProxy> proxies = QNetworkProxyFactory::systemProxyForQuery(QNetworkProxyQuery(probeUrl));
        for (const QNetworkProxy &proxy : proxies) {
            ProxyDetectionResult parsed = fromNetworkProxy(proxy);
            if (!parsed.proxyUrl.isEmpty()) {
                return parsed;
            }
            if (parsed.isSocksOnly && !socksFallback.isSocksOnly) {
                socksFallback = parsed;
            }
        }
    }

    const QStringList envKeys = {
        QStringLiteral("HTTPS_PROXY"),
        QStringLiteral("https_proxy"),
        QStringLiteral("HTTP_PROXY"),
        QStringLiteral("http_proxy"),
        QStringLiteral("ALL_PROXY"),
        QStringLiteral("all_proxy")
    };
    for (const QString &key : envKeys) {
        const QString val = qEnvironmentVariable(key.toUtf8().constData()).trimmed();
        if (!val.isEmpty()) {
            const QString normalized = normalizeManualProxy(val);
            if (normalized.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
                normalized.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
                ProxyDetectionResult envRes;
                envRes.proxyUrl = normalized;
                envRes.summary = QStringLiteral("从环境变量 %1 检测到代理：%2").arg(key, normalized);
                return envRes;
            }
        }
    }

    if (socksFallback.isSocksOnly) {
        return socksFallback;
    }

    ProxyDetectionResult empty;
    empty.summary = QStringLiteral("未检测到系统代理（当前直连）");
    return empty;
}

QString SystemProxyHelper::normalizeManualProxy(const QString &rawInput) {
    const QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    if (trimmed.contains(QStringLiteral("://"))) {
        return trimmed;
    }
    return QStringLiteral("http://") + trimmed;
}
