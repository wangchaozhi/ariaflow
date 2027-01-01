#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include "LibtorrentEngine.h"

class TestLibtorrentEngine : public QObject {
    Q_OBJECT

private slots:
    void testAddPauseResumeRemoveAndRestore();
    void testCorruptedSessionStateRecovery();
};

void TestLibtorrentEngine::testAddPauseResumeRemoveAndRestore() {
    if (!LibtorrentEngine::isAvailable()) {
        QSKIP("libtorrent not enabled in this build");
    }

    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    const QString dataDir = tmpDir.filePath(QStringLiteral("lt_data"));
    const QString dlDir = tmpDir.filePath(QStringLiteral("downloads"));

    // Minimal valid single-file torrent with 20-byte pieces
    const QByteArray fakePieceHash(20, 'a');
    const QByteArray torrentBytes =
        QByteArray("d4:infod6:lengthi16384e4:name8:test.bin12:piece lengthi16384e6:pieces20:") +
        fakePieceHash + QByteArray("ee");

    QString gid;
    {
        LibtorrentEngine engine(nullptr, dataDir, true);
        engine.setProxy(QStringLiteral("socks5://127.0.0.1:1080"));
        engine.setProxy(QString());

        QString err;
        QVERIFY2(engine.addTorrentBytes(torrentBytes, dlDir, {1}, {}, err), qPrintable(err));

        qint64 down = 0, up = 0;
        QList<DownloadTask> tasks = engine.pollTasks(down, up);
        QCOMPARE(tasks.size(), 1);
        gid = tasks.at(0).gid;
        QVERIFY(LibtorrentEngine::isLibtorrentGid(gid));
        QVERIFY(!gid.endsWith(QStringLiteral("0000000000000000000000000000000000000000")));

        // Pause and verify safely without unchecked .at(0)
        engine.pauseTask(gid);
        auto currentStatus = [&]() -> QString {
            const auto list = engine.pollTasks(down, up);
            return list.isEmpty() ? QString() : list.at(0).status;
        };
        QTRY_COMPARE_WITH_TIMEOUT(currentStatus(), QStringLiteral("paused"), 3000);
    }

    // Reopen engine and verify paused task is restored as paused (without auto-resuming)
    {
        LibtorrentEngine engine2(nullptr, dataDir, true);
        engine2.restoreSavedTasks();
        qint64 down = 0, up = 0;
        auto currentStatus = [&]() -> QString {
            const auto list = engine2.pollTasks(down, up);
            return list.isEmpty() ? QString() : list.at(0).status;
        };
        QTRY_COMPARE_WITH_TIMEOUT(currentStatus(), QStringLiteral("paused"), 3000);

        engine2.resumeTask(gid);
        QTRY_COMPARE_WITH_TIMEOUT(currentStatus(), QStringLiteral("active"), 3000);

        engine2.removeTask(gid, false);
        QCOMPARE(engine2.pollTasks(down, up).size(), 0);
    }
}

void TestLibtorrentEngine::testCorruptedSessionStateRecovery() {
    if (!LibtorrentEngine::isAvailable()) {
        QSKIP("libtorrent not enabled in this build");
    }

    QTemporaryDir tmpDir;
    QVERIFY(tmpDir.isValid());
    const QString dataDir = tmpDir.filePath(QStringLiteral("corrupt_data"));
    QDir().mkpath(dataDir);

    QFile f(dataDir + QStringLiteral("/lt_session_state.bin"));
    QVERIFY(f.open(QIODevice::WriteOnly));
    f.write("not valid bencoded session params!!!");
    f.close();

    // Must NOT throw / terminate even when offlineTestMode=false reads corrupt state
    LibtorrentEngine engine(nullptr, dataDir, false);
    qint64 down = 0, up = 0;
    QCOMPARE(engine.pollTasks(down, up).size(), 0);
}

QTEST_GUILESS_MAIN(TestLibtorrentEngine)

#include "test_libtorrent_engine.moc"
