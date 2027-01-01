#include "Aria2RpcClient.h"

#include <QFileInfo>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>

Aria2RpcClient::Aria2RpcClient(QObject *parent)
    : QObject(parent) {}

void Aria2RpcClient::setEndpoint(const QUrl &url, const QString &secret) {
    m_endpoint = url;
    m_secret = secret;
    m_activeTasks.clear();
    m_waitingTasks.clear();
    m_stoppedTasks.clear();
    emitMergedTasks();
}

void Aria2RpcClient::refreshAll() {
    sendRequest(QStringLiteral("aria2.getGlobalStat"), {}, QStringLiteral("globalStat"));
    sendRequest(QStringLiteral("aria2.tellActive"), {}, QStringLiteral("active"));
    sendRequest(QStringLiteral("aria2.tellWaiting"), QJsonArray{0, 100}, QStringLiteral("waiting"));
    sendRequest(QStringLiteral("aria2.tellStopped"), QJsonArray{0, 100}, QStringLiteral("stopped"));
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
    const QString method = isStopped
        ? QStringLiteral("aria2.removeDownloadResult")
        : QStringLiteral("aria2.forceRemove");
    sendRequest(method, QJsonArray{gid}, QStringLiteral("remove"));
}

void Aria2RpcClient::pauseAll() {
    sendRequest(QStringLiteral("aria2.forcePauseAll"), {}, QStringLiteral("pauseAll"));
}

void Aria2RpcClient::unpauseAll() {
    sendRequest(QStringLiteral("aria2.unpauseAll"), {}, QStringLiteral("unpauseAll"));
}

void Aria2RpcClient::setGlobalProxy(const QString &proxyUrl) {
    QJsonObject options;
    const QString cleaned = proxyUrl.trimmed();
    options.insert(QStringLiteral("all-proxy"), QString());
    options.insert(QStringLiteral("http-proxy"), cleaned);
    options.insert(QStringLiteral("https-proxy"), cleaned);
    sendRequest(QStringLiteral("aria2.changeGlobalOption"), QJsonArray{options}, QStringLiteral("changeGlobalOption"));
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

void Aria2RpcClient::sendRequest(const QString &method, const QJsonArray &params, const QString &tag) {
    if (!m_endpoint.isValid() || m_endpoint.isEmpty()) {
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

    QNetworkReply *reply = m_nam.post(req, QJsonDocument(payload).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, tag]() {
        reply->deleteLater();

        if (reply->error() != QNetworkReply::NoError) {
            if (m_connected) {
                m_connected = false;
                emit connectionStateChanged(false, reply->errorString());
            } else if (tag == QStringLiteral("globalStat")) {
                emit connectionStateChanged(false, reply->errorString());
            }
            return;
        }

        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        const QJsonObject root = doc.object();
        if (root.contains(QStringLiteral("error"))) {
            const QString msg = root.value(QStringLiteral("error")).toObject().value(QStringLiteral("message")).toString();
            emit rpcError(msg);
            return;
        }

        if (!m_connected) {
            m_connected = true;
            emit connectionStateChanged(true, QStringLiteral("Connected"));
        }

        const QJsonValue result = root.value(QStringLiteral("result"));
        if (tag == QStringLiteral("globalStat")) {
            const QJsonObject obj = result.toObject();
            emit globalStatUpdated(
                obj.value(QStringLiteral("downloadSpeed")).toString().toLongLong(),
                obj.value(QStringLiteral("uploadSpeed")).toString().toLongLong(),
                obj.value(QStringLiteral("numActive")).toString().toInt(),
                obj.value(QStringLiteral("numWaiting")).toString().toInt(),
                obj.value(QStringLiteral("numStopped")).toString().toInt()
            );
        } else if (tag == QStringLiteral("active") || tag == QStringLiteral("waiting") || tag == QStringLiteral("stopped")) {
            QList<DownloadTask> parsed;
            const QJsonArray arr = result.toArray();
            parsed.reserve(arr.size());
            for (const QJsonValue &v : arr) {
                parsed.append(parseTask(v.toObject()));
            }
            if (tag == QStringLiteral("active")) {
                m_activeTasks = parsed;
            } else if (tag == QStringLiteral("waiting")) {
                m_waitingTasks = parsed;
            } else {
                m_stoppedTasks = parsed;
            }
            emitMergedTasks();
        } else {
            emit actionSucceeded(tag);
            refreshAll();
        }
    });
}

DownloadTask Aria2RpcClient::parseTask(const QJsonObject &obj) const {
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

    const QJsonObject bt = obj.value(QStringLiteral("bittorrent")).toObject();
    if (!bt.isEmpty()) {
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
                t.name = QUrl(t.uri).fileName();
            }
        }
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
    all.append(m_activeTasks);
    all.append(m_waitingTasks);
    all.append(m_stoppedTasks);
    emit tasksUpdated(all);
}
