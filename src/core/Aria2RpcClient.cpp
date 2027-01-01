#include "Aria2RpcClient.h"
#include "TorrentParser.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>

#ifndef ARIAFLOW_VERSION
#define ARIAFLOW_VERSION "0.2.0"
#endif

namespace {

QString base32ToHex(const QString &base32) {
    static const QString kAlphabet = QStringLiteral("ABCDEFGHIJKLMNOPQRSTUVWXYZ234567");
    QByteArray out;
    out.reserve(20);
    int buffer = 0;
    int bitsLeft = 0;
    for (const QChar ch : base32.toUpper()) {
        const int val = kAlphabet.indexOf(ch);
        if (val < 0) {
            return {};
        }
        buffer = (buffer << 5) | val;
        bitsLeft += 5;
        if (bitsLeft >= 8) {
            bitsLeft -= 8;
            out.append(static_cast<char>((buffer >> bitsLeft) & 0xFF));
        }
    }
    if (out.size() != 20) {
        return {};
    }
    return QString::fromLatin1(out.toHex()).toUpper();
}

} // namespace

Aria2RpcClient::Aria2RpcClient(QObject *parent)
    : QObject(parent) {
    m_nam.setProxy(QNetworkProxy::NoProxy);
    m_previewTimer.setInterval(800);
    connect(&m_previewTimer, &QTimer::timeout, this, [this]() {
        if (m_previewGid.isEmpty()) {
            m_previewTimer.stop();
            return;
        }
        ++m_previewTicks;
        if (m_previewTicks > 60) {
            cancelMagnetResolve();
            emit magnetMetadataFailed(QStringLiteral("解析磁力元数据超时（48 秒），请确认该资源有活跃做种者"));
            return;
        }
        sendRequest(QStringLiteral("aria2.tellStatus"),
                    QJsonArray{m_previewGid},
                    QStringLiteral("previewStatus"),
                    m_previewSessionId);
    });

#ifdef ARIAFLOW_HAS_WEBSOCKETS
    m_ws.setProxy(QNetworkProxy::NoProxy);
    m_wsReconnectTimer.setSingleShot(true);
    connect(&m_wsReconnectTimer, &QTimer::timeout, this, &Aria2RpcClient::connectWebSocket);

    connect(&m_ws, &QWebSocket::connected, this, [this]() {
        m_wsReconnectMs = 1500;
        if (!m_wsConnected) {
            m_wsConnected = true;
            emit webSocketStateChanged(true);
        }
    });

    connect(&m_ws, &QWebSocket::disconnected, this, [this]() {
        if (m_wsConnected) {
            m_wsConnected = false;
            emit webSocketStateChanged(false);
        }
        scheduleWebSocketReconnect();
    });

    connect(&m_ws, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (m_wsConnected) {
            m_wsConnected = false;
            emit webSocketStateChanged(false);
        }
        scheduleWebSocketReconnect();
    });

    connect(&m_ws, &QWebSocket::textMessageReceived, this, [this](const QString &message) {
        const QJsonDocument doc = QJsonDocument::fromJson(message.toUtf8());
        if (!doc.isObject()) {
            return;
        }
        QString gid;
        const QString event = parseNotificationEvent(doc.object(), gid);
        if (!event.isEmpty()) {
            emit taskNotificationReceived(event, gid);
            refreshAll();
        }
    });
#endif
}

Aria2RpcClient::~Aria2RpcClient() {
    disconnectWebSocket();
}

bool Aria2RpcClient::isWebSocketSupported() {
#ifdef ARIAFLOW_HAS_WEBSOCKETS
    return true;
#else
    return false;
#endif
}

QUrl Aria2RpcClient::deriveWebSocketUrl(const QUrl &httpEndpoint) {
    if (!httpEndpoint.isValid() || httpEndpoint.host().isEmpty()) {
        return {};
    }
    QUrl wsUrl = httpEndpoint;
    const QString scheme = wsUrl.scheme().toLower();
    if (scheme == QStringLiteral("https")) {
        wsUrl.setScheme(QStringLiteral("wss"));
    } else if (scheme == QStringLiteral("http")) {
        wsUrl.setScheme(QStringLiteral("ws"));
    } else if (scheme != QStringLiteral("ws") && scheme != QStringLiteral("wss")) {
        return {};
    }
    return wsUrl;
}

QString Aria2RpcClient::parseNotificationEvent(const QJsonObject &obj, QString &outGid) {
    outGid.clear();
    const QString method = obj.value(QStringLiteral("method")).toString().trimmed();
    if (!method.startsWith(QStringLiteral("aria2.on"))) {
        return {};
    }
    const QJsonArray params = obj.value(QStringLiteral("params")).toArray();
    if (!params.isEmpty() && params.first().isObject()) {
        outGid = params.first().toObject().value(QStringLiteral("gid")).toString().trimmed();
    }
    return method;
}

void Aria2RpcClient::disconnectWebSocket() {
#ifdef ARIAFLOW_HAS_WEBSOCKETS
    m_wsReconnectTimer.stop();
    if (m_ws.state() != QAbstractSocket::UnconnectedState) {
        m_ws.abort();
    }
    if (m_wsConnected) {
        m_wsConnected = false;
        emit webSocketStateChanged(false);
    }
#endif
}

void Aria2RpcClient::connectWebSocket() {
#ifdef ARIAFLOW_HAS_WEBSOCKETS
    if (!m_endpoint.isValid() || m_endpoint.isEmpty()) {
        return;
    }
    const QUrl wsUrl = deriveWebSocketUrl(m_endpoint);
    if (!wsUrl.isValid() || wsUrl.isEmpty()) {
        return;
    }
    if (m_ws.state() == QAbstractSocket::ConnectedState ||
        m_ws.state() == QAbstractSocket::ConnectingState) {
        return;
    }
    m_ws.open(wsUrl);
#endif
}

void Aria2RpcClient::scheduleWebSocketReconnect() {
#ifdef ARIAFLOW_HAS_WEBSOCKETS
    if (!m_endpoint.isValid() || m_endpoint.isEmpty()) {
        return;
    }
    if (!m_wsReconnectTimer.isActive()) {
        m_wsReconnectTimer.start(m_wsReconnectMs);
        m_wsReconnectMs = qMin(m_wsReconnectMs * 2, 30000);
    }
#endif
}

void Aria2RpcClient::setExternalNetworkProxy(const QNetworkProxy &proxy) {
    m_cacheNam.setProxy(proxy);
}

void Aria2RpcClient::setEndpoint(const QUrl &url, const QString &secret) {
    cancelMagnetResolve();
    disconnectWebSocket();
    ++m_endpointGeneration;
    m_endpoint = url;
    m_secret = secret;
    m_connected = false;
    m_refreshInFlight = false;
    m_activeTasks.clear();
    m_waitingTasks.clear();
    m_stoppedTasks.clear();
#ifdef ARIAFLOW_HAS_WEBSOCKETS
    m_wsReconnectMs = 1500;
#endif
    emit connectionStateChanged(false, QStringLiteral("正在连接 RPC..."));
    emitMergedTasks();
    if (m_endpoint.isValid() && !m_endpoint.isEmpty()) {
        connectWebSocket();
    }
}

QJsonObject Aria2RpcClient::buildMulticallEntry(const QString &method, const QJsonArray &params) const {
    QJsonArray fullParams;
    if (!m_secret.isEmpty()) {
        fullParams.append(QStringLiteral("token:") + m_secret);
    }
    for (const QJsonValue &v : params) {
        fullParams.append(v);
    }
    return QJsonObject{
        {QStringLiteral("methodName"), method},
        {QStringLiteral("params"), fullParams}
    };
}

void Aria2RpcClient::refreshAll() {
    if (m_refreshInFlight || !m_endpoint.isValid() || m_endpoint.isEmpty()) {
        return;
    }
    m_refreshInFlight = true;

    QJsonArray calls;
    calls.append(buildMulticallEntry(QStringLiteral("aria2.getGlobalStat"), {}));
    calls.append(buildMulticallEntry(QStringLiteral("aria2.tellActive"), {}));
    calls.append(buildMulticallEntry(QStringLiteral("aria2.tellWaiting"), QJsonArray{0, 100}));
    calls.append(buildMulticallEntry(QStringLiteral("aria2.tellStopped"), QJsonArray{0, 100}));

    // system.multicall does NOT take a top-level token; each sub-call includes its own token.
    const quint64 gen = m_endpointGeneration;
    QJsonObject payload;
    payload.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    payload.insert(QStringLiteral("id"), QString::number(m_reqCounter++));
    payload.insert(QStringLiteral("method"), QStringLiteral("system.multicall"));
    payload.insert(QStringLiteral("params"), QJsonArray{calls});

    QNetworkRequest req(m_endpoint);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(4000);

    QNetworkReply *reply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, gen]() {
        reply->deleteLater();
        if (gen != m_endpointGeneration) {
            return;
        }
        m_refreshInFlight = false;

        const QByteArray rawBody = reply->readAll();
        const QJsonDocument doc = QJsonDocument::fromJson(rawBody);
        const QJsonObject root = doc.isObject() ? doc.object() : QJsonObject{};

        if (root.contains(QStringLiteral("error"))) {
            const QString msg = root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
            if (msg.contains(QStringLiteral("Unauthorized"), Qt::CaseInsensitive)) {
                m_connected = false;
                emit connectionStateChanged(false, QStringLiteral("RPC 密钥认证失败（Unauthorized）"));
            } else {
                emit rpcError(msg);
            }
            return;
        }

        if (reply->error() != QNetworkReply::NoError || !root.contains(QStringLiteral("result"))) {
            m_connected = false;
            emit connectionStateChanged(false, reply->errorString().isEmpty() ? QStringLiteral("无效 RPC 响应") : reply->errorString());
            return;
        }

        const QJsonArray results = root.value(QStringLiteral("result")).toArray();
        if (results.size() < 4) {
            return;
        }

        if (results.at(0).isObject() && results.at(0).toObject().contains(QStringLiteral("code"))) {
            const QString subMsg = results.at(0).toObject().value(QStringLiteral("message")).toString();
            if (subMsg.contains(QStringLiteral("Unauthorized"), Qt::CaseInsensitive)) {
                m_connected = false;
                emit connectionStateChanged(false, QStringLiteral("RPC 密钥认证失败（Unauthorized）"));
                return;
            }
        }

        if (!m_connected) {
            m_connected = true;
            emit connectionStateChanged(true, QStringLiteral("Connected"));
            connectWebSocket();
        }

        if (results.at(0).isArray() && !results.at(0).toArray().isEmpty()) {
            const QJsonObject obj = results.at(0).toArray().first().toObject();
            emit globalStatUpdated(
                obj.value(QStringLiteral("downloadSpeed")).toString().toLongLong(),
                obj.value(QStringLiteral("uploadSpeed")).toString().toLongLong(),
                obj.value(QStringLiteral("numActive")).toString().toInt(),
                obj.value(QStringLiteral("numWaiting")).toString().toInt(),
                obj.value(QStringLiteral("numStopped")).toString().toInt()
            );
        }

        auto parseListResult = [](const QJsonValue &entry) {
            QList<DownloadTask> parsed;
            if (!entry.isArray() || entry.toArray().isEmpty()) {
                return parsed;
            }
            const QJsonArray arr = entry.toArray().first().toArray();
            parsed.reserve(arr.size());
            for (const QJsonValue &v : arr) {
                parsed.append(parseTaskJson(v.toObject()));
            }
            return parsed;
        };

        m_activeTasks = parseListResult(results.at(1));
        m_waitingTasks = parseListResult(results.at(2));
        m_stoppedTasks = parseListResult(results.at(3));
        emitMergedTasks();
    });
}

void Aria2RpcClient::addUri(const QString &uri, const QString &dir, int split) {
    if (uri.trimmed().isEmpty()) {
        return;
    }
    QJsonObject options;
    if (!dir.trimmed().isEmpty()) {
        options.insert(QStringLiteral("dir"), dir.trimmed());
    }
    if (split > 0) {
        options.insert(QStringLiteral("split"), QString::number(split));
        options.insert(QStringLiteral("max-connection-per-server"), QString::number(qMin(split, 16)));
    }
    QJsonArray params;
    params.append(QJsonArray{uri.trimmed()});
    params.append(options);
    sendRequest(QStringLiteral("aria2.addUri"), params, QStringLiteral("addUri"));
}

void Aria2RpcClient::pause(const QString &gid) {
    sendRequest(QStringLiteral("aria2.forcePause"), QJsonArray{gid}, QStringLiteral("pause"));
}

void Aria2RpcClient::unpause(const QString &gid) {
    sendRequest(QStringLiteral("aria2.unpause"), QJsonArray{gid}, QStringLiteral("unpause"));
}

void Aria2RpcClient::remove(const QString &gid, bool isStopped) {
    if (isStopped) {
        sendRequest(QStringLiteral("aria2.removeDownloadResult"), QJsonArray{gid}, QStringLiteral("remove"));
        return;
    }
    sendRequest(QStringLiteral("aria2.forceRemove"),
                QJsonArray{gid},
                QStringLiteral("remove"),
                0,
                [this, gid](bool ok, const QJsonValue &, const QString &) {
                    if (ok) {
                        sendRequest(QStringLiteral("aria2.removeDownloadResult"),
                                    QJsonArray{gid},
                                    QStringLiteral("removeResultCleanup"));
                    }
                });
}

void Aria2RpcClient::pauseAll() {
    sendRequest(QStringLiteral("aria2.forcePauseAll"), {}, QStringLiteral("pauseAll"));
}

void Aria2RpcClient::unpauseAll() {
    sendRequest(QStringLiteral("aria2.unpauseAll"), {}, QStringLiteral("unpauseAll"));
}

void Aria2RpcClient::shutdown() {
    disconnectWebSocket();
    if (!m_connected || !m_endpoint.isValid() || m_endpoint.isEmpty()) {
        return;
    }
    sendRequest(QStringLiteral("aria2.shutdown"), {}, QStringLiteral("shutdown"));
}

void Aria2RpcClient::setGlobalProxy(const QString &proxyUrl, const QString &noProxy) {
    QJsonObject options;
    const QString cleaned = proxyUrl.trimmed();
    options.insert(QStringLiteral("all-proxy"), QString());
    options.insert(QStringLiteral("http-proxy"), cleaned);
    options.insert(QStringLiteral("https-proxy"), cleaned);
    options.insert(QStringLiteral("ftp-proxy"), cleaned);
    options.insert(QStringLiteral("no-proxy"), noProxy.trimmed());
    sendRequest(QStringLiteral("aria2.changeGlobalOption"), QJsonArray{options}, QStringLiteral("changeGlobalOption"));
}

void Aria2RpcClient::setGlobalSpeedLimits(qint64 maxDownloadBytesPerSec, qint64 maxUploadBytesPerSec) {
    QJsonObject options;
    options.insert(QStringLiteral("max-overall-download-limit"),
                   QString::number(qMax<qint64>(0, maxDownloadBytesPerSec)));
    options.insert(QStringLiteral("max-overall-upload-limit"),
                   QString::number(qMax<qint64>(0, maxUploadBytesPerSec)));
    sendRequest(QStringLiteral("aria2.changeGlobalOption"), QJsonArray{options}, QStringLiteral("changeGlobalOption"));
}

void Aria2RpcClient::applyProxyToRunningTasks(const QString &proxyUrl, const QString &noProxy) {
    const QString cleaned = proxyUrl.trimmed();
    QJsonObject options;
    options.insert(QStringLiteral("all-proxy"), QString());
    options.insert(QStringLiteral("http-proxy"), cleaned);
    options.insert(QStringLiteral("https-proxy"), cleaned);
    options.insert(QStringLiteral("ftp-proxy"), cleaned);
    options.insert(QStringLiteral("no-proxy"), noProxy.trimmed());

    for (const DownloadTask &t : m_waitingTasks) {
        if (!t.gid.isEmpty() && t.protocol != QStringLiteral("BT")) {
            sendRequest(QStringLiteral("aria2.changeOption"), QJsonArray{t.gid, options}, QStringLiteral("changeTaskProxy"));
        }
    }

    const QList<DownloadTask> activeCopy = m_activeTasks;
    for (const DownloadTask &t : activeCopy) {
        if (t.gid.isEmpty() || t.protocol == QStringLiteral("BT") ||
            (!m_previewGid.isEmpty() && t.gid == m_previewGid)) {
            continue;
        }
        const QString gid = t.gid;
        sendRequest(QStringLiteral("aria2.forcePause"),
                    QJsonArray{gid},
                    QStringLiteral("proxyReconnect"),
                    0,
                    [this, gid, options](bool pausedOk, const QJsonValue &, const QString &) {
                        if (!pausedOk) {
                            return;
                        }
                        sendRequest(QStringLiteral("aria2.changeOption"),
                                    QJsonArray{gid, options},
                                    QStringLiteral("proxyReconnect"),
                                    0,
                                    [this, gid](bool, const QJsonValue &, const QString &) {
                                        sendRequest(QStringLiteral("aria2.unpause"),
                                                    QJsonArray{gid},
                                                    QStringLiteral("changeTaskProxy"));
                                    });
                    });
    }
}

void Aria2RpcClient::setBtTrackers(const QString &trackers) {
    if (trackers.trimmed().isEmpty()) {
        return;
    }
    QJsonObject options;
    options.insert(QStringLiteral("bt-tracker"), trackers.trimmed());
    sendRequest(QStringLiteral("aria2.changeGlobalOption"), QJsonArray{options}, QStringLiteral("updateTrackers"));
}

void Aria2RpcClient::selectFiles(const QString &gid, const QList<int> &fileIndices) {
    if (gid.trimmed().isEmpty() || fileIndices.isEmpty()) {
        return;
    }
    QStringList indexStrings;
    indexStrings.reserve(fileIndices.size());
    for (int idx : fileIndices) {
        if (idx > 0) {
            indexStrings.append(QString::number(idx));
        }
    }
    if (indexStrings.isEmpty()) {
        return;
    }
    QJsonObject options;
    options.insert(QStringLiteral("select-file"), indexStrings.join(QLatin1Char(',')));
    sendRequest(QStringLiteral("aria2.changeOption"), QJsonArray{gid, options}, QStringLiteral("selectFiles"));
}

void Aria2RpcClient::addTorrent(const QByteArray &torrentBytes, const QString &dir, const QList<int> &fileIndices) {
    if (torrentBytes.isEmpty()) {
        return;
    }
    QJsonObject options;
    if (!dir.trimmed().isEmpty()) {
        options.insert(QStringLiteral("dir"), dir.trimmed());
    }
    if (!fileIndices.isEmpty()) {
        QStringList indexStrings;
        indexStrings.reserve(fileIndices.size());
        for (int idx : fileIndices) {
            if (idx > 0) {
                indexStrings.append(QString::number(idx));
            }
        }
        if (!indexStrings.isEmpty()) {
            options.insert(QStringLiteral("select-file"), indexStrings.join(QLatin1Char(',')));
        }
    }
    QJsonArray params;
    params.append(QString::fromLatin1(torrentBytes.toBase64()));
    params.append(QJsonArray{});
    params.append(options);
    sendRequest(QStringLiteral("aria2.addTorrent"), params, QStringLiteral("addTorrent"));
}

QString Aria2RpcClient::extractMagnetInfoHash(const QString &magnetUri) {
    static const QRegularExpression reHex(
        QStringLiteral("xt=urn:btih:([0-9a-fA-F]{40})(?![0-9a-fA-F])"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch mHex = reHex.match(magnetUri);
    if (mHex.hasMatch()) {
        return mHex.captured(1).toUpper();
    }

    static const QRegularExpression reB32(
        QStringLiteral("xt=urn:btih:([A-Za-z2-7]{32})(?![A-Za-z2-7])"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch mB32 = reB32.match(magnetUri);
    if (mB32.hasMatch()) {
        return base32ToHex(mB32.captured(1));
    }
    return {};
}

void Aria2RpcClient::resolveMagnetMetadata(const QString &magnetUri, const QString &metaDir, bool allowAria2Fallback) {
    cancelMagnetResolve();
    const QString trimmed = magnetUri.trimmed();
    if (trimmed.isEmpty()) {
        return;
    }
    ++m_previewSessionId;
    const QString infoHash = extractMagnetInfoHash(trimmed);
    if (!infoHash.isEmpty()) {
        tryFetchTorrentCache(infoHash, trimmed, metaDir, allowAria2Fallback);
    } else if (allowAria2Fallback && m_connected) {
        startAria2MagnetResolve(trimmed, metaDir);
    } else {
        emit magnetMetadataFailed(QStringLiteral("无法从磁力链解析 BTIH，且本机 aria2 未连接"));
    }
}

void Aria2RpcClient::tryFetchTorrentCache(const QString &infoHashUpper,
                                          const QString &magnetUri,
                                          const QString &metaDir,
                                          bool allowAria2Fallback) {
    const quint64 session = m_previewSessionId;
    QNetworkRequest req{QUrl(QStringLiteral("https://itorrents.org/torrent/%1.torrent").arg(infoHashUpper))};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("AriaFlow/") + QStringLiteral(ARIAFLOW_VERSION));
    req.setTransferTimeout(6000);

    QNetworkReply *reply = m_cacheNam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, session, infoHashUpper, magnetUri, metaDir, allowAria2Fallback]() {
        reply->deleteLater();
        if (session != m_previewSessionId) {
            return;
        }
        if (reply->error() == QNetworkReply::NoError) {
            const QByteArray bytes = reply->readAll();
            const ParsedTorrent parsed = TorrentParser::parseBytes(bytes);
            if (parsed.valid && parsed.infoHashV1.compare(infoHashUpper, Qt::CaseInsensitive) == 0) {
                emit magnetMetadataReady(bytes);
                return;
            }
        }
        if (allowAria2Fallback && m_connected) {
            startAria2MagnetResolve(magnetUri, metaDir);
        } else {
            emit magnetMetadataFailed(QStringLiteral("未命中种子缓存且未连接本机 aria2，可直接点击“直接下载全部”"));
        }
    });
}

void Aria2RpcClient::startAria2MagnetResolve(const QString &magnetUri, const QString &metaDir) {
    QDir().mkpath(metaDir);
    m_previewMetaDir = metaDir;
    m_previewTicks = 0;

    QJsonObject options;
    options.insert(QStringLiteral("dir"), metaDir);
    options.insert(QStringLiteral("bt-metadata-only"), QStringLiteral("true"));
    options.insert(QStringLiteral("bt-save-metadata"), QStringLiteral("true"));

    QJsonArray params;
    params.append(QJsonArray{magnetUri});
    params.append(options);
    sendRequest(QStringLiteral("aria2.addUri"), params, QStringLiteral("previewAddUri"), m_previewSessionId);
}

void Aria2RpcClient::cancelMagnetResolve() {
    ++m_previewSessionId;
    m_previewTimer.stop();
    if (!m_previewGid.isEmpty()) {
        const QString gid = m_previewGid;
        m_previewGid.clear();
        sendRequest(QStringLiteral("aria2.forceRemove"), QJsonArray{gid}, QStringLiteral("previewCleanup"));
        sendRequest(QStringLiteral("aria2.removeDownloadResult"), QJsonArray{gid}, QStringLiteral("previewCleanup"));
    }
}

void Aria2RpcClient::sendRequest(const QString &method,
                                 const QJsonArray &params,
                                 const QString &tag,
                                 quint64 expectedPreviewSession,
                                 ReplyCallback callback) {
    if (!m_endpoint.isValid() || m_endpoint.isEmpty()) {
        if (callback) {
            callback(false, QJsonValue(), QStringLiteral("Invalid endpoint"));
        }
        return;
    }

    QJsonArray finalParams;
    if (!m_secret.isEmpty()) {
        finalParams.append(QStringLiteral("token:") + m_secret);
    }
    for (const QJsonValue &v : params) {
        finalParams.append(v);
    }

    QJsonObject payload;
    payload.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
    payload.insert(QStringLiteral("id"), QString::number(m_reqCounter++));
    payload.insert(QStringLiteral("method"), method);
    payload.insert(QStringLiteral("params"), finalParams);

    QNetworkRequest req(m_endpoint);
    req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    req.setTransferTimeout(4000);

    const quint64 gen = m_endpointGeneration;
    QNetworkReply *reply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, tag, gen, expectedPreviewSession, callback = std::move(callback)]() {
        reply->deleteLater();
        if (gen != m_endpointGeneration) {
            return;
        }

        const QByteArray rawBody = reply->readAll();
        const QJsonDocument doc = QJsonDocument::fromJson(rawBody);
        const QJsonObject root = doc.isObject() ? doc.object() : QJsonObject{};

        if (root.contains(QStringLiteral("error"))) {
            const QString msg = root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
            if (callback) {
                callback(false, QJsonValue(), msg);
            }
            if (msg.contains(QStringLiteral("Unauthorized"), Qt::CaseInsensitive)) {
                m_connected = false;
                emit connectionStateChanged(false, QStringLiteral("RPC 密钥认证失败（Unauthorized）"));
            } else if (tag != QStringLiteral("previewCleanup") &&
                       tag != QStringLiteral("removeResultCleanup") &&
                       tag != QStringLiteral("proxyReconnect") &&
                       tag != QStringLiteral("shutdown")) {
                emit rpcError(msg);
            }
            return;
        }

        if (reply->error() != QNetworkReply::NoError) {
            if (callback) {
                callback(false, QJsonValue(), reply->errorString());
            }
            if (tag == QStringLiteral("previewAddUri") && expectedPreviewSession == m_previewSessionId) {
                emit magnetMetadataFailed(QStringLiteral("提交磁力解析失败：") + reply->errorString());
            } else if (m_connected && tag != QStringLiteral("shutdown")) {
                m_connected = false;
                emit connectionStateChanged(false, reply->errorString());
            }
            return;
        }

        if (!m_connected && tag != QStringLiteral("shutdown")) {
            m_connected = true;
            emit connectionStateChanged(true, QStringLiteral("Connected"));
            connectWebSocket();
        }

        const QJsonValue result = root.value(QStringLiteral("result"));
        if (callback) {
            callback(true, result, QString());
        }

        if (tag == QStringLiteral("previewCleanup") ||
            tag == QStringLiteral("removeResultCleanup") ||
            tag == QStringLiteral("proxyReconnect") ||
            tag == QStringLiteral("shutdown") ||
            tag == QStringLiteral("changeGlobalOption") ||
            tag == QStringLiteral("updateTrackers")) {
            return;
        }

        if (tag == QStringLiteral("previewAddUri")) {
            const QString gid = result.toString();
            if (expectedPreviewSession != m_previewSessionId) {
                if (!gid.isEmpty()) {
                    sendRequest(QStringLiteral("aria2.forceRemove"), QJsonArray{gid}, QStringLiteral("previewCleanup"));
                    sendRequest(QStringLiteral("aria2.removeDownloadResult"), QJsonArray{gid}, QStringLiteral("previewCleanup"));
                }
                return;
            }
            m_previewGid = gid;
            if (!m_previewGid.isEmpty()) {
                m_previewTimer.start();
            } else {
                emit magnetMetadataFailed(QStringLiteral("提交磁力解析失败"));
            }
            return;
        }

        if (tag == QStringLiteral("previewStatus")) {
            if (expectedPreviewSession != m_previewSessionId) {
                return;
            }
            const QJsonObject obj = result.toObject();
            const QString st = obj.value(QStringLiteral("status")).toString();
            if (st == QStringLiteral("complete")) {
                const QString infoHash = obj.value(QStringLiteral("infoHash")).toString();
                const QString gid = m_previewGid;
                m_previewTimer.stop();
                m_previewGid.clear();
                sendRequest(QStringLiteral("aria2.removeDownloadResult"), QJsonArray{gid}, QStringLiteral("previewCleanup"));

                QString torrentPath = m_previewMetaDir + QLatin1Char('/') + infoHash.toLower() + QStringLiteral(".torrent");
                if (!QFileInfo::exists(torrentPath)) {
                    torrentPath = m_previewMetaDir + QLatin1Char('/') + infoHash.toUpper() + QStringLiteral(".torrent");
                }
                QFile f(torrentPath);
                if (f.open(QIODevice::ReadOnly)) {
                    const QByteArray bytes = f.readAll();
                    f.close();
                    QFile::remove(torrentPath);
                    emit magnetMetadataReady(bytes);
                } else {
                    emit magnetMetadataFailed(QStringLiteral("元数据已拉取，但未找到本地 .torrent 文件（远程节点暂不支持本地读取元数据文件）"));
                }
            } else if (st == QStringLiteral("error") || st == QStringLiteral("removed")) {
                const QString errMsg = obj.value(QStringLiteral("errorMessage")).toString();
                cancelMagnetResolve();
                emit magnetMetadataFailed(errMsg.isEmpty() ? QStringLiteral("磁力解析失败") : errMsg);
            }
            return;
        }

        emit actionSucceeded(tag);
        refreshAll();
    });
}

DownloadTask Aria2RpcClient::parseTaskJson(const QJsonObject &obj) {
    DownloadTask t;
    t.gid = obj.value(QStringLiteral("gid")).toString();
    t.status = obj.value(QStringLiteral("status")).toString();
    t.totalLength = obj.value(QStringLiteral("totalLength")).toString().toLongLong();
    t.completedLength = obj.value(QStringLiteral("completedLength")).toString().toLongLong();
    t.downloadSpeed = obj.value(QStringLiteral("downloadSpeed")).toString().toLongLong();
    t.uploadSpeed = obj.value(QStringLiteral("uploadSpeed")).toString().toLongLong();
    t.connections = obj.value(QStringLiteral("connections")).toString().toInt();
    t.dir = obj.value(QStringLiteral("dir")).toString();
    t.bitfield = obj.value(QStringLiteral("bitfield")).toString();
    t.numPieces = obj.value(QStringLiteral("numPieces")).toString().toInt();
    t.errorMessage = obj.value(QStringLiteral("errorMessage")).toString();

    const QString infoHash = obj.value(QStringLiteral("infoHash")).toString();
    const QJsonObject bt = obj.value(QStringLiteral("bittorrent")).toObject();
    if (!bt.isEmpty() || !infoHash.isEmpty()) {
        t.protocol = QStringLiteral("BT");
        const QString btName = bt.value(QStringLiteral("info")).toObject().value(QStringLiteral("name")).toString();
        if (!btName.isEmpty()) {
            t.name = btName;
        }
    }

    const QJsonArray files = obj.value(QStringLiteral("files")).toArray();
    t.files.reserve(files.size());
    for (const QJsonValue &fv : files) {
        const QJsonObject fObj = fv.toObject();
        TaskFile tf;
        tf.index = fObj.value(QStringLiteral("index")).toString().toInt();
        tf.path = fObj.value(QStringLiteral("path")).toString();
        tf.length = fObj.value(QStringLiteral("length")).toString().toLongLong();
        tf.completedLength = fObj.value(QStringLiteral("completedLength")).toString().toLongLong();
        tf.selected = (fObj.value(QStringLiteral("selected")).toString() != QStringLiteral("false"));
        if (!tf.path.isEmpty()) {
            tf.name = QFileInfo(tf.path).fileName();
            if (tf.name.isEmpty()) {
                tf.name = tf.path;
            }
        } else {
            tf.name = QStringLiteral("File #%1").arg(tf.index);
        }
        t.files.append(tf);
    }

    if (!files.isEmpty()) {
        const QJsonObject firstFile = files.first().toObject();
        const QString path = firstFile.value(QStringLiteral("path")).toString();
        if (t.name.isEmpty() && !path.isEmpty()) {
            t.name = QFileInfo(path).fileName();
        }
        const QJsonArray uris = firstFile.value(QStringLiteral("uris")).toArray();
        if (!uris.isEmpty()) {
            t.uri = uris.first().toObject().value(QStringLiteral("uri")).toString();
            if (t.protocol.isEmpty()) {
                if (t.uri.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)) {
                    t.protocol = QStringLiteral("HTTPS");
                } else if (t.uri.startsWith(QStringLiteral("ftp://"), Qt::CaseInsensitive)) {
                    t.protocol = QStringLiteral("FTP");
                } else {
                    t.protocol = QStringLiteral("HTTP");
                }
            }
            if (t.name.isEmpty()) {
                t.name = QUrl(t.uri).fileName(QUrl::FullyDecoded);
            }
        }
    }

    if (t.uri.isEmpty() && !infoHash.isEmpty()) {
        t.uri = QStringLiteral("magnet:?xt=urn:btih:") + infoHash;
    }

    if (t.protocol.isEmpty()) {
        t.protocol = QStringLiteral("HTTP");
    }
    if (t.name.isEmpty()) {
        t.name = QStringLiteral("Task-") + t.gid.left(8);
    }

    return t;
}

void Aria2RpcClient::emitMergedTasks() {
    QList<DownloadTask> all;
    all.reserve(m_activeTasks.size() + m_waitingTasks.size() + m_stoppedTasks.size());
    auto appendFiltered = [&](const QList<DownloadTask> &src) {
        for (const DownloadTask &t : src) {
            if (!m_previewGid.isEmpty() && t.gid == m_previewGid) {
                continue;
            }
            all.append(t);
        }
    };
    appendFiltered(m_activeTasks);
    appendFiltered(m_waitingTasks);
    appendFiltered(m_stoppedTasks);
    emit tasksUpdated(all);
}
