#pragma once

#include <QString>
#include <QtGlobal>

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
    QString bitfield;      // hex bitfield from aria2
    int numPieces = 0;

    double progress() const {
        if (totalLength <= 0) {
            return status == QStringLiteral("complete") ? 1.0 : 0.0;
        }
        return qBound(0.0, static_cast<double>(completedLength) / static_cast<double>(totalLength), 1.0);
    }
};
