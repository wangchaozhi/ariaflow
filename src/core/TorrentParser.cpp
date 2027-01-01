#include "TorrentParser.h"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>
#include <limits>

namespace {

constexpr int kMaxBencodeDepth = 64;

bool isSafePathSegment(const QString &segment) {
    if (segment.isEmpty() || segment == QLatin1String(".") || segment == QLatin1String("..")) {
        return false;
    }
    for (const QChar ch : segment) {
        const ushort code = ch.unicode();
        if (code < 0x20 || ch == QLatin1Char('/') || ch == QLatin1Char('\\') || ch == QLatin1Char(':')) {
            return false;
        }
    }
    return true;
}

class BencodeReader {
public:
    explicit BencodeReader(const QByteArray &data) : m_data(data) {}

    bool parse(QVariant &out, QString &error, int depth = 0) {
        if (depth >= kMaxBencodeDepth) {
            error = QStringLiteral("Torrent nesting depth exceeds limit");
            return false;
        }
        if (m_pos >= m_data.size()) {
            error = QStringLiteral("Unexpected end of torrent data");
            return false;
        }
        const char ch = m_data.at(m_pos);
        if (ch == 'i') {
            return parseInt(out, error);
        }
        if (ch == 'l') {
            return parseList(out, error, depth + 1);
        }
        if (ch == 'd') {
            return parseDict(out, error, depth + 1);
        }
        if (ch >= '0' && ch <= '9') {
            return parseBytes(out, error);
        }
        error = QStringLiteral("Invalid bencode token at offset %1").arg(m_pos);
        return false;
    }

    bool hasInfoSlice() const { return m_infoStart >= 0 && m_infoEnd > m_infoStart; }
    QByteArray infoSlice() const {
        return hasInfoSlice() ? m_data.sliced(m_infoStart, m_infoEnd - m_infoStart) : QByteArray();
    }

private:
    bool parseInt(QVariant &out, QString &error) {
        ++m_pos; // skip 'i'
        const qsizetype end = m_data.indexOf('e', m_pos);
        if (end < 0) {
            error = QStringLiteral("Unterminated integer");
            return false;
        }
        const QByteArray token = m_data.sliced(m_pos, end - m_pos);
        if (token.isEmpty()) {
            error = QStringLiteral("Empty integer");
            return false;
        }
        qsizetype startDigit = 0;
        if (token.at(0) == '-') {
            if (token.size() == 1 || token.at(1) == '0') {
                error = QStringLiteral("Invalid negative integer encoding");
                return false;
            }
            startDigit = 1;
        } else if (token.size() > 1 && token.at(0) == '0') {
            error = QStringLiteral("Leading zeros are not allowed in bencode integers");
            return false;
        }
        for (qsizetype i = startDigit; i < token.size(); ++i) {
            if (token.at(i) < '0' || token.at(i) > '9') {
                error = QStringLiteral("Invalid integer value");
                return false;
            }
        }
        bool ok = false;
        const qint64 val = token.toLongLong(&ok);
        if (!ok) {
            error = QStringLiteral("Integer overflow");
            return false;
        }
        m_pos = end + 1;
        out = val;
        return true;
    }

    bool parseBytes(QVariant &out, QString &error) {
        if (m_pos >= m_data.size() || m_data.at(m_pos) < '0' || m_data.at(m_pos) > '9') {
            error = QStringLiteral("Expected byte string length");
            return false;
        }
        const qsizetype colon = m_data.indexOf(':', m_pos);
        if (colon < 0) {
            error = QStringLiteral("Missing ':' in byte string");
            return false;
        }
        const QByteArray lenToken = m_data.sliced(m_pos, colon - m_pos);
        if (lenToken.isEmpty() || (lenToken.size() > 1 && lenToken.at(0) == '0')) {
            error = QStringLiteral("Invalid byte string length encoding");
            return false;
        }
        for (char c : lenToken) {
            if (c < '0' || c > '9') {
                error = QStringLiteral("Invalid byte string length");
                return false;
            }
        }
        bool ok = false;
        const qint64 parsedLen = lenToken.toLongLong(&ok);
        const qsizetype payloadStart = colon + 1;
        const qsizetype remaining = m_data.size() - payloadStart;
        if (!ok || parsedLen < 0 || parsedLen > remaining) {
            error = QStringLiteral("Invalid byte string length");
            return false;
        }
        const qsizetype len = static_cast<qsizetype>(parsedLen);
        m_pos = payloadStart;
        out = m_data.sliced(m_pos, len);
        m_pos += len;
        return true;
    }

    bool parseList(QVariant &out, QString &error, int depth) {
        ++m_pos; // skip 'l'
        QVariantList list;
        while (m_pos < m_data.size() && m_data.at(m_pos) != 'e') {
            QVariant elem;
            if (!parse(elem, error, depth)) {
                return false;
            }
            list.append(elem);
        }
        if (m_pos >= m_data.size()) {
            error = QStringLiteral("Unterminated list");
            return false;
        }
        ++m_pos; // skip 'e'
        out = list;
        return true;
    }

    bool parseDict(QVariant &out, QString &error, int depth) {
        ++m_pos; // skip 'd'
        QVariantMap map;
        while (m_pos < m_data.size() && m_data.at(m_pos) != 'e') {
            QVariant keyVar;
            if (!parseBytes(keyVar, error)) {
                return false;
            }
            const QByteArray keyBytes = keyVar.toByteArray();
            const QString key = QString::fromUtf8(keyBytes);
            const bool isRootInfo = (depth == 1 && keyBytes == QByteArrayLiteral("info"));
            const qsizetype valStart = m_pos;
            QVariant val;
            if (!parse(val, error, depth)) {
                return false;
            }
            const qsizetype valEnd = m_pos;
            if (isRootInfo) {
                m_infoStart = valStart;
                m_infoEnd = valEnd;
            }
            map.insert(key, val);
        }
        if (m_pos >= m_data.size()) {
            error = QStringLiteral("Unterminated dictionary");
            return false;
        }
        ++m_pos; // skip 'e'
        out = map;
        return true;
    }

    const QByteArray &m_data;
    qsizetype m_pos = 0;
    qsizetype m_infoStart = -1;
    qsizetype m_infoEnd = -1;
};

QString bytesToUtf8(const QVariant &v) {
    return QString::fromUtf8(v.toByteArray());
}

bool extractNonNegativeLength(const QVariant &v, qint64 &outLen) {
    if (v.typeId() != QMetaType::LongLong && v.typeId() != QMetaType::Int) {
        return false;
    }
    const qint64 len = v.toLongLong();
    if (len < 0) {
        return false;
    }
    outLen = len;
    return true;
}

bool parseV2FileTree(const QVariantMap &node,
                     const QStringList &prefix,
                     int &nextIndex,
                     QList<TaskFile> &files,
                     qint64 &totalLength,
                     QString &errorOut,
                     int depth = 0) {
    if (depth >= kMaxBencodeDepth) {
        errorOut = QStringLiteral("种子文件目录树层级过深");
        return false;
    }
    for (auto it = node.cbegin(); it != node.cend(); ++it) {
        const QString key = it.key();
        if (key.isEmpty()) {
            if (it.value().typeId() != QMetaType::QVariantMap || prefix.isEmpty()) {
                errorOut = QStringLiteral("种子 file tree 节点格式无效");
                return false;
            }
            const QVariantMap fileMeta = it.value().toMap();
            qint64 len = 0;
            if (!extractNonNegativeLength(fileMeta.value(QStringLiteral("length")), len)) {
                errorOut = QStringLiteral("种子文件大小无效");
                return false;
            }
            if (len > std::numeric_limits<qint64>::max() - totalLength) {
                errorOut = QStringLiteral("种子总大小超出范围");
                return false;
            }
            const QString relPath = prefix.join(QLatin1Char('/'));
            TaskFile tf;
            tf.index = nextIndex++;
            tf.path = relPath;
            tf.name = relPath;
            tf.length = len;
            tf.selected = true;
            files.append(tf);
            totalLength += len;
        } else {
            if (!isSafePathSegment(key)) {
                errorOut = QStringLiteral("种子包含不安全的文件路径：%1").arg(key);
                return false;
            }
            if (it.value().typeId() != QMetaType::QVariantMap) {
                errorOut = QStringLiteral("种子 file tree 子目录格式无效");
                return false;
            }
            QStringList nextPrefix = prefix;
            nextPrefix.append(key);
            if (!parseV2FileTree(it.value().toMap(), nextPrefix, nextIndex, files, totalLength, errorOut, depth + 1)) {
                return false;
            }
        }
    }
    return true;
}

} // namespace

ParsedTorrent TorrentParser::parseBytes(const QByteArray &data) {
    ParsedTorrent res;
    if (data.isEmpty()) {
        res.errorMessage = QStringLiteral("种子数据为空");
        return res;
    }
    if (data.size() > kMaxTorrentFileSize) {
        res.errorMessage = QStringLiteral("种子数据超过大小上限（32 MB）");
        return res;
    }

    BencodeReader reader(data);
    QVariant rootVar;
    QString err;
    if (!reader.parse(rootVar, err) || rootVar.typeId() != QMetaType::QVariantMap) {
        res.errorMessage = err.isEmpty() ? QStringLiteral("不是有效的 .torrent 文件") : err;
        return res;
    }

    const QVariantMap root = rootVar.toMap();
    const QVariant infoVar = root.value(QStringLiteral("info"));
    if (infoVar.typeId() != QMetaType::QVariantMap) {
        res.errorMessage = QStringLiteral("种子缺少 info 字段");
        return res;
    }
    const QVariantMap info = infoVar.toMap();
    if (info.isEmpty()) {
        res.errorMessage = QStringLiteral("种子缺少 info 字段");
        return res;
    }

    if (reader.hasInfoSlice()) {
        const QByteArray rawInfo = reader.infoSlice();
        res.infoHashV1 = QString::fromLatin1(
            QCryptographicHash::hash(rawInfo, QCryptographicHash::Sha1).toHex());
        res.infoHashV2 = QString::fromLatin1(
            QCryptographicHash::hash(rawInfo, QCryptographicHash::Sha256).toHex());
    }

    res.name = bytesToUtf8(info.value(QStringLiteral("name.utf-8")));
    if (res.name.isEmpty()) {
        res.name = bytesToUtf8(info.value(QStringLiteral("name")));
    }
    if (res.name.isEmpty()) {
        res.name = QStringLiteral("Untitled Torrent");
    } else if (!isSafePathSegment(res.name)) {
        res.errorMessage = QStringLiteral("种子名称包含非法路径字符");
        return res;
    }

    if (info.contains(QStringLiteral("files"))) {
        if (info.value(QStringLiteral("files")).typeId() != QMetaType::QVariantList) {
            res.errorMessage = QStringLiteral("种子 files 字段格式无效");
            return res;
        }
        const QVariantList files = info.value(QStringLiteral("files")).toList();
        int idx = 1;
        for (const QVariant &fv : files) {
            if (fv.typeId() != QMetaType::QVariantMap) {
                res.errorMessage = QStringLiteral("种子文件条目格式无效");
                return res;
            }
            const QVariantMap fMap = fv.toMap();
            const int currentIdx = idx++;

            // BEP 47 padding files: skip from user list while preserving 1-based engine file index
            const QByteArray attr = fMap.value(QStringLiteral("attr")).toByteArray();
            if (attr.contains('p')) {
                continue;
            }

            qint64 len = 0;
            if (!extractNonNegativeLength(fMap.value(QStringLiteral("length")), len)) {
                res.errorMessage = QStringLiteral("种子文件大小无效");
                return res;
            }
            if (len > std::numeric_limits<qint64>::max() - res.totalLength) {
                res.errorMessage = QStringLiteral("种子总大小超出范围");
                return res;
            }

            QVariant pathVar = fMap.value(QStringLiteral("path.utf-8"));
            if (pathVar.typeId() != QMetaType::QVariantList || pathVar.toList().isEmpty()) {
                pathVar = fMap.value(QStringLiteral("path"));
            }
            if (pathVar.typeId() != QMetaType::QVariantList || pathVar.toList().isEmpty()) {
                res.errorMessage = QStringLiteral("种子文件路径缺失");
                return res;
            }

            const QVariantList pathParts = pathVar.toList();
            QStringList segs;
            segs.reserve(pathParts.size());
            for (const QVariant &p : pathParts) {
                if (p.typeId() != QMetaType::QByteArray) {
                    res.errorMessage = QStringLiteral("种子文件路径段格式无效");
                    return res;
                }
                const QString seg = bytesToUtf8(p);
                if (!isSafePathSegment(seg)) {
                    res.errorMessage = QStringLiteral("种子包含不安全的文件路径：%1").arg(seg);
                    return res;
                }
                segs.append(seg);
            }

            const QString relPath = segs.join(QLatin1Char('/'));
            TaskFile tf;
            tf.index = currentIdx;
            tf.path = relPath;
            tf.name = relPath;
            tf.length = len;
            tf.selected = true;
            res.files.append(tf);
            res.totalLength += len;
        }
    } else if (info.contains(QStringLiteral("file tree"))) {
        if (info.value(QStringLiteral("file tree")).typeId() != QMetaType::QVariantMap) {
            res.errorMessage = QStringLiteral("种子 file tree 字段格式无效");
            return res;
        }
        int nextIdx = 1;
        QString treeErr;
        if (!parseV2FileTree(info.value(QStringLiteral("file tree")).toMap(),
                             {},
                             nextIdx,
                             res.files,
                             res.totalLength,
                             treeErr)) {
            res.errorMessage = treeErr;
            return res;
        }
    } else if (info.contains(QStringLiteral("length"))) {
        qint64 len = 0;
        if (!extractNonNegativeLength(info.value(QStringLiteral("length")), len)) {
            res.errorMessage = QStringLiteral("种子文件大小无效");
            return res;
        }
        TaskFile tf;
        tf.index = 1;
        tf.name = res.name;
        tf.path = res.name;
        tf.length = len;
        tf.selected = true;
        res.files.append(tf);
        res.totalLength = len;
    } else {
        res.errorMessage = QStringLiteral("种子中未找到文件列表");
        return res;
    }

    if (res.files.isEmpty()) {
        res.errorMessage = QStringLiteral("种子不包含可下载的文件");
        return res;
    }

    res.valid = true;
    return res;
}

ParsedTorrent TorrentParser::parseFile(const QString &filePath) {
    ParsedTorrent res;
    QFile f(filePath);
    if (!f.exists()) {
        res.errorMessage = QStringLiteral("种子文件不存在：%1").arg(filePath);
        return res;
    }
    if (f.size() > kMaxTorrentFileSize) {
        res.errorMessage = QStringLiteral("种子文件过大（超过 32 MB 限制）");
        return res;
    }
    if (!f.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("无法读取种子文件：%1").arg(filePath);
        return res;
    }
    return parseBytes(f.read(kMaxTorrentFileSize + 1));
}
