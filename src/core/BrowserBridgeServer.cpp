#include "BrowserBridgeServer.h"

#include <QHostAddress>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSettings>
#include <QTcpSocket>
#include <QUrl>
#include <memory>

#ifndef ARIAFLOW_VERSION
#define ARIAFLOW_VERSION "0.2.0"
#endif

namespace {

bool constantTimeEquals(const QByteArray &a, const QByteArray &b) {
    if (a.size() != b.size() || a.isEmpty()) {
        return false;
    }
    unsigned char diff = 0;
    for (int i = 0; i < a.size(); ++i) {
        diff |= static_cast<unsigned char>(a.at(i) ^ b.at(i));
    }
    return diff == 0;
}

} // namespace

BrowserBridgeServer::BrowserBridgeServer(QObject *parent)
    : QObject(parent) {
    QSettings settings;
    m_token = settings.value(QStringLiteral("bridge/token")).toString().trimmed();
    if (m_token.isEmpty()) {
        m_token = generateToken();
        settings.setValue(QStringLiteral("bridge/token"), m_token);
    }

    connect(&m_server, &QTcpServer::newConnection, this, [this]() {
        while (QTcpSocket *sock = m_server.nextPendingConnection()) {
            handleConnection(sock);
        }
    });
}

BrowserBridgeServer::~BrowserBridgeServer() {
    stop();
}

QString BrowserBridgeServer::generateToken() {
    QByteArray bytes(16, Qt::Uninitialized);
    auto *rng = QRandomGenerator::system();
    for (int i = 0; i < bytes.size(); i += 4) {
        const quint32 v = rng->generate();
        bytes[i] = static_cast<char>(v & 0xFF);
        bytes[i + 1] = static_cast<char>((v >> 8) & 0xFF);
        bytes[i + 2] = static_cast<char>((v >> 16) & 0xFF);
        bytes[i + 3] = static_cast<char>((v >> 24) & 0xFF);
    }
    return QString::fromLatin1(bytes.toHex());
}

void BrowserBridgeServer::setToken(const QString &token) {
    const QString cleaned = token.trimmed();
    if (cleaned.isEmpty() || cleaned == m_token) {
        return;
    }
    m_token = cleaned;
    QSettings settings;
    settings.setValue(QStringLiteral("bridge/token"), m_token);
    emit tokenChanged();
}

QString BrowserBridgeServer::regenerateToken() {
    m_token = generateToken();
    QSettings settings;
    settings.setValue(QStringLiteral("bridge/token"), m_token);
    emit tokenChanged();
    return m_token;
}

bool BrowserBridgeServer::start(quint16 port) {
    if (m_server.isListening() && m_server.serverPort() == port) {
        return true;
    }
    stop();
    const bool ok = m_server.listen(QHostAddress::LocalHost, port);
    emit statusChanged();
    return ok;
}

void BrowserBridgeServer::stop() {
    if (m_server.isListening()) {
        m_server.close();
        emit statusChanged();
    }
}

bool BrowserBridgeServer::isAllowedDownloadUrl(const QString &rawUrl) {
    const QString trimmed = rawUrl.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 8192) {
        return false;
    }
    if (trimmed.startsWith(QStringLiteral("magnet:?"), Qt::CaseInsensitive)) {
        return true;
    }
    const QUrl parsed(trimmed, QUrl::StrictMode);
    if (!parsed.isValid() || parsed.host().isEmpty()) {
        return false;
    }
    const QString scheme = parsed.scheme().toLower();
    return scheme == QStringLiteral("http") ||
           scheme == QStringLiteral("https") ||
           scheme == QStringLiteral("ftp") ||
           scheme == QStringLiteral("ftps");
}

void BrowserBridgeServer::handleConnection(QTcpSocket *socket) {
    auto buffer = std::make_shared<QByteArray>();
    auto handled = std::make_shared<bool>(false);

    connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
    connect(socket, &QTcpSocket::readyRead, this, [this, socket, buffer, handled]() {
        if (*handled) {
            return;
        }
        buffer->append(socket->readAll());
        if (buffer->size() > 65536) {
            *handled = true;
            sendJsonResponse(socket, 413, "Payload Too Large", R"({"ok":false,"error":"payload too large"})");
            return;
        }

        const int headerEnd = buffer->indexOf("\r\n\r\n");
        if (headerEnd < 0) {
            return;
        }

        const QByteArray headerPart = buffer->left(headerEnd);
        int contentLength = 0;
        const QList<QByteArray> lines = headerPart.split('\n');
        for (int i = 1; i < lines.size(); ++i) {
            const QByteArray line = lines.at(i).trimmed();
            if (line.toLower().startsWith("content-length:")) {
                contentLength = line.mid(15).trimmed().toInt();
                break;
            }
        }
        if (contentLength < 0 || contentLength > 32768) {
            *handled = true;
            sendJsonResponse(socket, 413, "Payload Too Large", R"({"ok":false,"error":"invalid content-length"})");
            return;
        }
        if (buffer->size() < headerEnd + 4 + contentLength) {
            return;
        }

        *handled = true;
        processHttpRequest(socket, *buffer);
    });
}

void BrowserBridgeServer::processHttpRequest(QTcpSocket *socket, const QByteArray &rawRequest) {
    const int headerEnd = rawRequest.indexOf("\r\n\r\n");
    const QByteArray headerBlock = rawRequest.left(headerEnd);
    const QByteArray body = rawRequest.mid(headerEnd + 4);
    const QList<QByteArray> lines = headerBlock.split('\n');
    if (lines.isEmpty()) {
        sendJsonResponse(socket, 400, "Bad Request", R"({"ok":false,"error":"empty request"})");
        return;
    }

    const QList<QByteArray> requestLine = lines.first().trimmed().split(' ');
    if (requestLine.size() < 2) {
        sendJsonResponse(socket, 400, "Bad Request", R"({"ok":false,"error":"malformed request line"})");
        return;
    }

    const QByteArray method = requestLine.at(0).toUpper();
    const QByteArray path = requestLine.at(1);

    if (method == "OPTIONS") {
        sendJsonResponse(socket, 204, "No Content", "");
        return;
    }

    QByteArray providedToken;
    for (int i = 1; i < lines.size(); ++i) {
        const QByteArray line = lines.at(i).trimmed();
        const int colon = line.indexOf(':');
        if (colon <= 0) continue;
        const QByteArray key = line.left(colon).trimmed().toLower();
        const QByteArray val = line.mid(colon + 1).trimmed();
        if (key == "x-ariaflow-token") {
            providedToken = val;
        }
    }

    if (method == "GET" && path == "/health") {
        QJsonObject resp;
        resp.insert(QStringLiteral("ok"), true);
        resp.insert(QStringLiteral("app"), QStringLiteral("AriaFlow"));
        resp.insert(QStringLiteral("version"), QStringLiteral(ARIAFLOW_VERSION));
        resp.insert(QStringLiteral("activeNode"), m_activeNodeSummary);
        sendJsonResponse(socket, 200, "OK", QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    if (method == "POST" && path == "/api/add") {
        if (!constantTimeEquals(providedToken, m_token.toUtf8())) {
            sendJsonResponse(socket, 401, "Unauthorized", R"({"ok":false,"error":"invalid X-AriaFlow-Token"})");
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(body);
        if (!doc.isObject()) {
            sendJsonResponse(socket, 400, "Bad Request", R"({"ok":false,"error":"invalid json body"})");
            return;
        }
        const QJsonObject obj = doc.object();
        const QString url = obj.value(QStringLiteral("url")).toString().trimmed();
        if (!isAllowedDownloadUrl(url)) {
            sendJsonResponse(socket, 400, "Bad Request", R"({"ok":false,"error":"unsupported or invalid url"})");
            return;
        }
        const QString dir = obj.value(QStringLiteral("dir")).toString().trimmed();
        const int split = qBound(1, obj.value(QStringLiteral("split")).toInt(16), 32);
        const QString filenameHint = obj.value(QStringLiteral("filename")).toString().trimmed();

        emit downloadRequested(url, dir, split, filenameHint);

        QJsonObject resp;
        resp.insert(QStringLiteral("ok"), true);
        resp.insert(QStringLiteral("queued"), true);
        sendJsonResponse(socket, 200, "OK", QJsonDocument(resp).toJson(QJsonDocument::Compact));
        return;
    }

    sendJsonResponse(socket, 404, "Not Found", R"({"ok":false,"error":"not found"})");
}

void BrowserBridgeServer::sendJsonResponse(QTcpSocket *socket,
                                           int statusCode,
                                           const QByteArray &statusText,
                                           const QByteArray &jsonBody) {
    QByteArray out;
    out.append("HTTP/1.1 " + QByteArray::number(statusCode) + " " + statusText + "\r\n");
    out.append("Content-Type: application/json; charset=utf-8\r\n");
    out.append("Access-Control-Allow-Origin: *\r\n");
    out.append("Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n");
    out.append("Access-Control-Allow-Headers: Content-Type, X-AriaFlow-Token\r\n");
    out.append("Content-Length: " + QByteArray::number(jsonBody.size()) + "\r\n");
    out.append("Connection: close\r\n\r\n");
    out.append(jsonBody);
    socket->write(out);
    socket->disconnectFromHost();
}
