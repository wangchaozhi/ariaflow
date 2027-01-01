#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSignalSpy>
#include <QTcpSocket>
#include <QTest>
#include <QTime>

#ifdef ARIAFLOW_HAS_WEBSOCKETS
#include <QWebSocket>
#include <QWebSocketServer>
#endif

#include "Aria2RpcClient.h"
#include "BrowserBridgeServer.h"
#include "ClipboardMonitor.h"
#include "NodeProfileManager.h"
#include "SpeedLimitScheduler.h"

class RoadmapFeaturesTests : public QObject {
    Q_OBJECT
private slots:
    void testSpeedSchedulerDaytimeAndOvernightWindows() {
        // Daytime window: 09:00 -> 23:00
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(9 * 60, 9 * 60, 23 * 60));
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(14 * 60 + 30, 9 * 60, 23 * 60));
        QVERIFY(!SpeedLimitScheduler::isMinuteInWindow(23 * 60, 9 * 60, 23 * 60));
        QVERIFY(!SpeedLimitScheduler::isMinuteInWindow(8 * 60 + 59, 9 * 60, 23 * 60));

        // Overnight window: 23:00 -> 07:00
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(23 * 60 + 15, 23 * 60, 7 * 60));
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(0, 23 * 60, 7 * 60));
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(6 * 60 + 59, 23 * 60, 7 * 60));
        QVERIFY(!SpeedLimitScheduler::isMinuteInWindow(7 * 60, 23 * 60, 7 * 60));
        QVERIFY(!SpeedLimitScheduler::isMinuteInWindow(15 * 60, 23 * 60, 7 * 60));

        // Equal start/end means always active (24h)
        QVERIFY(SpeedLimitScheduler::isMinuteInWindow(12 * 60, 0, 0));

        QCOMPARE(SpeedLimitScheduler::formatMinutesHHMM(9 * 60 + 5), QStringLiteral("09:05"));
        QCOMPARE(SpeedLimitScheduler::parseHHMM(QStringLiteral("23:30"), 0), 23 * 60 + 30);
        QCOMPARE(SpeedLimitScheduler::parseHHMM(QStringLiteral("9：05"), 0), 9 * 60 + 5);
        QCOMPARE(SpeedLimitScheduler::parseHHMM(QStringLiteral("invalid"), 600), 600);
    }

    void testSpeedSchedulerEffectiveLimitsAndHistory() {
        SpeedLimitScheduler sched;
        sched.setGlobalLimitsKbps(5120, 1024);
        sched.setScheduleConfig(true, 9 * 60, 18 * 60, 1024, 256);

        const EffectiveSpeedLimits inside = sched.computeEffectiveLimits(QTime(12, 0));
        QVERIFY(inside.scheduleActive);
        QCOMPARE(inside.downloadBytesPerSec, 1024LL * 1024LL);
        QCOMPARE(inside.uploadBytesPerSec, 256LL * 1024LL);

        const EffectiveSpeedLimits outside = sched.computeEffectiveLimits(QTime(21, 0));
        QVERIFY(!outside.scheduleActive);
        QCOMPARE(outside.downloadBytesPerSec, 5120LL * 1024LL);
        QCOMPARE(outside.uploadBytesPerSec, 1024LL * 1024LL);

        sched.clearHistory();
        QCOMPARE(sched.downSpeedHistory().size(), SpeedLimitScheduler::kMaxHistoryPoints);
        QCOMPARE(sched.peakHistorySpeed(), 0LL);

        sched.recordSpeedSample(123456, 20000);
        sched.recordSpeedSample(999999, 50000);
        QCOMPARE(sched.downSpeedHistory().size(), SpeedLimitScheduler::kMaxHistoryPoints);
        QCOMPARE(sched.peakHistorySpeed(), 999999LL);
    }

    void testClipboardMonitorFiltering() {
        // Magnet links
        const QString mag = QStringLiteral("magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567&dn=Ubuntu");
        QCOMPARE(ClipboardMonitor::extractDownloadableUrl(mag), mag);

        // Downloadable HTTP/HTTPS files
        QCOMPARE(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("https://example.com/files/ubuntu-24.04.iso")),
                 QStringLiteral("https://example.com/files/ubuntu-24.04.iso"));
        QCOMPARE(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("https://github.com/user/repo/releases/download/v1.0/app-linux")),
                 QStringLiteral("https://github.com/user/repo/releases/download/v1.0/app-linux"));
        QCOMPARE(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("ftp://mirror.example.org/pub/file.bin")),
                 QStringLiteral("ftp://mirror.example.org/pub/file.bin"));

        // Plain web pages, prose, and invalid strings must be ignored
        QVERIFY(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("https://example.com/")).isEmpty());
        QVERIFY(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("https://news.ycombinator.com/item?id=12345")).isEmpty());
        QVERIFY(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("Check out https://example.com/a.zip")).isEmpty());
        QVERIFY(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("https://example.com/a.zip\nhttps://example.com/b.zip")).isEmpty());
        QVERIFY(ClipboardMonitor::extractDownloadableUrl(QStringLiteral("magnet:?xt=invalid")).isEmpty());
    }

    void testNodeProfileUrlNormalization() {
        QCOMPARE(NodeProfileManager::normalizeRpcUrl(QStringLiteral("192.168.1.50:6800")),
                 QStringLiteral("http://192.168.1.50:6800/jsonrpc"));
        QCOMPARE(NodeProfileManager::normalizeRpcUrl(QStringLiteral("https://nas.example.com:6800/jsonrpc")),
                 QStringLiteral("https://nas.example.com:6800/jsonrpc"));
        QVERIFY(NodeProfileManager::normalizeRpcUrl(QStringLiteral("ftp://192.168.1.50/jsonrpc")).isEmpty());
        QVERIFY(NodeProfileManager::normalizeRpcUrl(QStringLiteral("")).isEmpty());
    }

    void testRpcWebSocketHelpers() {
        QCOMPARE(Aria2RpcClient::deriveWebSocketUrl(QUrl(QStringLiteral("http://127.0.0.1:6800/jsonrpc"))),
                 QUrl(QStringLiteral("ws://127.0.0.1:6800/jsonrpc")));
        QCOMPARE(Aria2RpcClient::deriveWebSocketUrl(QUrl(QStringLiteral("https://nas.home:6800/jsonrpc"))),
                 QUrl(QStringLiteral("wss://nas.home:6800/jsonrpc")));
        QVERIFY(!Aria2RpcClient::deriveWebSocketUrl(QUrl(QStringLiteral("ftp://host/file"))).isValid());

        QJsonObject notif;
        notif.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
        notif.insert(QStringLiteral("method"), QStringLiteral("aria2.onDownloadComplete"));
        notif.insert(QStringLiteral("params"), QJsonArray{QJsonObject{{QStringLiteral("gid"), QStringLiteral("abcd1234")}}});

        QString gid;
        const QString ev = Aria2RpcClient::parseNotificationEvent(notif, gid);
        QCOMPARE(ev, QStringLiteral("aria2.onDownloadComplete"));
        QCOMPARE(gid, QStringLiteral("abcd1234"));

        // Non-notification response must return empty
        QJsonObject regularResp{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")}, {QStringLiteral("id"), QStringLiteral("1")}};
        QVERIFY(Aria2RpcClient::parseNotificationEvent(regularResp, gid).isEmpty());
    }

#ifdef ARIAFLOW_HAS_WEBSOCKETS
    void testRpcWebSocketLivePush() {
        QWebSocketServer server(QStringLiteral("MockAria2Ws"), QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        QWebSocket *serverSock = nullptr;
        connect(&server, &QWebSocketServer::newConnection, this, [&]() {
            serverSock = server.nextPendingConnection();
        });

        Aria2RpcClient client;
        QSignalSpy wsSpy(&client, &Aria2RpcClient::webSocketStateChanged);
        QSignalSpy notifSpy(&client, &Aria2RpcClient::taskNotificationReceived);

        client.setEndpoint(QUrl(QStringLiteral("http://127.0.0.1:%1/jsonrpc").arg(server.serverPort())));
        QTRY_VERIFY_WITH_TIMEOUT(client.isWebSocketConnected() && serverSock != nullptr, 3000);
        QVERIFY(wsSpy.count() >= 1);

        serverSock->sendTextMessage(
            QStringLiteral("{\"jsonrpc\":\"2.0\",\"method\":\"aria2.onBtDownloadComplete\",\"params\":[{\"gid\":\"feedbeef\"}]}"));
        QTRY_COMPARE_WITH_TIMEOUT(notifSpy.count(), 1, 3000);
        QCOMPARE(notifSpy.first().at(0).toString(), QStringLiteral("aria2.onBtDownloadComplete"));
        QCOMPARE(notifSpy.first().at(1).toString(), QStringLiteral("feedbeef"));

        client.disconnectWebSocket();
    }
#endif

    void testBrowserBridgeServerAuthAndQueue() {
        BrowserBridgeServer bridge;
        bridge.setToken(QStringLiteral("test-secret-token-123"));
        bridge.setActiveNodeSummary(QStringLiteral("本机测试"));
        QVERIFY(bridge.start(0));
        QVERIFY(bridge.port() > 0);

        QNetworkAccessManager nam;
        nam.setProxy(QNetworkProxy::NoProxy);
        const QString base = QStringLiteral("http://127.0.0.1:%1").arg(bridge.port());

        // 1. GET /health
        {
            QNetworkReply *reply = nam.get(QNetworkRequest(QUrl(base + QStringLiteral("/health"))));
            QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 3000);
            QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
            const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
            QVERIFY(obj.value(QStringLiteral("ok")).toBool());
            QCOMPARE(obj.value(QStringLiteral("app")).toString(), QStringLiteral("AriaFlow"));
            reply->deleteLater();
        }

        // 2. POST /api/add with wrong token -> 401
        {
            QNetworkRequest req(QUrl(base + QStringLiteral("/api/add")));
            req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            req.setRawHeader("X-AriaFlow-Token", "wrong-token");
            QNetworkReply *reply = nam.post(req, "{\"url\":\"https://example.com/file.zip\"}");
            QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 3000);
            QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 401);
            reply->deleteLater();
        }

        // 3. POST /api/add with valid token -> 200 + signal
        {
            QSignalSpy dlSpy(&bridge, &BrowserBridgeServer::downloadRequested);
            QNetworkRequest req(QUrl(base + QStringLiteral("/api/add")));
            req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            req.setRawHeader("X-AriaFlow-Token", "test-secret-token-123");
            QNetworkReply *reply = nam.post(req, "{\"url\":\"https://example.com/archive.tar.gz\",\"split\":8,\"filename\":\"archive.tar.gz\"}");
            QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 3000);
            QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 200);
            QCOMPARE(dlSpy.count(), 1);
            QCOMPARE(dlSpy.first().at(0).toString(), QStringLiteral("https://example.com/archive.tar.gz"));
            QCOMPARE(dlSpy.first().at(2).toInt(), 8);
            reply->deleteLater();
        }

        // 4. POST /api/add with disallowed file:// scheme -> 400
        {
            QNetworkRequest req(QUrl(base + QStringLiteral("/api/add")));
            req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
            req.setRawHeader("X-AriaFlow-Token", "test-secret-token-123");
            QNetworkReply *reply = nam.post(req, "{\"url\":\"file:///etc/passwd\"}");
            QTRY_VERIFY_WITH_TIMEOUT(reply->isFinished(), 3000);
            QCOMPARE(reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt(), 400);
            reply->deleteLater();
        }
    }
};

QTEST_MAIN(RoadmapFeaturesTests)
#include "test_roadmap_features.moc"
