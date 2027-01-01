#include <QJsonArray>
#include <QJsonObject>
#include <QtTest/QtTest>

#include "Aria2RpcClient.h"

class TestRpcClient : public QObject {
    Q_OBJECT

private slots:
    void testExtractMagnetInfoHashHexAndBase32();
    void testParseTaskJsonVariants();
};

void TestRpcClient::testExtractMagnetInfoHashHexAndBase32() {
    const QString hexMagnet = QStringLiteral(
        "magnet:?xt=urn:btih:08ada5a7a6183aae1e09d831df6748d566095a10&dn=Sintel");
    QCOMPARE(Aria2RpcClient::extractMagnetInfoHash(hexMagnet),
             QStringLiteral("08ADA5A7A6183AAE1E09D831DF6748D566095A10"));

    // 32-char Base32 encoding of 20 bytes of 0x00..0x13 (RFC 4648)
    // "AAAAAAAAAAAAAAAA" x2 = 20 zero bytes
    const QString b32Magnet = QStringLiteral(
        "magnet:?xt=urn:btih:AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA&dn=Zero");
    QCOMPARE(Aria2RpcClient::extractMagnetInfoHash(b32Magnet),
             QStringLiteral("0000000000000000000000000000000000000000"));

    QCOMPARE(Aria2RpcClient::extractMagnetInfoHash(QStringLiteral("https://example.com/a.zip")), QString());
}

void TestRpcClient::testParseTaskJsonVariants() {
    // 1. HTTPS task with percent-encoded filename and error
    QJsonObject httpObj{
        {QStringLiteral("gid"), QStringLiteral("abc12345")},
        {QStringLiteral("status"), QStringLiteral("error")},
        {QStringLiteral("totalLength"), QStringLiteral("2048")},
        {QStringLiteral("completedLength"), QStringLiteral("512")},
        {QStringLiteral("downloadSpeed"), QStringLiteral("0")},
        {QStringLiteral("uploadSpeed"), QStringLiteral("0")},
        {QStringLiteral("connections"), QStringLiteral("0")},
        {QStringLiteral("dir"), QStringLiteral("/downloads")},
        {QStringLiteral("errorMessage"), QStringLiteral("Resource not found")},
        {QStringLiteral("files"), QJsonArray{
            QJsonObject{
                {QStringLiteral("index"), QStringLiteral("1")},
                {QStringLiteral("path"), QString()},
                {QStringLiteral("length"), QStringLiteral("2048")},
                {QStringLiteral("completedLength"), QStringLiteral("512")},
                {QStringLiteral("selected"), QStringLiteral("true")},
                {QStringLiteral("uris"), QJsonArray{
                    QJsonObject{{QStringLiteral("uri"), QStringLiteral("https://example.org/My%20File.zip")}}
                }}
            }
        }}
    };

    const DownloadTask parsedHttp = Aria2RpcClient::parseTaskJson(httpObj);
    QCOMPARE(parsedHttp.protocol, QStringLiteral("HTTPS"));
    QCOMPARE(parsedHttp.name, QStringLiteral("My File.zip"));
    QCOMPARE(parsedHttp.errorMessage, QStringLiteral("Resource not found"));
    QCOMPARE(parsedHttp.progress(), 0.25);

    // 2. Magnet task with only infoHash (no bittorrent dict yet) must be classified as BT
    QJsonObject magnetObj{
        {QStringLiteral("gid"), QStringLiteral("mag999")},
        {QStringLiteral("status"), QStringLiteral("active")},
        {QStringLiteral("infoHash"), QStringLiteral("08ada5a7a6183aae1e09d831df6748d566095a10")},
        {QStringLiteral("dir"), QStringLiteral("/downloads")}
    };

    const DownloadTask parsedMag = Aria2RpcClient::parseTaskJson(magnetObj);
    QCOMPARE(parsedMag.protocol, QStringLiteral("BT"));
    QCOMPARE(parsedMag.uri, QStringLiteral("magnet:?xt=urn:btih:08ada5a7a6183aae1e09d831df6748d566095a10"));
}

QTEST_GUILESS_MAIN(TestRpcClient)

#include "test_rpc_client.moc"
