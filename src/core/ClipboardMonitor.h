#pragma once

#include <QObject>
#include <QString>

class ClipboardMonitor : public QObject {
    Q_OBJECT
public:
    explicit ClipboardMonitor(QObject *parent = nullptr);

    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);

    void start();
    void ignoreText(const QString &text);
    void checkNow();

    static QString extractDownloadableUrl(const QString &rawText);
    static bool isLikelyDownloadableHttpUrl(const QUrl &url);

signals:
    void enabledChanged();
    void linkDetected(const QString &url);

private:
    void inspectText(const QString &text);

    bool m_enabled = true;
    bool m_started = false;
    QString m_lastIgnoredText;
    QString m_lastDetectedUrl;
};
