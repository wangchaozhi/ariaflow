#include <QtTest/QtTest>

#include "Aria2EngineInstaller.h"
#include "BtTrackerManager.h"
#include "SystemProxyHelper.h"

class TestSystemProxy : public QObject {
    Q_OBJECT

private slots:
    void testNormalizeManualProxy();
    void testFromNetworkProxyAndRedaction();
    void testEngineCandidatePriority();
    void testBtTrackerParsing();
};

void TestSystemProxy::testNormalizeManualProxy() {
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QString()), QString());
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("   ")), QString());
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("127.0.0.1:7890")),
             QStringLiteral("http://127.0.0.1:7890"));
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("  http://127.0.0.1:7890  ")),
             QStringLiteral("http://127.0.0.1:7890"));
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("https://proxy.example.com:8443")),
             QStringLiteral("https://proxy.example.com:8443"));
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("socks5://127.0.0.1:7891")),
             QStringLiteral("socks5://127.0.0.1:7891"));

    // Invalid inputs must be rejected
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("ftp://127.0.0.1:21")), QString());
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("http://127.0.0.1")), QString());
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("http://127.0.0.1:99999")), QString());
    QCOMPARE(SystemProxyHelper::normalizeManualProxy(QStringLiteral("http://127.0.0.1:7890\r\nX")), QString());
}

void TestSystemProxy::testFromNetworkProxyAndRedaction() {
    const ProxyDetectionResult noProxy = SystemProxyHelper::fromNetworkProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    QVERIFY(noProxy.proxyUrl.isEmpty());
    QVERIFY(!noProxy.isSocksOnly);

    QNetworkProxy httpProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 7890);
    const ProxyDetectionResult httpRes = SystemProxyHelper::fromNetworkProxy(httpProxy);
    QCOMPARE(httpRes.proxyUrl, QStringLiteral("http://127.0.0.1:7890"));
    QVERIFY(!httpRes.isSocksOnly);

    // Credentials must be encoded in proxyUrl but NEVER leaked in summary or redactProxyUrl()
    QNetworkProxy authHttpProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 7890,
                                QStringLiteral("alice"), QStringLiteral("s3cr3t"));
    const ProxyDetectionResult authRes = SystemProxyHelper::fromNetworkProxy(authHttpProxy);
    QCOMPARE(authRes.proxyUrl, QStringLiteral("http://alice:s3cr3t@127.0.0.1:7890"));
    QVERIFY(!authRes.summary.contains(QStringLiteral("s3cr3t")));
    QCOMPARE(SystemProxyHelper::redactProxyUrl(authRes.proxyUrl), QStringLiteral("http://127.0.0.1:7890"));

    // Bracketed IPv6 host support
    QNetworkProxy ipv6Proxy(QNetworkProxy::HttpProxy, QStringLiteral("[::1]"), 7890);
    const ProxyDetectionResult ipv6Res = SystemProxyHelper::fromNetworkProxy(ipv6Proxy);
    QCOMPARE(ipv6Res.proxyUrl, QStringLiteral("http://[::1]:7890"));
    QVERIFY(ipv6Res.summary.contains(QStringLiteral("[::1]:7890")));

    // SOCKS5 detection captures socks5ProxyUrl for libtorrent
    QNetworkProxy socksProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), 7891);
    const ProxyDetectionResult socksRes = SystemProxyHelper::fromNetworkProxy(socksProxy);
    QVERIFY(socksRes.proxyUrl.isEmpty());
    QCOMPARE(socksRes.socks5ProxyUrl, QStringLiteral("socks5://127.0.0.1:7891"));
    QVERIFY(socksRes.isSocksOnly);
}

void TestSystemProxy::testEngineCandidatePriority() {
    const QStringList candidates = Aria2EngineInstaller::candidateBinaryPaths();
    QVERIFY(candidates.size() >= 2);
    QCOMPARE(candidates.at(0), Aria2EngineInstaller::bundledBinaryPath());
    QCOMPARE(candidates.at(1), Aria2EngineInstaller::managedBinaryPath());
}

void TestSystemProxy::testBtTrackerParsing() {
    QVERIFY(!BtTrackerManager::defaultTrackers().isEmpty());
    const QString raw = QStringLiteral(
        "# comment\n"
        "udp://tracker.opentrackr.org:1337/announce\n"
        "\n"
        "  https://tracker.gbitt.info:443/announce  \n"
        "wss://unsupported.example.com/announce\n"
        "http://bad,comma.example.com/announce\n"
        "udp://tracker.opentrackr.org:1337/announce\n"
        "invalid-line\n"
    );
    QCOMPARE(BtTrackerManager::parseTrackersText(raw),
             QStringLiteral("udp://tracker.opentrackr.org:1337/announce,https://tracker.gbitt.info:443/announce"));
}

QTEST_GUILESS_MAIN(TestSystemProxy)

#include "test_system_proxy.moc"
