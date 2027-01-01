#include "SystemProxyHelper.h"

#include <QNetworkProxyFactory>
#include <QNetworkProxyQuery>
#include <QUrl>

namespace {

QString stripBrackets(const QString &host) {
    QString h = host.trimmed();
    if (h.startsWith(QLatin1Char('[')) && h.endsWith(QLatin1Char(']')) && h.size() > 2) {
        return h.mid(1, h.size() - 2);
    }
    return h;
}

QString formatHostPort(const QString &host, int port) {
    const QString clean = stripBrackets(host);
    if (clean.contains(QLatin1Char(':'))) {
        return QStringLiteral("[%1]:%2").arg(clean).arg(port);
    }
    return QStringLiteral("%1:%2").arg(clean).arg(port);
}

QString readNoProxyEnv() {
    QString val = qEnvironmentVariable("no_proxy").trimmed();
    if (val.isEmpty()) {
        val = qEnvironmentVariable("NO_PROXY").trimmed();
    }
    return val;
}

} // namespace

QString SystemProxyHelper::redactProxyUrl(const QString &rawUrl) {
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return trimmed;
    }
    return url.toDisplayString(QUrl::RemoveUserInfo);
}

ProxyDetectionResult SystemProxyHelper::fromNetworkProxy(const QNetworkProxy &proxy) {
    ProxyDetectionResult res;
    const QString host = stripBrackets(proxy.hostName());
    if (proxy.type() == QNetworkProxy::NoProxy || host.isEmpty() || proxy.port() == 0) {
        res.summary = QStringLiteral("未检测到系统代理（直连）");
        return res;
    }

    if (proxy.type() == QNetworkProxy::HttpProxy || proxy.type() == QNetworkProxy::HttpCachingProxy) {
        QUrl url;
        url.setScheme(QStringLiteral("http"));
        url.setHost(host);
        url.setPort(proxy.port());
        if (!proxy.user().isEmpty()) {
            url.setUserName(proxy.user());
            url.setPassword(proxy.password());
        }
        if (!url.isValid() || url.host().isEmpty()) {
            res.summary = QStringLiteral("检测到无效的系统 HTTP 代理地址（已回退直连）");
            return res;
        }
        res.proxyUrl = url.toString(QUrl::FullyEncoded);
        res.summary = QStringLiteral("已检测到系统 HTTP 代理：%1").arg(formatHostPort(host, proxy.port()));
        return res;
    }

    if (proxy.type() == QNetworkProxy::Socks5Proxy) {
        QUrl url;
        url.setScheme(QStringLiteral("socks5"));
        url.setHost(host);
        url.setPort(proxy.port());
        if (!proxy.user().isEmpty()) {
            url.setUserName(proxy.user());
            url.setPassword(proxy.password());
        }
        if (url.isValid() && !url.host().isEmpty()) {
            res.socks5ProxyUrl = url.toString(QUrl::FullyEncoded);
        }
        res.isSocksOnly = true;
        res.summary = QStringLiteral("检测到系统 SOCKS5 代理 %1（libtorrent 可直接使用，aria2 需 HTTP/混合端口）")
                          .arg(formatHostPort(host, proxy.port()));
        return res;
    }

    res.summary = QStringLiteral("未检测到可用的系统 HTTP 代理（直连）");
    return res;
}

ProxyDetectionResult SystemProxyHelper::detectSystemProxy() {
    const QString noProxy = readNoProxyEnv();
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
                parsed.noProxy = noProxy;
                if (socksFallback.isSocksOnly && parsed.socks5ProxyUrl.isEmpty()) {
                    parsed.socks5ProxyUrl = socksFallback.socks5ProxyUrl;
                }
                return parsed;
            }
            if (parsed.isSocksOnly && !socksFallback.isSocksOnly) {
                socksFallback = parsed;
            }
        }
    }

    // Follow Unix convention: lowercase env vars take precedence over uppercase
    const QStringList envKeys = {
        QStringLiteral("https_proxy"),
        QStringLiteral("HTTPS_PROXY"),
        QStringLiteral("http_proxy"),
        QStringLiteral("HTTP_PROXY"),
        QStringLiteral("all_proxy"),
        QStringLiteral("ALL_PROXY")
    };
    for (const QString &key : envKeys) {
        const QString val = qEnvironmentVariable(key.toUtf8().constData()).trimmed();
        if (val.isEmpty()) {
            continue;
        }
        const QString normalized = normalizeManualProxy(val);
        if (normalized.isEmpty()) {
            continue;
        }
        if (normalized.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
            normalized.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
            ProxyDetectionResult envRes;
            envRes.proxyUrl = normalized;
            envRes.noProxy = noProxy;
            envRes.summary = QStringLiteral("从环境变量 %1 检测到代理：%2").arg(key, redactProxyUrl(normalized));
            return envRes;
        }
        if (normalized.startsWith(QStringLiteral("socks5://"), Qt::CaseInsensitive) ||
            normalized.startsWith(QStringLiteral("socks5h://"), Qt::CaseInsensitive)) {
            if (!socksFallback.isSocksOnly) {
                socksFallback.isSocksOnly = true;
                socksFallback.socks5ProxyUrl = normalized;
                socksFallback.noProxy = noProxy;
                socksFallback.summary = QStringLiteral("从环境变量 %1 检测到 SOCKS5 代理：%2（libtorrent 可用，aria2 需 HTTP 端口）")
                                            .arg(key, redactProxyUrl(normalized));
            }
        }
    }

    if (socksFallback.isSocksOnly) {
        socksFallback.noProxy = noProxy;
        return socksFallback;
    }

    ProxyDetectionResult empty;
    empty.noProxy = noProxy;
    empty.summary = QStringLiteral("未检测到系统代理（当前直连）");
    return empty;
}

QString SystemProxyHelper::normalizeManualProxy(const QString &rawInput) {
    const QString trimmed = rawInput.trimmed();
    if (trimmed.isEmpty()) {
        return {};
    }
    for (const QChar ch : trimmed) {
        if (ch.isSpace() || ch.unicode() < 0x20) {
            return {};
        }
    }

    const QString candidate = trimmed.contains(QStringLiteral("://"))
        ? trimmed
        : (QStringLiteral("http://") + trimmed);

    const QUrl url(candidate, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return {};
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") &&
        scheme != QStringLiteral("https") &&
        scheme != QStringLiteral("socks5") &&
        scheme != QStringLiteral("socks5h")) {
        return {};
    }
    const int port = url.port();
    if (port < 1 || port > 65535) {
        return {};
    }
    return url.toString(QUrl::FullyEncoded);
}
