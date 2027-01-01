#pragma once

#include <QElapsedTimer>
#include <QFile>
#include <QList>
#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QObject>
#include <QString>
#include <QTimer>
#include <memory>

#include "DownloadTask.h"

class QNetworkReply;

class NativeHttpEngine : public QObject {
    Q_OBJECT
public:
    explicit NativeHttpEngine(QObject *parent = nullptr,
                              const QString &stateDirOverride = QString());
    ~NativeHttpEngine() override;

    static bool isNativeGid(const QString &gid) {
        return gid.startsWith(QStringLiteral("http:"));
    }
    static QString sanitizeFileName(const QString &rawName);
    static QString extractFileNameFromHeader(const QString &contentDisposition);

    void setProxy(const QNetworkProxy &proxy);
    void setDownloadSpeedLimit(qint64 bytesPerSec);

    QString addUri(const QString &uri, const QString &saveDir);
    void pauseTask(const QString &gid);
    void resumeTask(const QString &gid);
    void retryTask(const QString &gid);
    void removeTask(const QString &gid, bool deleteFiles = false);
    void pauseAll();
    void resumeAll();
    void restoreSavedTasks();

    int activeCount() const;
    QList<DownloadTask> pollTasks(qint64 &outDownSpeed);

signals:
    void tasksChanged();
    void taskCompleted(const QString &gid, const QString &name);
    void taskError(const QString &gid, const QString &message);

private:
    struct Item {
        QString gid;
        QString uri;
        QString dir;
        QString name;
        QString finalPath;
        QString partPath;
        QString protocol{QStringLiteral("HTTPS")};
        QString status{QStringLiteral("active")};
        QString errorMessage;
        qint64 totalLength = 0;
        qint64 completedLength = 0;
        qint64 downloadSpeed = 0;
        qint64 resumeOffset = 0;
        qint64 windowBytes = 0;
        QElapsedTimer speedTimer;
        QNetworkReply *reply = nullptr;
        std::unique_ptr<QFile> file;
        bool headerProcessed = false;
        bool userPausing = false;
        bool userRemoving = false;
    };

    Item *findItem(const QString &gid);
    const Item *findItem(const QString &gid) const;
    void startItem(Item &item);
    bool ensureHeaderProcessed(Item &item);
    void drainItemReply(Item &item, qint64 maxBytes);
    void onThrottleTick();
    void updateReadBufferLimits();
    void saveState() const;
    QString stateFilePath() const;
    static QString uniqueFinalPath(const QString &dir, const QString &fileName);
    static QString initialFileNameFromUrl(const QUrl &url, const QString &gid);

    QNetworkAccessManager m_nam;
    QString m_stateDirOverride;
    qint64 m_speedLimitBytesPerSec = 0;
    QTimer m_throttleTimer;
    std::vector<std::unique_ptr<Item>> m_items;
};
