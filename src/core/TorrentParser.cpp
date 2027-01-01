#include "TorrentParser.h"

#include <QFile>
#include <QFileInfo>
#include <QVariant>
#include <QVariantList>
#include <QVariantMap>

namespace {

class BencodeReader {
public:
    explicit BencodeReader(const QByteArray &data) : m_data(data) {}

    bool parse(QVariant &out, QString &error) {
        if (m_pos >= m_data.size()) {
            error = QStringLiteral("Unexpected end of torrent data");
            return false;
        }
        const char ch = m_data.at(m_pos);
        if (ch == 'i') {
            return parseInt(out, error);
        }
        if (ch == 'l') {
            return parseList(out, error);
        }
        if (ch == 'd') {
            return parseDict(out, error);
        }
        if (ch >= '0' && ch <= '9') {
            return parseBytes(out, error);
        }
        error = QStringLiteral("Invalid bencode token at offset %1").arg(m_pos);
        return false;
    }

private:
    bool parseInt(QVariant &out, QString &error) {
        ++m_pos; // skip 'i'
        const int end = m_data.indexOf('e', m_pos);
        if (end < 0) {
            error = QStringLiteral("Unterminated integer");
            return false;
        }
        bool ok = false;
        const qint64 val = m_data.mid(m_pos, end - m_pos).toLongLong(&ok);
        if (!ok) {
            error = QStringLiteral("Invalid integer value");
            return false;
        }
        m_pos = end + 1;
        out = val;
        return true;
    }

    bool parseBytes(QVariant &out, QString &error) {
        const int colon = m_data.indexOf(':', m_pos);
        if (colon < 0) {
            error = QStringLiteral("Missing ':' in byte string");
            return false;
        }
        bool ok = false;
        const int len = m_data.mid(m_pos, colon - m_pos).toInt(&ok);
        if (!ok || len < 0 || colon + 1 + len > m_data.size()) {
            error = QStringLiteral("Invalid byte string length");
            return false;
        }
        m_pos = colon + 1;
        out = m_data.mid(m_pos, len);
        m_pos += len;
        return true;
    }

    bool parseList(QVariant &out, QString &error) {
        ++m_pos; // skip 'l'
        QVariantList list;
        while (m_pos < m_data.size() && m_data.at(m_pos) != 'e') {
            QVariant elem;
            if (!parse(elem, error)) {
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

    bool parseDict(QVariant &out, QString &error) {
        ++m_pos; // skip 'd'
        QVariantMap map;
        while (m_pos < m_data.size() && m_data.at(m_pos) != 'e') {
            QVariant keyVar;
            if (!parseBytes(keyVar, error)) {
                return false;
            }
            const QString key = QString::fromUtf8(keyVar.toByteArray());
            QVariant val;
            if (!parse(val, error)) {
                return false;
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
    int m_pos = 0;
};

QString bytesToUtf8(const QVariant &v) {
    return QString::fromUtf8(v.toByteArray());
}

} // namespace

ParsedTorrent TorrentParser::parseBytes(const QByteArray &data) {
    ParsedTorrent res;
    if (data.isEmpty()) {
        res.errorMessage = QStringLiteral("种子数据为空");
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
    const QVariantMap info = root.value(QStringLiteral("info")).toMap();
    if (info.isEmpty()) {
        res.errorMessage = QStringLiteral("种子缺少 info 字段");
        return res;
    }

    res.name = bytesToUtf8(info.value(QStringLiteral("name.utf-8")));
    if (res.name.isEmpty()) {
        res.name = bytesToUtf8(info.value(QStringLiteral("name")));
    }
    if (res.name.isEmpty()) {
        res.name = QStringLiteral("Untitled Torrent");
    }

    if (info.contains(QStringLiteral("files"))) {
        const QVariantList files = info.value(QStringLiteral("files")).toList();
        int idx = 1;
        for (const QVariant &fv : files) {
            const QVariantMap fMap = fv.toMap();
            const qint64 len = fMap.value(QStringLiteral("length")).toLongLong();
            QVariantList pathParts = fMap.value(QStringLiteral("path.utf-8")).toList();
            if (pathParts.isEmpty()) {
                pathParts = fMap.value(QStringLiteral("path")).toList();
            }
            QStringList segs;
            segs.reserve(pathParts.size());
            for (const QVariant &p : pathParts) {
                segs.append(bytesToUtf8(p));
            }
            const QString relPath = segs.join(QLatin1Char('/'));
            TaskFile tf;
            tf.index = idx++;
            tf.path = relPath;
            tf.name = segs.isEmpty() ? QStringLiteral("File #%1").arg(tf.index) : relPath;
            tf.length = len;
            tf.selected = true;
            res.files.append(tf);
            res.totalLength += len;
        }
    } else if (info.contains(QStringLiteral("length"))) {
        const qint64 len = info.value(QStringLiteral("length")).toLongLong();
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

    res.valid = !res.files.isEmpty();
    return res;
}

ParsedTorrent TorrentParser::parseFile(const QString &filePath) {
    ParsedTorrent res;
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) {
        res.errorMessage = QStringLiteral("无法读取种子文件：%1").arg(filePath);
        return res;
    }
    return parseBytes(f.readAll());
}
