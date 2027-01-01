#include <QtTest/QtTest>
#include <QTemporaryDir>

#include "HistoryDatabase.h"

class TestHistoryDatabase : public QObject {
    Q_OBJECT

private slots:
    void testCrudAndOrdering();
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
    QTest::qWait(5);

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

    // Remove one and verify persistence across reopen
    QVERIFY(db.removeByGid(t1.gid));
    db.close();

    HistoryDatabase db2(QStringLiteral("test_history_conn_2"));
    QVERIFY(db2.open(dbPath));
    const QList<DownloadTask> afterReopen = db2.loadAllCompleted();
    QCOMPARE(afterReopen.size(), 1);
    QCOMPARE(afterReopen.at(0).gid, t2.gid);
}

QTEST_GUILESS_MAIN(TestHistoryDatabase)

#include "test_history_database.moc"
