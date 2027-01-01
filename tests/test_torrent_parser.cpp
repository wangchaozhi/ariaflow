#include <QtTest/QtTest>

#include "TorrentParser.h"

class TestTorrentParser : public QObject {
    Q_OBJECT

private slots:
    void testSingleFileTorrent();
    void testMultiFileTorrent();
    void testInvalidTorrent();
};

void TestTorrentParser::testSingleFileTorrent() {
    const QByteArray bencode = "d4:infod6:lengthi1048576e4:name10:ubuntu.isoee";
    const ParsedTorrent parsed = TorrentParser::parseBytes(bencode);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("ubuntu.iso"));
    QCOMPARE(parsed.totalLength, 1048576);
    QCOMPARE(parsed.files.size(), 1);
    QCOMPARE(parsed.files.at(0).index, 1);
    QCOMPARE(parsed.files.at(0).name, QStringLiteral("ubuntu.iso"));
}

void TestTorrentParser::testMultiFileTorrent() {
    const QByteArray bencode =
        "d4:infod5:filesl"
        "d6:lengthi5000e4:pathl9:movie.mkvee"
        "d6:lengthi120e4:pathl4:subs6:zh.srtee"
        "e4:name10:DemoBundleee";
    const ParsedTorrent parsed = TorrentParser::parseBytes(bencode);
    QVERIFY(parsed.valid);
    QCOMPARE(parsed.name, QStringLiteral("DemoBundle"));
    QCOMPARE(parsed.totalLength, 5120);
    QCOMPARE(parsed.files.size(), 2);
    QCOMPARE(parsed.files.at(0).index, 1);
    QCOMPARE(parsed.files.at(0).name, QStringLiteral("movie.mkv"));
    QCOMPARE(parsed.files.at(1).index, 2);
    QCOMPARE(parsed.files.at(1).name, QStringLiteral("subs/zh.srt"));
}

void TestTorrentParser::testInvalidTorrent() {
    QVERIFY(!TorrentParser::parseBytes(QByteArray()).valid);
    QVERIFY(!TorrentParser::parseBytes("not-bencode").valid);
    QVERIFY(!TorrentParser::parseBytes("d3:fooi1ee").valid);
}

QTEST_GUILESS_MAIN(TestTorrentParser)

#include "test_torrent_parser.moc"
