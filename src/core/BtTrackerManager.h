#pragma once

#include <QNetworkAccessManager>
#include <QNetworkProxy>
#include <QObject>
#include <QString>
#include <QStringList>

class BtTrackerManager : public QObject {
    Q_OBJECT
public:
    explicit BtTrackerManager(QObject *parent = nullptr);

    static QString defaultTrackers();
    static QString parseTrackersText(const QString &rawText);

    void setNetworkProxy(const QNetworkProxy &proxy);
    QString cachedOrDefaultTrackers() const;
    void fetchLatestTrackers(bool force = false);

signals:
    void trackersUpdated(const QString &trackers, int count);

private:
    void tryFetchFromIndex(int index);

    QNetworkAccessManager m_nam;
    QStringList m_sources;
    bool m_fetching = false;
};
