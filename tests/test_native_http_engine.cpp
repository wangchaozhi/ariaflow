#include <QDir>
#include <QFile>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

#include "NativeHttpEngine.h"

namespace {

class MockHttpFileServer : public QObject {
    Q_OBJECT
public:
    explicit MockHttpFileServer(QByteArray payload, QString contentDisposition = {}, QObject *parent = nullptr)
        : QObject(parent), m_payload(std::move(payload)), m_contentDisposition(std::move(contentDisposition)) {
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket *sock = m_server.nextPendingConnection()) {
                handleClient(sock);
            }
        });
    }

    bool start() {
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    quint16 port() const { return m_server.serverPort(); }
    QList<qint64> seenRangeStarts;

private:
    void handleClient(QTcpSocket *sock) {
        auto buf = std::make_shared<QByteArray>();
        connect(sock, &QTcpSocket::disconnected, sock, &QObject::deleteLater);
        connect(sock, &QTcpSocket::readyRead, this, [this, sock, buf]() {
            buf->append(sock->readAll());
            const int end = buf->indexOf("\r\n\r\n");
            if (end < 0) return;

            const QString headerStr = QString::fromLatin1(buf->left(end));
            static const QRegularExpression reRange(
                QStringLiteral("Range:\\s*bytes=(\\d+)-"),
                QRegularExpression::CaseInsensitiveOption);
            const QRegularExpressionMatch m = reRange.match(headerStr);

            QByteArray resp;
            if (m.hasMatch()) {
                const qint64 offset = m.captured(1).toLongLong();
                seenRangeStarts.append(offset);
                const QByteArray slice = m_payload.mid(offset);
                resp.append("HTTP/1.1 206 Partial Content\r\n");
                resp.append("Accept-Ranges: bytes\r\n");
                resp.append("Content-Range: bytes " + QByteArray::number(offset) + "-"
                            + QByteArray::number(m_payload.size() - 1) + "/"
                            + QByteArray::number(m_payload.size()) + "\r\n");
                resp.append("Content-Length: " + QByteArray::number(slice.size()) + "\r\n");
                resp.append("Connection: close\r\n\r\n");
                resp.append(slice);
            } else {
                resp.append("HTTP/1.1 200 OK\r\n");
                resp.append("Accept-Ranges: bytes\r\n");
                if (!m_contentDisposition.isEmpty()) {
                    resp.append("Content-Disposition: " + m_contentDisposition.toUtf8() + "\r\n");
                }
                resp.append("Content-Length: " + QByteArray::number(m_payload.size()) + "\r\n");
                resp.append("Connection: close\r\n\r\n");
                resp.append(m_payload);
            }
            sock->write(resp);
            sock->disconnectFromHost();
        });
    }

    QTcpServer m_server;
    QByteArray m_payload;
    QString m_contentDisposition;
};

} // namespace

class NativeHttpEngineTests : public QObject {
    Q_OBJECT
private slots:
    void testSanitizeFileNameAndContentDisposition() {
        QCOMPARE(NativeHttpEngine::sanitizeFileName(QStringLiteral("../../etc/passwd")), QStringLiteral("passwd"));
        QCOMPARE(NativeHttpEngine::sanitizeFileName(QStringLiteral("C:\\Windows\\evil.exe")), QStringLiteral("evil.exe"));
        QCOMPARE(NativeHttpEngine::sanitizeFileName(QStringLiteral("...hidden.zip")), QStringLiteral("hidden.zip"));
        QVERIFY(NativeHttpEngine::sanitizeFileName(QStringLiteral("..")).isEmpty());

        QCOMPARE(NativeHttpEngine::extractFileNameFromHeader(
                     QStringLiteral("attachment; filename=\"report-2026.pdf\"")),
                 QStringLiteral("report-2026.pdf"));
        QCOMPARE(NativeHttpEngine::extractFileNameFromHeader(
                     QStringLiteral("attachment; filename*=UTF-8''%E6%B5%8B%E8%AF%95%E6%96%87%E4%BB%B6.zip")),
                 QStringLiteral("测试文件.zip"));
        QCOMPARE(NativeHttpEngine::extractFileNameFromHeader(
                     QStringLiteral("attachment; filename=../../escape.bin")),
                 QStringLiteral("escape.bin"));
    }

    void testCompleteDownloadWithContentDisposition() {
        QByteArray payload(128 * 1024, '\0');
        for (int i = 0; i < payload.size(); ++i) {
            payload[i] = static_cast<char>((i * 31) & 0xFF);
        }

        MockHttpFileServer server(payload, QStringLiteral("attachment; filename=\"sample-pack.bin\""));
        QVERIFY(server.start());

        QTemporaryDir stateDir;
        QTemporaryDir dlDir;
        QVERIFY(stateDir.isValid());
        QVERIFY(dlDir.isValid());

        NativeHttpEngine engine(nullptr, stateDir.path());
        engine.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        QSignalSpy doneSpy(&engine, &NativeHttpEngine::taskCompleted);

        const QString gid = engine.addUri(
            QStringLiteral("http://127.0.0.1:%1/download").arg(server.port()),
            dlDir.path());
        QVERIFY(NativeHttpEngine::isNativeGid(gid));

        QTRY_COMPARE_WITH_TIMEOUT(doneSpy.count(), 1, 5000);
        QCOMPARE(doneSpy.first().at(1).toString(), QStringLiteral("sample-pack.bin"));

        QFile saved(QDir(dlDir.path()).filePath(QStringLiteral("sample-pack.bin")));
        QVERIFY(saved.open(QIODevice::ReadOnly));
        QCOMPARE(saved.readAll(), payload);
    }

    void testBreakpointRangeResumeFromPartialFile() {
        QByteArray payload;
        payload.reserve(64 * 1024);
        for (int i = 0; i < 64 * 1024; ++i) {
            payload.append(static_cast<char>((i * 17 + 5) & 0xFF));
        }

        MockHttpFileServer server(payload);
        QVERIFY(server.start());

        QTemporaryDir stateDir;
        QTemporaryDir dlDir;
        QVERIFY(stateDir.isValid());
        QVERIFY(dlDir.isValid());

        // Pre-seed a paused task + partial file covering the first 20,000 bytes
        const qint64 prefixLen = 20000;
        const QString gid = QStringLiteral("http:resume123456");
        const QString partPath = QDir(dlDir.path()).filePath(QStringLiteral("resumable.dat.resume.ariaflow.part"));
        {
            QFile pf(partPath);
            QVERIFY(pf.open(QIODevice::WriteOnly));
            QCOMPARE(pf.write(payload.left(prefixLen)), prefixLen);
        }
        {
            QFile sf(QDir(stateDir.path()).filePath(QStringLiteral("native_http_tasks.json")));
            QVERIFY(sf.open(QIODevice::WriteOnly));
            QJsonObject obj;
            obj.insert(QStringLiteral("gid"), gid);
            obj.insert(QStringLiteral("uri"), QStringLiteral("http://127.0.0.1:%1/resumable.dat").arg(server.port()));
            obj.insert(QStringLiteral("dir"), dlDir.path());
            obj.insert(QStringLiteral("name"), QStringLiteral("resumable.dat"));
            obj.insert(QStringLiteral("finalPath"), QDir(dlDir.path()).filePath(QStringLiteral("resumable.dat")));
            obj.insert(QStringLiteral("partPath"), partPath);
            obj.insert(QStringLiteral("protocol"), QStringLiteral("HTTP"));
            obj.insert(QStringLiteral("status"), QStringLiteral("paused"));
            obj.insert(QStringLiteral("totalLength"), static_cast<double>(payload.size()));
            obj.insert(QStringLiteral("completedLength"), static_cast<double>(prefixLen));
            sf.write(QJsonDocument(QJsonArray{obj}).toJson(QJsonDocument::Compact));
        }

        NativeHttpEngine engine(nullptr, stateDir.path());
        engine.setProxy(QNetworkProxy(QNetworkProxy::NoProxy));
        engine.restoreSavedTasks();

        qint64 speed = 0;
        const QList<DownloadTask> initial = engine.pollTasks(speed);
        QCOMPARE(initial.size(), 1);
        QCOMPARE(initial.first().status, QStringLiteral("paused"));
        QCOMPARE(initial.first().completedLength, prefixLen);

        QSignalSpy doneSpy(&engine, &NativeHttpEngine::taskCompleted);
        engine.resumeTask(gid);
        QTRY_COMPARE_WITH_TIMEOUT(doneSpy.count(), 1, 5000);

        QCOMPARE(server.seenRangeStarts.size(), 1);
        QCOMPARE(server.seenRangeStarts.first(), prefixLen);

        QFile finalFile(QDir(dlDir.path()).filePath(QStringLiteral("resumable.dat")));
        QVERIFY(finalFile.open(QIODevice::ReadOnly));
        QCOMPARE(finalFile.readAll(), payload);
        QVERIFY(!QFileInfo::exists(partPath));
    }
};

QTEST_MAIN(NativeHttpEngineTests)
#include "test_native_http_engine.moc"
