#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

#include "DownloadTask.h"

struct ParsedTorrent {
    bool valid = false;
    QString errorMessage;
    QString name;
    qint64 totalLength = 0;
    QList<TaskFile> files;
};

class TorrentParser {
public:
    static ParsedTorrent parseBytes(const QByteArray &data);
    static ParsedTorrent parseFile(const QString &filePath);
};
