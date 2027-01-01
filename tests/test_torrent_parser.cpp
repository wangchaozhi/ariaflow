#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "TorrentParser.h"

class TestTorrentParser : public QObject {
    Q_OBJECT

private slots:
    void testSingleFileTorrentAndInfoHash();
    void testMultiFileTorrentAndPadding();
    void testV2FileTreeTorrent();
    void testSecurityLimitsAndMalformedInput();
    void testPathTraversalRejected();
    void testParseFile();
};

void TestTorrentParser::testSingleFileTorrentAndInfoHash() {
    const QByteArray rawInfo = "d6:lengthi1048576e4:name10:ubuntu.isoe";
    const QByteArray bencode = "d4:info" + rawInfo + "e";
    const ParsedTorrent parsed = TorrentParser::parseBytes(bencode);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("ubuntu.iso"));
    QCOMPARE(parsed.totalLength, 1048576);
    QCOMPARE(parsed.files.size(), 1);
    QCOMPARE(parsed.files.at(0).index, 1);
    QCOMPARE(parsed.files.at(0).name, QStringLiteral("ubuntu.iso"));

    const QString expectedSha1 = QString::fromLatin1(
        QCryptographicHash::hash(rawInfo, QCryptographicHash::Sha1).toHex());
    const QString expectedSha256 = QString::fromLatin1(
        QCryptographicHash::hash(rawInfo, QCryptographicHash::Sha256).toHex());
    QCOMPARE(parsed.infoHashV1, expectedSha1);
    QCOMPARE(parsed.infoHashV2, expectedSha256);
}

void TestTorrentParser::testMultiFileTorrentAndPadding() {
    // Includes a BEP 47 padding file at index 2; real files keep 1-based indices 1 and 3.
    const QByteArray bencode =
        "d4:infod5:filesl"
        "d6:lengthi5000e4:pathl9:movie.mkvee"
        "d4:attr1:p6:lengthi999e4:pathl4:.pad3:999ee"
        "d6:lengthi120e4:pathl4:subs6:zh.srtee"
        "e4:name10:DemoBundleee";
    const ParsedTorrent parsed = TorrentParser::parseBytes(bencode);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("DemoBundle"));
    QCOMPARE(parsed.totalLength, 5120);
    QCOMPARE(parsed.files.size(), 2);
    QCOMPARE(parsed.files.at(0).index, 1);
    QCOMPARE(parsed.files.at(0).name, QStringLiteral("movie.mkv"));
    QCOMPARE(parsed.files.at(1).index, 3);
    QCOMPARE(parsed.files.at(1).name, QStringLiteral("subs/zh.srt"));
}

void TestTorrentParser::testV2FileTreeTorrent() {
    const QByteArray bencode =
        "d4:infod9:file treed"
        "4:docsd9:readme.mdd0:d6:lengthi42eeee"
        "8:main.bind0:d6:lengthi1024eee"
        "e4:name8:V2Bundleee";
    const ParsedTorrent parsed = TorrentParser::parseBytes(bencode);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("V2Bundle"));
    QCOMPARE(parsed.totalLength, 1066);
    QCOMPARE(parsed.files.size(), 2);
}

void TestTorrentParser::testSecurityLimitsAndMalformedInput() {
    QVERIFY(!TorrentParser::parseBytes(QByteArray()).valid);
    QVERIFY(!TorrentParser::parseBytes("not-bencode").valid);
    QVERIFY(!TorrentParser::parseBytes("d3:fooi1ee").valid);

    // Signed 32-bit INT_MAX length overflow attack
    QVERIFY(!TorrentParser::parseBytes("d4:infod4:name2147483647:abcde6:lengthi1eee").valid);

    // Deep nesting stack overflow DoS attack
    const QByteArray deep = QByteArray(500, 'l') + QByteArray(500, 'e');
    const ParsedTorrent deepRes = TorrentParser::parseBytes(deep);
    QVERIFY(!deepRes.valid);
    QVERIFY(!deepRes.errorMessage.isEmpty());

    // Invalid BEP 3 integers & negative file length
    QVERIFY(!TorrentParser::parseBytes("d4:infod6:lengthi-0e4:name1:aee").valid);
    QVERIFY(!TorrentParser::parseBytes("d4:infod6:lengthi01e4:name1:aee").valid);
    QVERIFY(!TorrentParser::parseBytes("d4:infod6:lengthi-5e4:name1:aee").valid);

    // Empty files list must produce error message
    const ParsedTorrent emptyFiles = TorrentParser::parseBytes("d4:infod5:filesle4:name4:testee");
    QVERIFY(!emptyFiles.valid);
    QVERIFY(!emptyFiles.errorMessage.isEmpty());
}

void TestTorrentParser::testPathTraversalRejected() {
    // '..' in multi-file path
    const QByteArray dotdot =
        "d4:infod5:filesld6:lengthi10e4:pathl2:..6:passwd4:.txteee4:name4:evilee";
    QVERIFY(!TorrentParser::parseBytes(dotdot).valid);

    // Slash inside name
    const QByteArray slashName = "d4:infod6:lengthi10e4:name9:../a/b.txtee";
    QVERIFY(!TorrentParser::parseBytes(slashName).valid);

    // Backslash or Windows drive letter
    const QByteArray drivePath =
        "d4:infod5:filesld6:lengthi10e4:pathl2:C:5:a.exeeee4:name4:evilee";
    QVERIFY(!TorrentParser::parseBytes(drivePath).valid);
}

void TestTorrentParser::testParseFile() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("sample.torrent"));
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("d4:infod6:lengthi256e4:name8:demo.txtee");
    f.close();

    const ParsedTorrent parsed = TorrentParser::parseFile(path);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("demo.txt"));
    QCOMPARE(parsed.totalLength, 256);

    QVERIFY(!TorrentParser::parseFile(dir.filePath(QStringLiteral("missing.torrent"))).valid);
}

QTEST_GUILESS_MAIN(TestTorrentParser)

#include "test_torrent_parser.moc"
