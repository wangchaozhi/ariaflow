#include "BtTrackerManager.h"

#include <QDateTime>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSet>
#include <QSettings>
#include <QUrl>

namespace {
constexpr int kMaxTrackers = 50;
constexpr qint64 kRefreshIntervalSecs = 24LL * 3600;
} // namespace

BtTrackerManager::BtTrackerManager(QObject *parent)
    : QObject(parent) {
    m_sources = {
        QStringLiteral("https://cf.trackerslist.com/best.txt"),
        QStringLiteral("https://raw.githubusercontent.com/ngosang/trackerslist/master/trackers_best.txt")
    };
}

void BtTrackerManager::setNetworkProxy(const QNetworkProxy &proxy) {
    m_nam.setProxy(proxy);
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
        if (result.size() >= kMaxTrackers) {
            break;
        }
        const QString line = rawLine.trimmed();
        if (line.isEmpty() || line.startsWith(QLatin1Char('#')) || line.contains(QLatin1Char(','))) {
            continue;
        }
        const QUrl url(line, QUrl::StrictMode);
        if (!url.isValid() || url.host().isEmpty()) {
            continue;
        }
        const QString scheme = url.scheme().toLower();
        if (scheme != QStringLiteral("udp") &&
            scheme != QStringLiteral("http") &&
            scheme != QStringLiteral("https")) {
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

void BtTrackerManager::fetchLatestTrackers(bool force) {
    if (m_fetching) {
        return;
    }
    if (!force) {
        QSettings settings;
        const QString cached = settings.value(QStringLiteral("bt/trackers")).toString().trimmed();
        const qint64 lastFetch = settings.value(QStringLiteral("bt/trackersUpdatedAt"), 0).toLongLong();
        const qint64 now = QDateTime::currentSecsSinceEpoch();
        if (!cached.isEmpty() && lastFetch > 0 && (now - lastFetch) < kRefreshIntervalSecs) {
            return;
        }
    }
    m_fetching = true;
    tryFetchFromIndex(0);
}

void BtTrackerManager::tryFetchFromIndex(int index) {
    if (index >= m_sources.size()) {
        m_fetching = false;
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
        m_fetching = false;
        QSettings settings;
        const QString previous = settings.value(QStringLiteral("bt/trackers")).toString().trimmed();
        settings.setValue(QStringLiteral("bt/trackers"), parsed);
        settings.setValue(QStringLiteral("bt/trackersUpdatedAt"), QDateTime::currentSecsSinceEpoch());
        if (parsed != previous) {
            const int count = parsed.split(QLatin1Char(','), Qt::SkipEmptyParts).size();
            emit trackersUpdated(parsed, count);
        }
    });
}
