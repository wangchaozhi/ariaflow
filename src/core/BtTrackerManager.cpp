#include "BtTrackerManager.h"

#include <QNetworkProxyFactory>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QSettings>
#include <QUrl>

BtTrackerManager::BtTrackerManager(QObject *parent)
    : QObject(parent) {
    QNetworkProxyFactory::setUseSystemConfiguration(true);
    m_sources = {
        QStringLiteral("https://cf.trackerslist.com/best.txt"),
        QStringLiteral("https://raw.githubusercontent.com/ngosang/trackerslist/master/trackers_best.txt")
    };
}

QString BtTrackerManager::defaultTrackers() {
    static const QStringList kDefaults = {
        QStringLiteral("udp://tracker.opentrackr.org:1337/announce"),
        QStringLiteral("udp://open.stealth.si:80/announce"),
        QStringLiteral("udp://tracker.torrent.eu.org:451/announce"),
        QStringLiteral("udp://exodus.desync.com:6969/announce"),
        QStringLiteral("udp://tracker.tiny-vps.com:6969/announce"),
        QStringLiteral("udp://tracker.moeking.me:6969/announce"),
        QStringLiteral("udp://explodie.org:6969/announce"),
        QStringLiteral("udp://tracker1.bt.moack.co.kr:80/announce"),
        QStringLiteral("udp://tracker.theoks.net:6969/announce"),
        QStringLiteral("udp://opentracker.io:6969/announce"),
        QStringLiteral("http://tracker.opentrackr.org:1337/announce"),
        QStringLiteral("https://tracker.tamersunion.org:443/announce"),
        QStringLiteral("https://tracker.gbitt.info:443/announce"),
        QStringLiteral("https://tr.burnabyhighstar.com:443/announce")
    };
    return kDefaults.join(QLatin1Char(','));
}

QString BtTrackerManager::parseTrackersText(const QString &rawText) {
    QStringList result;
    QSet<QString> seen;
    const QStringList lines = rawText.split(QLatin1Char('\n'));
    for (const QString &rawLine : lines) {
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#'))) {
            continue;
        }
        if (!(line.startsWith(QStringLiteral("udp://"), Qt::CaseInsensitive) ||
              line.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive) ||
              line.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive) ||
              line.startsWith(QStringLiteral("wss://"), Qt::CaseInsensitive))) {
            continue;
        }
        if (!seen.contains(line)) {
            seen.insert(line);
            result.append(line);
        }
    }
    return result.join(QLatin1Char(','));
}

QString BtTrackerManager::cachedOrDefaultTrackers() const {
    QSettings settings;
    const QString cached = settings.value(QStringLiteral("bt/trackers")).toString().trimmed();
    return cached.isEmpty() ? defaultTrackers() : cached;
}

void BtTrackerManager::fetchLatestTrackers() {
    tryFetchFromIndex(0);
}

void BtTrackerManager::tryFetchFromIndex(int index) {
    if (index >= m_sources.size()) {
        return;
    }
    QNetworkRequest req{QUrl(m_sources.at(index))};
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    req.setTransferTimeout(6000);

    QNetworkReply *reply = m_nam.get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply, index]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            tryFetchFromIndex(index + 1);
            return;
        }
        const QString parsed = parseTrackersText(QString::fromUtf8(reply->readAll()));
        if (parsed.isEmpty()) {
            tryFetchFromIndex(index + 1);
            return;
        }
        QSettings settings;
        settings.setValue(QStringLiteral("bt/trackers"), parsed);
        const int count = parsed.split(QLatin1Char(','), Qt::SkipEmptyParts).size();
        emit trackersUpdated(parsed, count);
    });
}
