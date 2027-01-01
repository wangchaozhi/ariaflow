#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "HistoryDatabase.h"

class TestHistoryDatabase : public QObject {
    Q_OBJECT

private slots:
    void testCrudAndOrdering();
    void testMultiFilePreservationAndConflictUpdate();
    void testDefaultUniqueConnectionsAndEdgeCases();
};

void TestHistoryDatabase::testCrudAndOrdering() {
    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    const QString dbPath = tmpDir.filePath(QStringLiteral("test_history.db"));

    HistoryDatabase db(QStringLiteral("test_history_conn"));
    QVERIFY(db.open(dbPath));
    QVERIFY(db.loadAllCompleted().isEmpty());

    DownloadTask t1;
    t1.gid = QStringLiteral("gid-http-1");
    t1.name = QStringLiteral("vlc.dmg");
    t1.protocol = QStringLiteral("HTTPS");
    t1.status = QStringLiteral("complete");
    t1.totalLength = 54300000;
    t1.completedLength = 54300000;
    t1.dir = QStringLiteral("/tmp/downloads");
    t1.uri = QStringLiteral("https://example.org/vlc.dmg");
    t1.files = {TaskFile{1, QStringLiteral("vlc.dmg"), QStringLiteral("/tmp/downloads/vlc.dmg"), 54300000, 54300000, true}};

    QVERIFY(db.upsertCompletedTask(t1, QStringLiteral("aria2")));

    DownloadTask t2;
    t2.gid = QStringLiteral("lt:08ada5a7a6183aae1e09d831df6748d566095a10");
    t2.name = QStringLiteral("Sintel");
    t2.protocol = QStringLiteral("BT");
    t2.status = QStringLiteral("complete");
    t2.totalLength = 129000000;
    t2.completedLength = 129000000;
    t2.dir = QStringLiteral("/tmp/downloads");
    t2.files = {TaskFile{1, QStringLiteral("Sintel.mp4"), QStringLiteral("Sintel/Sintel.mp4"), 129000000, 129000000, true}};

    QVERIFY(db.upsertCompletedTask(t2, QStringLiteral("libtorrent")));

    const QList<DownloadTask> loaded = db.loadAllCompleted();
    QCOMPARE(loaded.size(), 2);
    QCOMPARE(loaded.at(0).gid, t2.gid);
    QCOMPARE(loaded.at(0).name, QStringLiteral("Sintel"));
    QCOMPARE(loaded.at(1).gid, t1.gid);
    QCOMPARE(loaded.at(1).files.size(), 1);
    QCOMPARE(loaded.at(1).files.at(0).path, QStringLiteral("/tmp/downloads/vlc.dmg"));

    QVERIFY(db.removeByGid(t1.gid));
    db.close();

    HistoryDatabase db2(QStringLiteral("test_history_conn_2"));
    QVERIFY(db2.open(dbPath));
    const QList<DownloadTask> afterReopen = db2.loadAllCompleted();
    QCOMPARE(afterReopen.size(), 1);
    QCOMPARE(afterReopen.at(0).gid, t2.gid);
}

void TestHistoryDatabase::testMultiFilePreservationAndConflictUpdate() {
    HistoryDatabase db;
    QVERIFY(db.open(QStringLiteral(":memory:")));

    DownloadTask multi;
    multi.gid = QStringLiteral("lt:multi");
    multi.name = QStringLiteral("MoviePack");
    multi.protocol = QStringLiteral("BT");
    multi.status = QStringLiteral("complete");
    multi.totalLength = 1500;
    multi.dir = QStringLiteral("/downloads");
    multi.uri = QStringLiteral("magnet:?xt=urn:btih:0123456789abcdef0123456789abcdef01234567");
    multi.files = {
        TaskFile{1, QStringLiteral("movie.mkv"), QStringLiteral("MoviePack/movie.mkv"), 1400, 1400, true},
        TaskFile{2, QStringLiteral("subs.srt"), QStringLiteral("MoviePack/subs.srt"), 100, 100, true}
    };

    QVERIFY(db.upsertCompletedTasks({multi}, QStringLiteral("libtorrent")));
    const QList<DownloadTask> loaded = db.loadAllCompleted();
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(loaded.at(0).files.size(), 2);
    QCOMPARE(loaded.at(0).files.at(0).length, 1400LL);
    QCOMPARE(loaded.at(0).files.at(1).name, QStringLiteral("subs.srt"));

    // Conflict update with empty fields must preserve existing metadata
    DownloadTask partialUpdate;
    partialUpdate.gid = QStringLiteral("lt:multi");
    partialUpdate.totalLength = 0;
    QVERIFY(db.upsertCompletedTask(partialUpdate, QStringLiteral("libtorrent")));

    const QList<DownloadTask> afterConflict = db.loadAllCompleted();
    QCOMPARE(afterConflict.size(), 1);
    QCOMPARE(afterConflict.at(0).name, QStringLiteral("MoviePack"));
    QCOMPARE(afterConflict.at(0).totalLength, 1500LL);
    QCOMPARE(afterConflict.at(0).files.size(), 2);
}

void TestHistoryDatabase::testDefaultUniqueConnectionsAndEdgeCases() {
    // Two default-constructed instances must not collide on Qt SQL connection names
    HistoryDatabase dbA;
    HistoryDatabase dbB;
    QVERIFY(dbA.open(QStringLiteral(":memory:")));
    QVERIFY(dbB.open(QStringLiteral(":memory:")));

    DownloadTask t;
    t.gid = QStringLiteral("  gid-trim  ");
    t.name = QStringLiteral("a.bin");
    t.totalLength = 10;
    QVERIFY(dbA.upsertCompletedTask(t, QStringLiteral("aria2")));
    QCOMPARE(dbA.loadAllCompleted().size(), 1);
    QCOMPARE(dbA.loadAllCompleted().at(0).gid, QStringLiteral("gid-trim"));
    QCOMPARE(dbB.loadAllCompleted().size(), 0);

    QVERIFY(!dbA.upsertCompletedTask(DownloadTask{}, QStringLiteral("aria2")));
    QVERIFY(!dbA.removeByGid(QStringLiteral("   ")));

    dbA.close();
    QVERIFY(!dbA.isOpen());
    QVERIFY(dbA.loadAllCompleted().isEmpty());
}

QTEST_GUILESS_MAIN(TestHistoryDatabase)

#include "test_history_database.moc"
