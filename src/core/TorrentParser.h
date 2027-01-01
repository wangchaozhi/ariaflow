#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include "DownloadTask.h"

struct ParsedTorrent {
    bool valid = false;
    QString errorMessage;
    QString name;
    QString infoHashV1; // 40-char lowercase SHA-1 hex of raw info dict
    QString infoHashV2; // 64-char lowercase SHA-256 hex of raw info dict
    qint64 totalLength = 0;
    QList<TaskFile> files;
};

class TorrentParser {
public:
    static constexpr qint64 kMaxTorrentFileSize = 32LL * 1024 * 1024; // 32 MiB

    static ParsedTorrent parseBytes(const QByteArray &data);
    static ParsedTorrent parseFile(const QString &filePath);
};
