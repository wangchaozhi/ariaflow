#include "SpeedLimitScheduler.h"

#include <QRegularExpression>
#include <QSettings>
#include <algorithm>

SpeedLimitScheduler::SpeedLimitScheduler(QObject *parent)
    : QObject(parent) {
    m_downHistory.fill(0, kMaxHistoryPoints);
    m_upHistory.fill(0, kMaxHistoryPoints);

    m_checkTimer.setInterval(15000);
    connect(&m_checkTimer, &QTimer::timeout, this, [this]() {
        evaluateNow(false);
    });
}

void SpeedLimitScheduler::loadSettings() {
    QSettings settings;
    m_globalDownLimitKbps = qMax(0, settings.value(QStringLiteral("speed/globalDownKbps"), 0).toInt());
    m_globalUpLimitKbps = qMax(0, settings.value(QStringLiteral("speed/globalUpKbps"), 0).toInt());
    m_scheduleEnabled = settings.value(QStringLiteral("speed/scheduleEnabled"), false).toBool();
    m_startMinutes = qBound(0, settings.value(QStringLiteral("speed/startMinutes"), 9 * 60).toInt(), 1439);
    m_endMinutes = qBound(0, settings.value(QStringLiteral("speed/endMinutes"), 23 * 60).toInt(), 1439);
    m_scheduledDownLimitKbps = qMax(0, settings.value(QStringLiteral("speed/scheduledDownKbps"), 2048).toInt());
    m_scheduledUpLimitKbps = qMax(0, settings.value(QStringLiteral("speed/scheduledUpKbps"), 512).toInt());
    m_lastEffective = computeEffectiveLimits();
    m_hasEvaluated = true;
    emit configChanged();
}

void SpeedLimitScheduler::saveSettings() const {
    QSettings settings;
    settings.setValue(QStringLiteral("speed/globalDownKbps"), m_globalDownLimitKbps);
    settings.setValue(QStringLiteral("speed/globalUpKbps"), m_globalUpLimitKbps);
    settings.setValue(QStringLiteral("speed/scheduleEnabled"), m_scheduleEnabled);
    settings.setValue(QStringLiteral("speed/startMinutes"), m_startMinutes);
    settings.setValue(QStringLiteral("speed/endMinutes"), m_endMinutes);
    settings.setValue(QStringLiteral("speed/scheduledDownKbps"), m_scheduledDownLimitKbps);
    settings.setValue(QStringLiteral("speed/scheduledUpKbps"), m_scheduledUpLimitKbps);
}

void SpeedLimitScheduler::setGlobalLimitsKbps(int downKbps, int upKbps) {
    m_globalDownLimitKbps = qMax(0, downKbps);
    m_globalUpLimitKbps = qMax(0, upKbps);
    saveSettings();
    emit configChanged();
    evaluateNow(true);
}

void SpeedLimitScheduler::setScheduleConfig(bool enabled,
                                            int startMinutes,
                                            int endMinutes,
                                            int scheduledDownKbps,
                                            int scheduledUpKbps) {
    m_scheduleEnabled = enabled;
    m_startMinutes = qBound(0, startMinutes, 1439);
    m_endMinutes = qBound(0, endMinutes, 1439);
    m_scheduledDownLimitKbps = qMax(0, scheduledDownKbps);
    m_scheduledUpLimitKbps = qMax(0, scheduledUpKbps);
    saveSettings();
    emit configChanged();
    evaluateNow(true);
}

bool SpeedLimitScheduler::isMinuteInWindow(int currentMinute, int startMinute, int endMinute) {
    const int cur = qBound(0, currentMinute, 1439);
    const int start = qBound(0, startMinute, 1439);
    const int end = qBound(0, endMinute, 1439);
    if (start == end) {
        return true; // 24-hour active window
    }
    if (start < end) {
        return cur >= start && cur < end;
    }
    // Overnight window, e.g. 23:00 -> 07:00
    return cur >= start || cur < end;
}

QString SpeedLimitScheduler::formatMinutesHHMM(int minutes) {
    const int clamped = qBound(0, minutes, 1439);
    const int h = clamped / 60;
    const int m = clamped % 60;
    return QStringLiteral("%1:%2")
        .arg(h, 2, 10, QLatin1Char('0'))
        .arg(m, 2, 10, QLatin1Char('0'));
}

int SpeedLimitScheduler::parseHHMM(const QString &hhmm, int fallbackMinutes) {
    static const QRegularExpression re(QStringLiteral("^\\s*([01]?\\d|2[0-3])\\s*[:：]\\s*([0-5]\\d)\\s*$"));
    const QRegularExpressionMatch m = re.match(hhmm);
    if (!m.hasMatch()) {
        return qBound(0, fallbackMinutes, 1439);
    }
    return m.captured(1).toInt() * 60 + m.captured(2).toInt();
}

EffectiveSpeedLimits SpeedLimitScheduler::computeEffectiveLimits(const QTime &now) const {
    EffectiveSpeedLimits eff;
    const QTime t = now.isValid() ? now : QTime::currentTime();
    const int curMin = t.hour() * 60 + t.minute();
    if (m_scheduleEnabled && isMinuteInWindow(curMin, m_startMinutes, m_endMinutes)) {
        eff.scheduleActive = true;
        eff.downloadBytesPerSec = static_cast<qint64>(m_scheduledDownLimitKbps) * 1024;
        eff.uploadBytesPerSec = static_cast<qint64>(m_scheduledUpLimitKbps) * 1024;
    } else {
        eff.scheduleActive = false;
        eff.downloadBytesPerSec = static_cast<qint64>(m_globalDownLimitKbps) * 1024;
        eff.uploadBytesPerSec = static_cast<qint64>(m_globalUpLimitKbps) * 1024;
    }
    return eff;
}

QString SpeedLimitScheduler::summaryBadge() const {
    auto fmtKbps = [](qint64 bytesPerSec) -> QString {
        const qint64 kbps = bytesPerSec / 1024;
        if (kbps >= 1024) {
            return QString::number(kbps / 1024.0, 'f', kbps % 1024 == 0 ? 0 : 1) + QStringLiteral(" MB/s");
        }
        return QString::number(kbps) + QStringLiteral(" KB/s");
    };

    if (m_lastEffective.scheduleActive) {
        if (m_lastEffective.downloadBytesPerSec > 0) {
            return QStringLiteral("定时限速 ↓") + fmtKbps(m_lastEffective.downloadBytesPerSec);
        }
        return QStringLiteral("定时全速");
    }
    if (m_lastEffective.downloadBytesPerSec > 0) {
        return QStringLiteral("限速 ↓") + fmtKbps(m_lastEffective.downloadBytesPerSec);
    }
    if (m_lastEffective.uploadBytesPerSec > 0) {
        return QStringLiteral("限速 ↑") + fmtKbps(m_lastEffective.uploadBytesPerSec);
    }
    return m_scheduleEnabled ? QStringLiteral("定时待命") : QStringLiteral("不限速");
}

void SpeedLimitScheduler::startMonitoring() {
    evaluateNow(true);
    if (!m_checkTimer.isActive()) {
        m_checkTimer.start();
    }
}

void SpeedLimitScheduler::stopMonitoring() {
    m_checkTimer.stop();
}

void SpeedLimitScheduler::evaluateNow(bool forceEmit) {
    const EffectiveSpeedLimits next = computeEffectiveLimits();
    const bool changed = !m_hasEvaluated || (next != m_lastEffective);
    m_lastEffective = next;
    m_hasEvaluated = true;
    if (changed || forceEmit) {
        emit effectiveLimitsChanged(next.downloadBytesPerSec, next.uploadBytesPerSec, next.scheduleActive);
    }
}

void SpeedLimitScheduler::recordSpeedSample(qint64 downBytesPerSec, qint64 upBytesPerSec) {
    if (m_downHistory.size() >= kMaxHistoryPoints) {
        m_downHistory.removeFirst();
    }
    if (m_upHistory.size() >= kMaxHistoryPoints) {
        m_upHistory.removeFirst();
    }
    m_downHistory.append(qMax<qint64>(0, downBytesPerSec));
    m_upHistory.append(qMax<qint64>(0, upBytesPerSec));
    emit historyChanged();
}

void SpeedLimitScheduler::clearHistory() {
    m_downHistory.fill(0, kMaxHistoryPoints);
    m_upHistory.fill(0, kMaxHistoryPoints);
    emit historyChanged();
}

QVariantList SpeedLimitScheduler::downSpeedHistory() const {
    QVariantList list;
    list.reserve(m_downHistory.size());
    for (qint64 v : m_downHistory) {
        list.append(QVariant::fromValue(static_cast<double>(v)));
    }
    return list;
}

QVariantList SpeedLimitScheduler::upSpeedHistory() const {
    QVariantList list;
    list.reserve(m_upHistory.size());
    for (qint64 v : m_upHistory) {
        list.append(QVariant::fromValue(static_cast<double>(v)));
    }
    return list;
}

qint64 SpeedLimitScheduler::peakHistorySpeed() const {
    qint64 peak = 0;
    for (qint64 v : m_downHistory) {
        peak = std::max(peak, v);
    }
    for (qint64 v : m_upHistory) {
        peak = std::max(peak, v);
    }
    return peak;
}
