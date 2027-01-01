#include "ClipboardMonitor.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QUrl>

namespace {

bool defaultClipboardEnabled() {
#ifdef Q_OS_IOS
    // Avoid unsolicited iOS 16+ system paste banner until user opts in.
    return false;
#else
    return true;
#endif
}

} // namespace

ClipboardMonitor::ClipboardMonitor(QObject *parent)
    : QObject(parent) {
    QSettings settings;
    m_enabled = settings.value(QStringLiteral("clipboard/monitorEnabled"), defaultClipboardEnabled()).toBool();
}

void ClipboardMonitor::setEnabled(bool enabled) {
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    QSettings settings;
    settings.setValue(QStringLiteral("clipboard/monitorEnabled"), m_enabled);
    emit enabledChanged();
}

void ClipboardMonitor::start() {
    if (m_started) {
        return;
    }
    m_started = true;
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        // Record initial clipboard text so launching AriaFlow does not prompt on stale content
        if (m_enabled) {
            m_lastIgnoredText = cb->text().trimmed();
        }
        connect(cb, &QClipboard::dataChanged, this, [this]() {
            if (!m_enabled) {
                return;
            }
            checkNow();
        });
    }
}

void ClipboardMonitor::ignoreText(const QString &text) {
    const QString trimmed = text.trimmed();
    if (!trimmed.isEmpty()) {
        m_lastIgnoredText = trimmed;
        const QString extracted = extractDownloadableUrl(trimmed);
        if (!extracted.isEmpty()) {
            m_lastDetectedUrl = extracted;
        }
    }
}

void ClipboardMonitor::checkNow() {
    if (!m_enabled) {
        return;
    }
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        inspectText(cb->text());
    }
}

void ClipboardMonitor::inspectText(const QString &text) {
    const QString trimmed = text.trimmed();
    if (trimmed.isEmpty() || trimmed == m_lastIgnoredText) {
        return;
    }
    const QString candidate = extractDownloadableUrl(trimmed);
    if (candidate.isEmpty() || candidate == m_lastDetectedUrl) {
        return;
    }
    m_lastDetectedUrl = candidate;
    emit linkDetected(candidate);
}

bool ClipboardMonitor::isLikelyDownloadableHttpUrl(const QUrl &url) {
    if (!url.isValid() || url.host().isEmpty()) {
        return false;
    }
    const QString path = url.path().toLower();
    if (path.isEmpty() || path == QStringLiteral("/")) {
        return false;
    }

    // Known direct-download release patterns (e.g. GitHub / GitLab / SourceForge releases)
    if (path.contains(QStringLiteral("/releases/download/")) ||
        path.contains(QStringLiteral("/archive/refs/"))) {
        return true;
    }

    static const QSet<QString> kExtensions = {
        QStringLiteral("zip"),  QStringLiteral("rar"),  QStringLiteral("7z"),
        QStringLiteral("tar"),  QStringLiteral("gz"),   QStringLiteral("tgz"),
        QStringLiteral("bz2"),  QStringLiteral("xz"),   QStringLiteral("zst"),
        QStringLiteral("iso"),  QStringLiteral("img"),  QStringLiteral("dmg"),
        QStringLiteral("pkg"),  QStringLiteral("exe"),  QStringLiteral("msi"),
        QStringLiteral("msix"), QStringLiteral("apk"),  QStringLiteral("ipa"),
        QStringLiteral("deb"),  QStringLiteral("rpm"),  QStringLiteral("appimage"),
        QStringLiteral("mp4"),  QStringLiteral("mkv"),  QStringLiteral("avi"),
        QStringLiteral("mov"),  QStringLiteral("webm"), QStringLiteral("flv"),
        QStringLiteral("mp3"),  QStringLiteral("flac"), QStringLiteral("wav"),
        QStringLiteral("aac"),  QStringLiteral("ogg"),  QStringLiteral("m4a"),
        QStringLiteral("pdf"),  QStringLiteral("epub"), QStringLiteral("torrent"),
        QStringLiteral("bin"),  QStringLiteral("whl"),  QStringLiteral("jar"),
        QStringLiteral("vsix"), QStringLiteral("crx"),  QStringLiteral("xpi")
    };

    const int slashIdx = path.lastIndexOf(QLatin1Char('/'));
    const QString fileName = slashIdx >= 0 ? path.mid(slashIdx + 1) : path;
    const int dotIdx = fileName.lastIndexOf(QLatin1Char('.'));
    if (dotIdx <= 0 || dotIdx == fileName.size() - 1) {
        return false;
    }
    const QString ext = fileName.mid(dotIdx + 1);
    return kExtensions.contains(ext);
}

QString ClipboardMonitor::extractDownloadableUrl(const QString &rawText) {
    const QString trimmed = rawText.trimmed();
    if (trimmed.isEmpty() || trimmed.size() > 4096) {
        return {};
    }

    // Ignore multiline prose; accept single-line URLs only
    if (trimmed.contains(QLatin1Char('\n')) || trimmed.contains(QLatin1Char('\r'))) {
        return {};
    }
    if (trimmed.contains(QLatin1Char(' ')) || trimmed.contains(QLatin1Char('\t'))) {
        return {};
    }

    // Magnet links
    if (trimmed.startsWith(QStringLiteral("magnet:?"), Qt::CaseInsensitive)) {
        static const QRegularExpression reMagnet(
            QStringLiteral("xt=urn:(btih|btmh):[0-9a-zA-Z]{20,}"),
            QRegularExpression::CaseInsensitiveOption);
        if (reMagnet.match(trimmed).hasMatch()) {
            return trimmed;
        }
        return {};
    }

    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()) {
        return {};
    }
    const QString scheme = url.scheme().toLower();
    if (scheme == QStringLiteral("ftp") || scheme == QStringLiteral("ftps")) {
        return url.toString();
    }
    if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) {
        if (isLikelyDownloadableHttpUrl(url)) {
            return url.toString();
        }
    }
    return {};
}
