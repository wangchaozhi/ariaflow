#include "NativeHttpEngine.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>
#include <algorithm>

#ifndef ARIAFLOW_VERSION
#define ARIAFLOW_VERSION "0.2.0"
#endif

NativeHttpEngine::NativeHttpEngine(QObject *parent, const QString &stateDirOverride)
    : QObject(parent), m_stateDirOverride(stateDirOverride.trimmed()) {
    m_throttleTimer.setInterval(100);
    connect(&m_throttleTimer, &QTimer::timeout, this, &NativeHttpEngine::onThrottleTick);
}

NativeHttpEngine::~NativeHttpEngine() {
    m_throttleTimer.stop();
    for (auto &ptr : m_items) {
        if (ptr && ptr->reply) {
            ptr->userPausing = true;
            ptr->reply->disconnect(this);
            ptr->reply->abort();
            ptr->reply->deleteLater();
            ptr->reply = nullptr;
        }
        if (ptr && ptr->file && ptr->file->isOpen()) {
            ptr->file->flush();
            ptr->file->close();
        }
        if (ptr && ptr->status == QStringLiteral("active")) {
            ptr->status = QStringLiteral("paused");
            ptr->downloadSpeed = 0;
        }
    }
    saveState();
}

QString NativeHttpEngine::sanitizeFileName(const QString &rawName) {
    QString name = rawName.trimmed();
    // Strip any directory components
    name.replace(QLatin1Char('\\'), QLatin1Char('/'));
    if (name.contains(QLatin1Char('/'))) {
        name = name.section(QLatin1Char('/'), -1);
    }
    // Remove control chars and Windows/POSIX forbidden filename characters
    static const QRegularExpression reBad(QStringLiteral("[\\x00-\\x1F<>:\"/\\\\|?*]"));
    name.remove(reBad);
    name = name.trimmed();
    while (name.startsWith(QLatin1Char('.'))) {
        name.remove(0, 1);
    }
    if (name.isEmpty() || name == QStringLiteral(".") || name == QStringLiteral("..")) {
        return {};
    }
    if (name.size() > 180) {
        const QFileInfo fi(name);
        const QString ext = fi.completeSuffix();
        if (!ext.isEmpty() && ext.size() <= 16) {
            name = fi.baseName().left(160) + QLatin1Char('.') + ext;
        } else {
            name = name.left(180);
        }
    }
    return name;
}

QString NativeHttpEngine::extractFileNameFromHeader(const QString &contentDisposition) {
    if (contentDisposition.trimmed().isEmpty()) {
        return {};
    }
    // RFC 5987: filename*=UTF-8''percent-encoded
    static const QRegularExpression reStar(
        QStringLiteral("filename\\*\\s*=\\s*(?:UTF-8|utf-8)?'[^']*'([^;]+)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch mStar = reStar.match(contentDisposition);
    if (mStar.hasMatch()) {
        const QString decoded = QUrl::fromPercentEncoding(mStar.captured(1).trimmed().toUtf8());
        const QString safe = sanitizeFileName(decoded);
        if (!safe.isEmpty()) {
            return safe;
        }
    }

    // Quoted: filename="example.zip"
    static const QRegularExpression reQuoted(
        QStringLiteral("filename\\s*=\\s*\"([^\"]+)\""),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch mQuoted = reQuoted.match(contentDisposition);
    if (mQuoted.hasMatch()) {
        const QString safe = sanitizeFileName(mQuoted.captured(1));
        if (!safe.isEmpty()) {
            return safe;
        }
    }

    // Unquoted: filename=example.zip
    static const QRegularExpression rePlain(
        QStringLiteral("filename\\s*=\\s*([^;\\s]+)"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch mPlain = rePlain.match(contentDisposition);
    if (mPlain.hasMatch()) {
        const QString safe = sanitizeFileName(mPlain.captured(1));
        if (!safe.isEmpty()) {
            return safe;
        }
    }
    return {};
}

QString NativeHttpEngine::initialFileNameFromUrl(const QUrl &url, const QString &gid) {
    QString candidate = sanitizeFileName(url.fileName(QUrl::FullyDecoded));
    if (!candidate.isEmpty()) {
        return candidate;
    }
    return QStringLiteral("download-") + gid.mid(5, 8) + QStringLiteral(".bin");
}

QString NativeHttpEngine::uniqueFinalPath(const QString &dir, const QString &fileName) {
    const QString basePath = QDir(dir).filePath(fileName);
    if (!QFileInfo::exists(basePath)) {
        return basePath;
    }
    const QFileInfo fi(fileName);
    const QString stem = fi.completeBaseName().isEmpty() ? fileName : fi.completeBaseName();
    const QString ext = fi.suffix();
    for (int i = 1; i <= 999; ++i) {
        const QString numbered = ext.isEmpty()
            ? QStringLiteral("%1 (%2)").arg(stem).arg(i)
            : QStringLiteral("%1 (%2).%3").arg(stem).arg(i).arg(ext);
        const QString cand = QDir(dir).filePath(numbered);
        if (!QFileInfo::exists(cand)) {
            return cand;
        }
    }
    return QDir(dir).filePath(QUuid::createUuid().toString(QUuid::Id128).left(8) + QLatin1Char('_') + fileName);
}

QString NativeHttpEngine::stateFilePath() const {
    QString dir = m_stateDirOverride;
    if (dir.isEmpty()) {
        dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (dir.isEmpty()) {
            dir = QDir::homePath() + QStringLiteral("/.ariaflow");
        }
    }
    QDir().mkpath(dir);
    return dir + QStringLiteral("/native_http_tasks.json");
}

void NativeHttpEngine::setProxy(const QNetworkProxy &proxy) {
    m_nam.setProxy(proxy);
}

void NativeHttpEngine::setDownloadSpeedLimit(qint64 bytesPerSec) {
    m_speedLimitBytesPerSec = qMax<qint64>(0, bytesPerSec);
    updateReadBufferLimits();
    if (m_speedLimitBytesPerSec > 0 && activeCount() > 0) {
        if (!m_throttleTimer.isActive()) {
            m_throttleTimer.start();
        }
    } else if (m_speedLimitBytesPerSec <= 0) {
        m_throttleTimer.stop();
        // Flush any buffered bytes immediately when limit is lifted
        for (auto &ptr : m_items) {
            if (ptr && ptr->reply && ptr->status == QStringLiteral("active")) {
                drainItemReply(*ptr, 0);
            }
        }
    }
}

NativeHttpEngine::Item *NativeHttpEngine::findItem(const QString &gid) {
    for (auto &ptr : m_items) {
        if (ptr && ptr->gid == gid) {
            return ptr.get();
        }
    }
    return nullptr;
}

const NativeHttpEngine::Item *NativeHttpEngine::findItem(const QString &gid) const {
    for (const auto &ptr : m_items) {
        if (ptr && ptr->gid == gid) {
            return ptr.get();
        }
    }
    return nullptr;
}

int NativeHttpEngine::activeCount() const {
    int count = 0;
    for (const auto &ptr : m_items) {
        if (ptr && ptr->status == QStringLiteral("active")) {
            ++count;
        }
    }
    return count;
}

QString NativeHttpEngine::addUri(const QString &uri, const QString &saveDir) {
    const QString trimmed = uri.trimmed();
    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return {};
    }
    const QString scheme = url.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https")) {
        return {};
    }

    QString targetDir = saveDir.trimmed();
    if (targetDir.isEmpty()) {
        targetDir = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        if (targetDir.isEmpty()) {
            targetDir = QDir::tempPath();
        }
    }
    QDir().mkpath(targetDir);

    auto item = std::make_unique<Item>();
    item->gid = QStringLiteral("http:") + QUuid::createUuid().toString(QUuid::Id128).left(12);
    item->uri = url.toString();
    item->dir = targetDir;
    item->protocol = (scheme == QStringLiteral("https")) ? QStringLiteral("HTTPS") : QStringLiteral("HTTP");
    item->name = initialFileNameFromUrl(url, item->gid);
    item->partPath = QDir(targetDir).filePath(item->name + QLatin1Char('.') + item->gid.mid(5, 6) + QStringLiteral(".ariaflow.part"));
    item->finalPath = QDir(targetDir).filePath(item->name);
    item->status = QStringLiteral("active");

    const QString gid = item->gid;
    Item *rawPtr = item.get();
    m_items.push_back(std::move(item));
    startItem(*rawPtr);
    saveState();
    emit tasksChanged();
    return gid;
}

void NativeHttpEngine::startItem(Item &item) {
    if (item.reply) {
        item.userPausing = true;
        item.reply->disconnect(this);
        item.reply->abort();
        item.reply->deleteLater();
        item.reply = nullptr;
    }
    if (item.file && item.file->isOpen()) {
        item.file->flush();
        item.file->close();
    }

    QDir().mkpath(item.dir);
    item.headerProcessed = false;
    item.userPausing = false;
    item.userRemoving = false;
    item.errorMessage.clear();
    item.status = QStringLiteral("active");
    item.windowBytes = 0;
    item.downloadSpeed = 0;
    item.speedTimer.restart();

    item.resumeOffset = 0;
    const QFileInfo partInfo(item.partPath);
    if (partInfo.exists() && partInfo.size() > 0) {
        item.resumeOffset = partInfo.size();
        item.completedLength = item.resumeOffset;
    } else {
        item.completedLength = 0;
    }

    QNetworkRequest req{QUrl(item.uri)};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setHeader(QNetworkRequest::UserAgentHeader,
                  QStringLiteral("AriaFlow/%1").arg(QStringLiteral(ARIAFLOW_VERSION)));
    req.setTransferTimeout(30000);
    if (item.resumeOffset > 0) {
        req.setRawHeader("Range", QByteArray("bytes=") + QByteArray::number(item.resumeOffset) + "-");
    }

    QNetworkReply *reply = m_nam.get(req);
    item.reply = reply;
    updateReadBufferLimits();
    if (m_speedLimitBytesPerSec > 0 && !m_throttleTimer.isActive()) {
        m_throttleTimer.start();
    }

    const QString gid = item.gid;

    connect(reply, &QNetworkReply::metaDataChanged, this, [this, gid, reply]() {
        Item *it = findItem(gid);
        if (!it || it->reply != reply || it->userPausing || it->userRemoving) {
            return;
        }
        ensureHeaderProcessed(*it);
    });

    connect(reply, &QNetworkReply::readyRead, this, [this, gid, reply]() {
        Item *it = findItem(gid);
        if (!it || it->reply != reply || it->userPausing || it->userRemoving) {
            return;
        }
        if (m_speedLimitBytesPerSec <= 0) {
            drainItemReply(*it, 0);
        }
    });

    connect(reply, &QNetworkReply::finished, this, [this, gid, reply]() {
        reply->deleteLater();
        Item *it = findItem(gid);
        if (!it || it->reply != reply) {
            return;
        }
        it->reply = nullptr;

        if (it->userRemoving) {
            return;
        }

        if (it->userPausing) {
            if (it->file && it->file->isOpen()) {
                it->file->flush();
                it->file->close();
            }
            it->status = QStringLiteral("paused");
            it->downloadSpeed = 0;
            updateReadBufferLimits();
            saveState();
            emit tasksChanged();
            return;
        }

        const int httpStatus = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();

        // Drain any remaining bytes on clean completion (important when throttled on small files)
        if (reply->error() == QNetworkReply::NoError && (httpStatus == 0 || httpStatus < 400)) {
            if (!it->headerProcessed) {
                ensureHeaderProcessed(*it);
            }
            if (it->file && it->file->isOpen()) {
                const QByteArray rem = reply->readAll();
                if (!rem.isEmpty()) {
                    const qint64 written = it->file->write(rem);
                    if (written > 0) {
                        it->completedLength += written;
                    }
                }
                it->file->flush();
                it->file->close();
            }

            // Finalize part file -> unique target file
            const QString targetPath = uniqueFinalPath(it->dir, it->name);
            bool moved = QFile::rename(it->partPath, targetPath);
            if (!moved && QFileInfo::exists(it->partPath)) {
                if (QFile::copy(it->partPath, targetPath)) {
                    QFile::remove(it->partPath);
                    moved = true;
                }
            }

            if (moved) {
                it->finalPath = targetPath;
                it->name = QFileInfo(targetPath).fileName();
                it->totalLength = qMax(it->totalLength, it->completedLength);
                it->status = QStringLiteral("complete");
                it->downloadSpeed = 0;
                it->errorMessage.clear();
                updateReadBufferLimits();
                saveState();
                emit taskCompleted(it->gid, it->name);
                emit tasksChanged();
            } else {
                it->status = QStringLiteral("error");
                it->downloadSpeed = 0;
                it->errorMessage = QStringLiteral("写入目标文件失败，请检查目录存储权限");
                updateReadBufferLimits();
                saveState();
                emit taskError(it->gid, it->errorMessage);
                emit tasksChanged();
            }
            return;
        }

        // HTTP 416 Range Not Satisfiable: partial file might already be stale/oversized -> clear & report
        if (httpStatus == 416 && it->resumeOffset > 0) {
            if (it->file && it->file->isOpen()) {
                it->file->close();
            }
            QFile::remove(it->partPath);
            it->resumeOffset = 0;
            it->completedLength = 0;
            startItem(*it);
            return;
        }

        if (it->file && it->file->isOpen()) {
            it->file->flush();
            it->file->close();
        }
        it->status = QStringLiteral("error");
        it->downloadSpeed = 0;
        it->errorMessage = reply->errorString().isEmpty()
            ? QStringLiteral("HTTP 下载失败（状态码 %1）").arg(httpStatus)
            : reply->errorString();
        updateReadBufferLimits();
        saveState();
        emit taskError(it->gid, it->errorMessage);
        emit tasksChanged();
    });
}

bool NativeHttpEngine::ensureHeaderProcessed(Item &item) {
    if (item.headerProcessed || !item.reply) {
        return item.headerProcessed;
    }

    const int httpStatus = item.reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    // Wait until redirects settle (3xx responses)
    if (httpStatus >= 300 && httpStatus < 400) {
        return false;
    }
    if (httpStatus >= 400) {
        item.headerProcessed = true;
        return false;
    }

    item.headerProcessed = true;

    // Extract Content-Disposition filename when starting fresh (resumeOffset == 0)
    if (item.resumeOffset == 0) {
        const QString cd = QString::fromUtf8(item.reply->rawHeader("Content-Disposition"));
        const QString headerName = extractFileNameFromHeader(cd);
        if (!headerName.isEmpty()) {
            item.name = headerName;
            item.finalPath = QDir(item.dir).filePath(item.name);
            item.partPath = QDir(item.dir).filePath(item.name + QLatin1Char('.') + item.gid.mid(5, 6) + QStringLiteral(".ariaflow.part"));
        } else {
            // Also check final redirected URL filename if original URL had none
            const QString finalUrlName = sanitizeFileName(item.reply->url().fileName(QUrl::FullyDecoded));
            if (!finalUrlName.isEmpty() && item.name.startsWith(QStringLiteral("download-"))) {
                item.name = finalUrlName;
                item.finalPath = QDir(item.dir).filePath(item.name);
                item.partPath = QDir(item.dir).filePath(item.name + QLatin1Char('.') + item.gid.mid(5, 6) + QStringLiteral(".ariaflow.part"));
            }
        }
    }

    const qint64 contentLen = item.reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
    const bool isPartial = (httpStatus == 206 && item.resumeOffset > 0);

    if (isPartial) {
        const QString contentRange = QString::fromLatin1(item.reply->rawHeader("Content-Range"));
        static const QRegularExpression reTotal(QStringLiteral("/(\\d+)\\s*$"));
        const QRegularExpressionMatch m = reTotal.match(contentRange);
        if (m.hasMatch()) {
            item.totalLength = m.captured(1).toLongLong();
        } else if (contentLen > 0) {
            item.totalLength = item.resumeOffset + contentLen;
        }
        item.completedLength = item.resumeOffset;
    } else {
        item.resumeOffset = 0;
        item.completedLength = 0;
        if (contentLen > 0) {
            item.totalLength = contentLen;
        }
    }

    item.file = std::make_unique<QFile>(item.partPath);
    const QIODevice::OpenMode mode = isPartial
        ? (QIODevice::WriteOnly | QIODevice::Append)
        : (QIODevice::WriteOnly | QIODevice::Truncate);
    if (!item.file->open(mode)) {
        item.errorMessage = QStringLiteral("无法写入本地文件：") + item.file->errorString();
        item.reply->abort();
        return false;
    }
    return true;
}

void NativeHttpEngine::drainItemReply(Item &item, qint64 maxBytes) {
    if (!item.reply || item.userPausing || item.userRemoving) {
        return;
    }
    if (!ensureHeaderProcessed(item)) {
        return;
    }
    if (!item.file || !item.file->isOpen()) {
        return;
    }
    const QByteArray chunk = (maxBytes > 0) ? item.reply->read(maxBytes) : item.reply->readAll();
    if (chunk.isEmpty()) {
        return;
    }
    const qint64 written = item.file->write(chunk);
    if (written < 0) {
        item.errorMessage = QStringLiteral("磁盘写入错误：") + item.file->errorString();
        item.reply->abort();
        return;
    }
    item.completedLength += written;
    item.windowBytes += written;
}

void NativeHttpEngine::onThrottleTick() {
    if (m_speedLimitBytesPerSec <= 0) {
        m_throttleTimer.stop();
        return;
    }
    const int active = activeCount();
    if (active <= 0) {
        m_throttleTimer.stop();
        return;
    }
    const qint64 bytesPerTaskTick = qMax<qint64>(1024, (m_speedLimitBytesPerSec / active) / 10);
    for (auto &ptr : m_items) {
        if (ptr && ptr->reply && ptr->status == QStringLiteral("active")) {
            drainItemReply(*ptr, bytesPerTaskTick);
        }
    }
}

void NativeHttpEngine::updateReadBufferLimits() {
    const int active = qMax(1, activeCount());
    const qint64 bufSize = (m_speedLimitBytesPerSec > 0)
        ? qMax<qint64>(4096, (m_speedLimitBytesPerSec / active) / 4)
        : 0;
    for (auto &ptr : m_items) {
        if (ptr && ptr->reply) {
            ptr->reply->setReadBufferSize(bufSize);
        }
    }
}

void NativeHttpEngine::pauseTask(const QString &gid) {
    Item *it = findItem(gid);
    if (!it || it->status != QStringLiteral("active")) {
        return;
    }
    it->userPausing = true;
    if (it->reply) {
        it->reply->abort();
    } else {
        it->status = QStringLiteral("paused");
        it->downloadSpeed = 0;
        saveState();
        emit tasksChanged();
    }
}

void NativeHttpEngine::resumeTask(const QString &gid) {
    Item *it = findItem(gid);
    if (!it) {
        return;
    }
    if (it->status == QStringLiteral("paused") || it->status == QStringLiteral("error")) {
        startItem(*it);
        saveState();
        emit tasksChanged();
    }
}

void NativeHttpEngine::retryTask(const QString &gid) {
    resumeTask(gid);
}

void NativeHttpEngine::removeTask(const QString &gid, bool deleteFiles) {
    auto itPos = std::find_if(m_items.begin(), m_items.end(),
                              [&gid](const std::unique_ptr<Item> &p) { return p && p->gid == gid; });
    if (itPos == m_items.end()) {
        return;
    }
    Item &item = **itPos;
    item.userRemoving = true;
    if (item.reply) {
        item.reply->disconnect(this);
        item.reply->abort();
        item.reply->deleteLater();
        item.reply = nullptr;
    }
    if (item.file && item.file->isOpen()) {
        item.file->close();
    }
    if (!item.partPath.isEmpty() && QFileInfo::exists(item.partPath)) {
        QFile::remove(item.partPath);
    }
    if (deleteFiles && !item.finalPath.isEmpty() && QFileInfo::exists(item.finalPath)) {
        QFile::remove(item.finalPath);
    }
    m_items.erase(itPos);
    updateReadBufferLimits();
    saveState();
    emit tasksChanged();
}

void NativeHttpEngine::pauseAll() {
    for (auto &ptr : m_items) {
        if (ptr && ptr->status == QStringLiteral("active")) {
            pauseTask(ptr->gid);
        }
    }
}

void NativeHttpEngine::resumeAll() {
    for (auto &ptr : m_items) {
        if (ptr && ptr->status == QStringLiteral("paused")) {
            resumeTask(ptr->gid);
        }
    }
}

QList<DownloadTask> NativeHttpEngine::pollTasks(qint64 &outDownSpeed) {
    outDownSpeed = 0;
    QList<DownloadTask> result;
    result.reserve(static_cast<int>(m_items.size()));

    for (auto &ptr : m_items) {
        if (!ptr) continue;
        Item &it = *ptr;
        if (it.status == QStringLiteral("active")) {
            const qint64 elapsedMs = it.speedTimer.elapsed();
            if (elapsedMs >= 400) {
                it.downloadSpeed = (it.windowBytes * 1000) / qMax<qint64>(1, elapsedMs);
                it.windowBytes = 0;
                it.speedTimer.restart();
            }
            outDownSpeed += it.downloadSpeed;
        } else {
            it.downloadSpeed = 0;
        }

        DownloadTask t;
        t.gid = it.gid;
        t.name = it.name;
        t.uri = it.uri;
        t.protocol = it.protocol;
        t.status = it.status;
        t.dir = it.dir;
        t.totalLength = it.totalLength;
        t.completedLength = it.completedLength;
        t.downloadSpeed = it.downloadSpeed;
        t.uploadSpeed = 0;
        t.connections = (it.status == QStringLiteral("active")) ? 1 : 0;
        t.errorMessage = it.errorMessage;

        TaskFile tf;
        tf.index = 1;
        tf.name = it.name;
        tf.path = (it.status == QStringLiteral("complete")) ? it.finalPath : it.partPath;
        tf.length = it.totalLength;
        tf.completedLength = it.completedLength;
        tf.selected = true;
        t.files.append(tf);

        result.append(t);
    }
    return result;
}

void NativeHttpEngine::saveState() const {
    QJsonArray arr;
    for (const auto &ptr : m_items) {
        if (!ptr) continue;
        // Completed tasks are persisted in HistoryDatabase; keep unfinished & recent complete tasks here too
        if (ptr->status == QStringLiteral("complete")) {
            continue;
        }
        QJsonObject obj;
        obj.insert(QStringLiteral("gid"), ptr->gid);
        obj.insert(QStringLiteral("uri"), ptr->uri);
        obj.insert(QStringLiteral("dir"), ptr->dir);
        obj.insert(QStringLiteral("name"), ptr->name);
        obj.insert(QStringLiteral("finalPath"), ptr->finalPath);
        obj.insert(QStringLiteral("partPath"), ptr->partPath);
        obj.insert(QStringLiteral("protocol"), ptr->protocol);
        obj.insert(QStringLiteral("status"), ptr->status == QStringLiteral("active") ? QStringLiteral("paused") : ptr->status);
        obj.insert(QStringLiteral("totalLength"), static_cast<double>(ptr->totalLength));
        obj.insert(QStringLiteral("completedLength"), static_cast<double>(ptr->completedLength));
        obj.insert(QStringLiteral("errorMessage"), ptr->errorMessage);
        arr.append(obj);
    }

    QSaveFile f(stateFilePath());
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(arr).toJson(QJsonDocument::Compact));
        f.commit();
    }
}

void NativeHttpEngine::restoreSavedTasks() {
    QFile f(stateFilePath());
    if (!f.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isArray()) {
        return;
    }

    const QJsonArray arr = doc.array();
    for (const QJsonValue &v : arr) {
        const QJsonObject obj = v.toObject();
        const QString gid = obj.value(QStringLiteral("gid")).toString().trimmed();
        const QString uri = obj.value(QStringLiteral("uri")).toString().trimmed();
        if (gid.isEmpty() || uri.isEmpty() || findItem(gid) != nullptr) {
            continue;
        }
        auto item = std::make_unique<Item>();
        item->gid = gid;
        item->uri = uri;
        item->dir = obj.value(QStringLiteral("dir")).toString();
        item->name = obj.value(QStringLiteral("name")).toString();
        item->finalPath = obj.value(QStringLiteral("finalPath")).toString();
        item->partPath = obj.value(QStringLiteral("partPath")).toString();
        item->protocol = obj.value(QStringLiteral("protocol")).toString(QStringLiteral("HTTPS"));
        item->status = obj.value(QStringLiteral("status")).toString(QStringLiteral("paused"));
        item->totalLength = static_cast<qint64>(obj.value(QStringLiteral("totalLength")).toDouble(0));
        item->completedLength = static_cast<qint64>(obj.value(QStringLiteral("completedLength")).toDouble(0));
        if (QFileInfo::exists(item->partPath)) {
            item->completedLength = QFileInfo(item->partPath).size();
        }
        item->errorMessage = obj.value(QStringLiteral("errorMessage")).toString();
        m_items.push_back(std::move(item));
    }
    emit tasksChanged();
}
