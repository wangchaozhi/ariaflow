#pragma once

#include <QList>
#include <QString>
#include <QtGlobal>

struct TaskFile {
    int index = 1;
    QString name;
    QString path;
    qint64 length = 0;
    qint64 completedLength = 0;
    bool selected = true;

    bool operator==(const TaskFile &) const = default;

    double progress() const {
        if (length <= 0) {
            return 0.0;
        }
        return qBound(0.0, static_cast<double>(completedLength) / static_cast<double>(length), 1.0);
    }
};

struct DownloadTask {
    QString gid;
    QString name;
    QString protocol;      // HTTP / HTTPS / BT / FTP
    QString status;        // active / waiting / paused / complete / error / removed
    qint64 totalLength = 0;
    qint64 completedLength = 0;
    qint64 downloadSpeed = 0;
    qint64 uploadSpeed = 0;
    int connections = 0;
    QString dir;
    QString uri;
    QString bitfield;      // hex bitfield from aria2 or sampled libtorrent piece map
    int numPieces = 0;
    QString errorMessage;
    QList<TaskFile> files;

    bool operator==(const DownloadTask &) const = default;

    double progress() const {
        if (totalLength <= 0) {
            return status == QStringLiteral("complete") ? 1.0 : 0.0;
        }
        return qBound(0.0, static_cast<double>(completedLength) / static_cast<double>(totalLength), 1.0);
    }
};
