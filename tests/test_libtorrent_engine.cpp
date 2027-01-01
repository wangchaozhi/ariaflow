#include <QtTest/QtTest>
#include <QDir>
#include <QTemporaryDir>

#include "LibtorrentEngine.h"

class TestLibtorrentEngine : public QObject {
    Q_OBJECT

private slots:
    void testAddPauseResumeRemove();
};

void TestLibtorrentEngine::testAddPauseResumeRemove() {
    if (!LibtorrentEngine::isAvailable()) {
        QSKIP("libtorrent not enabled in this build");
    }

    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());

    // Minimal valid single-file torrent with 20-byte pieces
    const QByteArray fakePieceHash(20, 'a');
    const QByteArray torrentBytes =
        QByteArray("d4:infod6:lengthi16384e4:name8:test.bin12:piece lengthi16384e6:pieces20:") +
        fakePieceHash + QByteArray("ee");

    LibtorrentEngine engine;
    QString err;
    QVERIFY2(engine.addTorrentBytes(torrentBytes, tmpDir.path(), {1}, {}, err), qPrintable(err));

    qint64 down = 0, up = 0;
    QList<DownloadTask> tasks = engine.pollTasks(down, up);
    QCOMPARE(tasks.size(), 1);
    const QString gid = tasks.at(0).gid;
    qDebug() << "Added GID:" << gid << "initial status:" << tasks.at(0).status;
    QVERIFY(LibtorrentEngine::isLibtorrentGid(gid));
    QVERIFY(!gid.endsWith(QStringLiteral("0000000000000000000000000000000000000000")));

    // Test Pause
    engine.pauseTask(gid);
    QTRY_COMPARE_WITH_TIMEOUT(engine.pollTasks(down, up).at(0).status, QStringLiteral("paused"), 3000);

    // Test Resume
    engine.resumeTask(gid);
    QTRY_COMPARE_WITH_TIMEOUT(engine.pollTasks(down, up).at(0).status, QStringLiteral("active"), 3000);

    // Test Remove
    engine.removeTask(gid);
    tasks = engine.pollTasks(down, up);
    QCOMPARE(tasks.size(), 0);
}

QTEST_GUILESS_MAIN(TestLibtorrentEngine)

#include "test_libtorrent_engine.moc"
