#include <QAbstractItemModelTester>
#include <QSignalSpy>
#include <QtTest>

#include "core/DownloadTask.h"
#include "core/TaskListModel.h"

class TestTaskModel : public QObject {
    Q_OBJECT

private slots:
    void testDownloadTaskProgressEdgeCases();
    void testModelCountsAndNoSpuriousEmits();
    void testModelFiltering();
    void testModelSearchQuery();
    void testTaskByGid();
    void testIncrementalUpdatesWithModelTester();

private:
    static QList<DownloadTask> makeSampleTasks() {
        DownloadTask t1;
        t1.gid = QStringLiteral("gid-001");
        t1.name = QStringLiteral("Ubuntu-24.04-Desktop.iso");
        t1.protocol = QStringLiteral("HTTPS");
        t1.status = QStringLiteral("active");
        t1.totalLength = 4000;
        t1.completedLength = 1000;
        t1.downloadSpeed = 512000;
        t1.uploadSpeed = 0;
        t1.connections = 8;
        t1.dir = QStringLiteral("/downloads");
        t1.uri = QStringLiteral("https://releases.ubuntu.com/ubuntu.iso");
        t1.bitfield = QStringLiteral("f0");
        t1.numPieces = 8;

        DownloadTask t2;
        t2.gid = QStringLiteral("gid-002");
        t2.name = QStringLiteral("ArchLinux.torrent");
        t2.protocol = QStringLiteral("BT");
        t2.status = QStringLiteral("waiting");
        t2.totalLength = 2000;
        t2.completedLength = 0;
        t2.connections = 0;

        DownloadTask t3;
        t3.gid = QStringLiteral("gid-003");
        t3.name = QStringLiteral("Qt6-Source.tar.xz");
        t3.protocol = QStringLiteral("HTTP");
        t3.status = QStringLiteral("paused");
        t3.totalLength = 1000;
        t3.completedLength = 500;

        DownloadTask t4;
        t4.gid = QStringLiteral("gid-004");
        t4.name = QStringLiteral("Blender-4.2.torrent");
        t4.protocol = QStringLiteral("BT");
        t4.status = QStringLiteral("complete");
        t4.totalLength = 5000;
        t4.completedLength = 5000;

        DownloadTask t5;
        t5.gid = QStringLiteral("gid-005");
        t5.name = QStringLiteral("Broken-File.zip");
        t5.protocol = QStringLiteral("FTP");
        t5.status = QStringLiteral("error");
        t5.errorMessage = QStringLiteral("404 Not Found");
        t5.totalLength = 0;
        t5.completedLength = 0;

        return {t1, t2, t3, t4, t5};
    }
};

void TestTaskModel::testDownloadTaskProgressEdgeCases() {
    DownloadTask zeroActive;
    zeroActive.status = QStringLiteral("active");
    zeroActive.totalLength = 0;
    zeroActive.completedLength = 0;
    QCOMPARE(zeroActive.progress(), 0.0);

    DownloadTask zeroComplete;
    zeroComplete.status = QStringLiteral("complete");
    zeroComplete.totalLength = 0;
    zeroComplete.completedLength = 0;
    QCOMPARE(zeroComplete.progress(), 1.0);

    DownloadTask negativeTotal;
    negativeTotal.status = QStringLiteral("paused");
    negativeTotal.totalLength = -100;
    negativeTotal.completedLength = 50;
    QCOMPARE(negativeTotal.progress(), 0.0);

    DownloadTask normal;
    normal.status = QStringLiteral("active");
    normal.totalLength = 1000;
    normal.completedLength = 250;
    QCOMPARE(normal.progress(), 0.25);

    DownloadTask clampedHigh;
    clampedHigh.status = QStringLiteral("active");
    clampedHigh.totalLength = 1000;
    clampedHigh.completedLength = 1500;
    QCOMPARE(clampedHigh.progress(), 1.0);

    DownloadTask clampedLow;
    clampedLow.status = QStringLiteral("active");
    clampedLow.totalLength = 1000;
    clampedLow.completedLength = -200;
    QCOMPARE(clampedLow.progress(), 0.0);
}

void TestTaskModel::testModelCountsAndNoSpuriousEmits() {
    TaskListModel model;
    QSignalSpy countsSpy(&model, &TaskListModel::countsChanged);
    QSignalSpy dataSpy(&model, &TaskListModel::dataChanged);

    QCOMPARE(model.totalCount(), 0);
    QCOMPARE(model.activeCount(), 0);
    QCOMPARE(model.pausedCount(), 0);
    QCOMPARE(model.completedCount(), 0);
    QCOMPARE(model.btCount(), 0);
    QCOMPARE(model.errorCount(), 0);
    QCOMPARE(model.downloadingCount(), 0);

    const QList<DownloadTask> sample = makeSampleTasks();
    model.setAllTasks(sample);

    QCOMPARE(countsSpy.count(), 1);
    QCOMPARE(model.totalCount(), 5);
    QCOMPARE(model.activeCount(), 2);      // active + waiting
    QCOMPARE(model.pausedCount(), 1);
    QCOMPARE(model.completedCount(), 1);
    QCOMPARE(model.btCount(), 2);
    QCOMPARE(model.errorCount(), 1);
    QCOMPARE(model.downloadingCount(), 4); // active + waiting + paused + error

    // Setting identical tasks again must emit zero countsChanged and zero dataChanged
    model.setAllTasks(sample);
    QCOMPARE(countsSpy.count(), 1);
    QCOMPARE(dataSpy.count(), 0);

    // Updating only progress/speed of 1 task must NOT emit countsChanged and only touch row 0
    QList<DownloadTask> updated = sample;
    updated[0].completedLength = 2000;
    model.setAllTasks(updated);
    QCOMPARE(countsSpy.count(), 1);
    QCOMPARE(dataSpy.count(), 1);
    QCOMPARE(dataSpy.at(0).at(0).toModelIndex().row(), 0);
}

void TestTaskModel::testModelFiltering() {
    TaskListModel model;
    model.setAllTasks(makeSampleTasks());

    QCOMPARE(model.rowCount(), 5);

    model.setFilter(QStringLiteral("active"));
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-001"));
    QCOMPARE(model.data(model.index(1, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-002"));

    model.setFilter(QStringLiteral("downloading"));
    QCOMPARE(model.rowCount(), 4);

    model.setFilter(QStringLiteral("paused"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-003"));

    model.setFilter(QStringLiteral("completed"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-004"));

    model.setFilter(QStringLiteral("error"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-005"));

    model.setFilter(QStringLiteral("bt"));
    QCOMPARE(model.rowCount(), 2);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-002"));
    QCOMPARE(model.data(model.index(1, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-004"));

    model.setFilter(QStringLiteral("all"));
    QCOMPARE(model.rowCount(), 5);
}

void TestTaskModel::testModelSearchQuery() {
    TaskListModel model;
    model.setAllTasks(makeSampleTasks());

    model.setSearchQuery(QStringLiteral("  uBuNtU  "));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-001"));

    // Match via URI as well
    model.setSearchQuery(QStringLiteral("releases.ubuntu.com"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-001"));

    model.setSearchQuery(QStringLiteral("bt"));
    QCOMPARE(model.rowCount(), 2);

    model.setFilter(QStringLiteral("completed"));
    model.setSearchQuery(QStringLiteral("blender"));
    QCOMPARE(model.rowCount(), 1);
    QCOMPARE(model.data(model.index(0, 0), TaskListModel::GidRole).toString(), QStringLiteral("gid-004"));

    model.setSearchQuery(QStringLiteral("nonexistent-package"));
    QCOMPARE(model.rowCount(), 0);

    model.setSearchQuery(QString());
    model.setFilter(QStringLiteral("all"));
    QCOMPARE(model.rowCount(), 5);
}

void TestTaskModel::testTaskByGid() {
    TaskListModel model;
    model.setAllTasks(makeSampleTasks());

    model.setFilter(QStringLiteral("paused"));

    const QVariantMap found = model.taskByGid(QStringLiteral("gid-001"));
    QVERIFY(!found.isEmpty());
    QCOMPARE(found.value(QStringLiteral("gid")).toString(), QStringLiteral("gid-001"));
    QCOMPARE(found.value(QStringLiteral("name")).toString(), QStringLiteral("Ubuntu-24.04-Desktop.iso"));
    QCOMPARE(found.value(QStringLiteral("protocol")).toString(), QStringLiteral("HTTPS"));
    QCOMPARE(found.value(QStringLiteral("status")).toString(), QStringLiteral("active"));
    QCOMPARE(found.value(QStringLiteral("totalLength")).toLongLong(), 4000LL);
    QCOMPARE(found.value(QStringLiteral("completedLength")).toLongLong(), 1000LL);
    QCOMPARE(found.value(QStringLiteral("downloadSpeed")).toLongLong(), 512000LL);
    QCOMPARE(found.value(QStringLiteral("connections")).toInt(), 8);
    QCOMPARE(found.value(QStringLiteral("progress")).toDouble(), 0.25);
    QCOMPARE(found.value(QStringLiteral("dir")).toString(), QStringLiteral("/downloads"));
    QCOMPARE(found.value(QStringLiteral("uri")).toString(), QStringLiteral("https://releases.ubuntu.com/ubuntu.iso"));
    QCOMPARE(found.value(QStringLiteral("bitfield")).toString(), QStringLiteral("f0"));
    QCOMPARE(found.value(QStringLiteral("numPieces")).toInt(), 8);

    const QVariantMap missing = model.taskByGid(QStringLiteral("gid-does-not-exist"));
    QVERIFY(missing.isEmpty());
}

void TestTaskModel::testIncrementalUpdatesWithModelTester() {
    TaskListModel model;
    QAbstractItemModelTester tester(&model, QAbstractItemModelTester::FailureReportingMode::QtTest);
    QSignalSpy resetSpy(&model, &TaskListModel::modelReset);
    QSignalSpy insertSpy(&model, &TaskListModel::rowsInserted);
    QSignalSpy removeSpy(&model, &TaskListModel::rowsRemoved);
    QSignalSpy moveSpy(&model, &TaskListModel::rowsMoved);

    QList<DownloadTask> tasks = makeSampleTasks();
    model.setAllTasks(tasks);
    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(insertSpy.count() > 0);

    // Reorder: move last item to first
    tasks.move(4, 0);
    model.setAllTasks(tasks);
    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(moveSpy.count() > 0);
    QCOMPARE(model.data(model.index(0, 0), Qt::DisplayRole).toString(), QStringLiteral("Broken-File.zip"));

    // Remove middle item
    tasks.removeAt(2);
    model.setAllTasks(tasks);
    QCOMPARE(resetSpy.count(), 0);
    QVERIFY(removeSpy.count() > 0);
    QCOMPARE(model.rowCount(), 4);
}

QTEST_GUILESS_MAIN(TestTaskModel)
#include "test_task_model.moc"
