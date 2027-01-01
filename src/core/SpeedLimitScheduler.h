#pragma once

#include <QObject>
#include <QTime>
#include <QTimer>
#include <QVariantList>
#include <QVector>

struct EffectiveSpeedLimits {
    qint64 downloadBytesPerSec = 0; // 0 = unlimited
    qint64 uploadBytesPerSec = 0;   // 0 = unlimited
    bool scheduleActive = false;

    bool operator==(const EffectiveSpeedLimits &other) const {
        return downloadBytesPerSec == other.downloadBytesPerSec &&
               uploadBytesPerSec == other.uploadBytesPerSec &&
               scheduleActive == other.scheduleActive;
    }
    bool operator!=(const EffectiveSpeedLimits &other) const {
        return !(*this == other);
    }
};

class SpeedLimitScheduler : public QObject {
    Q_OBJECT
public:
    static constexpr int kMaxHistoryPoints = 60;

    explicit SpeedLimitScheduler(QObject *parent = nullptr);

    void loadSettings();
    void saveSettings() const;

    int globalDownLimitKbps() const { return m_globalDownLimitKbps; }
    int globalUpLimitKbps() const { return m_globalUpLimitKbps; }
    bool scheduleEnabled() const { return m_scheduleEnabled; }
    int startMinutes() const { return m_startMinutes; }
    int endMinutes() const { return m_endMinutes; }
    int scheduledDownLimitKbps() const { return m_scheduledDownLimitKbps; }
    int scheduledUpLimitKbps() const { return m_scheduledUpLimitKbps; }

    void setGlobalLimitsKbps(int downKbps, int upKbps);
    void setScheduleConfig(bool enabled,
                           int startMinutes,
                           int endMinutes,
                           int scheduledDownKbps,
                           int scheduledUpKbps);

    static bool isMinuteInWindow(int currentMinute, int startMinute, int endMinute);
    static QString formatMinutesHHMM(int minutes);
    static int parseHHMM(const QString &hhmm, int fallbackMinutes);

    EffectiveSpeedLimits computeEffectiveLimits(const QTime &now = QTime::currentTime()) const;
    EffectiveSpeedLimits currentEffectiveLimits() const { return m_lastEffective; }
    bool isScheduleCurrentlyActive() const { return m_lastEffective.scheduleActive; }
    bool hasAnyActiveLimit() const {
        return m_lastEffective.downloadBytesPerSec > 0 || m_lastEffective.uploadBytesPerSec > 0;
    }
    QString summaryBadge() const;

    void startMonitoring();
    void stopMonitoring();
    void evaluateNow(bool forceEmit = false);

    // Real-time bandwidth curve history
    void recordSpeedSample(qint64 downBytesPerSec, qint64 upBytesPerSec);
    void clearHistory();
    QVariantList downSpeedHistory() const;
    QVariantList upSpeedHistory() const;
    qint64 peakHistorySpeed() const;

signals:
    void configChanged();
    void effectiveLimitsChanged(qint64 downloadBytesPerSec, qint64 uploadBytesPerSec, bool scheduleActive);
    void historyChanged();

private:
    int m_globalDownLimitKbps = 0;
    int m_globalUpLimitKbps = 0;
    bool m_scheduleEnabled = false;
    int m_startMinutes = 9 * 60;      // 09:00
    int m_endMinutes = 23 * 60;       // 23:00
    int m_scheduledDownLimitKbps = 2048; // 2 MB/s
    int m_scheduledUpLimitKbps = 512;    // 512 KB/s

    EffectiveSpeedLimits m_lastEffective;
    bool m_hasEvaluated = false;
    QTimer m_checkTimer;

    QVector<qint64> m_downHistory;
    QVector<qint64> m_upHistory;
};
