#include <QtTest/QtTest>

#include "SystemProxyHelper.h"
#include "Aria2EngineInstaller.h"
#include "BtTrackerManager.h"

class TestSystemProxy : public QObject {
    Q_OBJECT

private slots:
    void testNormalizeManualProxy();
    void testFromNetworkProxy();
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
}

void TestSystemProxy::testFromNetworkProxy() {
    const ProxyDetectionResult noProxy = SystemProxyHelper::fromNetworkProxy(QNetworkProxy(QNetworkProxy::NoProxy));
    QVERIFY(noProxy.proxyUrl.isEmpty());
    QVERIFY(!noProxy.isSocksOnly);

    QNetworkProxy httpProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 7890);
    const ProxyDetectionResult httpRes = SystemProxyHelper::fromNetworkProxy(httpProxy);
    QCOMPARE(httpRes.proxyUrl, QStringLiteral("http://127.0.0.1:7890"));
    QVERIFY(!httpRes.isSocksOnly);

    QNetworkProxy authHttpProxy(QNetworkProxy::HttpProxy, QStringLiteral("127.0.0.1"), 7890,
                                QStringLiteral("alice"), QStringLiteral("s3cr3t"));
    const ProxyDetectionResult authRes = SystemProxyHelper::fromNetworkProxy(authHttpProxy);
    QCOMPARE(authRes.proxyUrl, QStringLiteral("http://alice:s3cr3t@127.0.0.1:7890"));

    QNetworkProxy socksProxy(QNetworkProxy::Socks5Proxy, QStringLiteral("127.0.0.1"), 7891);
    const ProxyDetectionResult socksRes = SystemProxyHelper::fromNetworkProxy(socksProxy);
    QVERIFY(socksRes.proxyUrl.isEmpty());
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
        "udp://tracker.opentrackr.org:1337/announce\n"
        "invalid-line\n"
    );
    QCOMPARE(BtTrackerManager::parseTrackersText(raw),
             QStringLiteral("udp://tracker.opentrackr.org:1337/announce,https://tracker.gbitt.info:443/announce"));
}

QTEST_GUILESS_MAIN(TestSystemProxy)

#include "test_system_proxy.moc"
