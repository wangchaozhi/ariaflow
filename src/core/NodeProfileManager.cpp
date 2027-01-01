#include "NodeProfileManager.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSettings>
#include <QUrl>
#include <QUuid>
#include <algorithm>

NodeProfileManager::NodeProfileManager(QObject *parent)
    : QObject(parent) {
}

QString NodeProfileManager::normalizeRpcUrl(const QString &rawUrl) {
    QString cleaned = rawUrl.trimmed();
    if (cleaned.isEmpty()) {
        return {};
    }
    if (!cleaned.contains(QStringLiteral("://"))) {
        cleaned = QStringLiteral("http://") + cleaned;
    }
    QUrl parsed(cleaned, QUrl::StrictMode);
    if (!parsed.isValid() || parsed.host().isEmpty()) {
        return {};
    }
    const QString scheme = parsed.scheme().toLower();
    if (scheme != QStringLiteral("http") && scheme != QStringLiteral("https")) {
        return {};
    }
    if (parsed.path().isEmpty() || parsed.path() == QStringLiteral("/")) {
        parsed.setPath(QStringLiteral("/jsonrpc"));
    }
    return parsed.toString();
}

void NodeProfileManager::load() {
    m_profiles.clear();
    QSettings settings;
    const QByteArray rawJson = settings.value(QStringLiteral("nodes/profilesJson")).toByteArray();
    if (!rawJson.isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(rawJson);
        if (doc.isArray()) {
            const QJsonArray arr = doc.array();
            for (const QJsonValue &val : arr) {
                const QJsonObject obj = val.toObject();
                RemoteNodeProfile p;
                p.id = obj.value(QStringLiteral("id")).toString().trimmed();
                p.name = obj.value(QStringLiteral("name")).toString().trimmed();
                p.url = normalizeRpcUrl(obj.value(QStringLiteral("url")).toString());
                p.secret = obj.value(QStringLiteral("secret")).toString();
                if (!p.id.isEmpty() && !p.url.isEmpty()) {
                    if (p.name.isEmpty()) {
                        p.name = QUrl(p.url).host();
                    }
                    m_profiles.append(p);
                }
            }
        }
    }

    // Migrate legacy v0.1.0 remote/url & remote/secret if no profiles exist yet
    if (m_profiles.isEmpty()) {
        const QString legacyUrl = normalizeRpcUrl(settings.value(QStringLiteral("remote/url")).toString());
        const QString legacySecret = settings.value(QStringLiteral("remote/secret")).toString();
        if (!legacyUrl.isEmpty()) {
            RemoteNodeProfile p;
            p.id = QStringLiteral("remote-default");
            p.name = QStringLiteral("远程 NAS (") + QUrl(legacyUrl).host() + QLatin1Char(')');
            p.url = legacyUrl;
            p.secret = legacySecret;
            m_profiles.append(p);
            save();
        }
    }

    emit profilesChanged();
}

void NodeProfileManager::save() const {
    QJsonArray arr;
    for (const RemoteNodeProfile &p : m_profiles) {
        QJsonObject obj;
        obj.insert(QStringLiteral("id"), p.id);
        obj.insert(QStringLiteral("name"), p.name);
        obj.insert(QStringLiteral("url"), p.url);
        obj.insert(QStringLiteral("secret"), p.secret);
        arr.append(obj);
    }
    QSettings settings;
    settings.setValue(QStringLiteral("nodes/profilesJson"),
                      QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

QVariantList NodeProfileManager::toVariantList() const {
    QVariantList list;
    list.reserve(m_profiles.size());
    for (const RemoteNodeProfile &p : m_profiles) {
        list.append(QVariantMap{
            {QStringLiteral("id"), p.id},
            {QStringLiteral("name"), p.name},
            {QStringLiteral("url"), p.url},
            {QStringLiteral("secret"), p.secret},
            {QStringLiteral("hasSecret"), !p.secret.isEmpty()}
        });
    }
    return list;
}

RemoteNodeProfile NodeProfileManager::findById(const QString &id) const {
    for (const RemoteNodeProfile &p : m_profiles) {
        if (p.id == id) {
            return p;
        }
    }
    return {};
}

RemoteNodeProfile NodeProfileManager::findByUrl(const QString &url) const {
    const QString norm = normalizeRpcUrl(url);
    for (const RemoteNodeProfile &p : m_profiles) {
        if (p.url.compare(norm, Qt::CaseInsensitive) == 0) {
            return p;
        }
    }
    return {};
}

QString NodeProfileManager::saveProfile(const QString &id,
                                        const QString &name,
                                        const QString &url,
                                        const QString &secret) {
    const QString normUrl = normalizeRpcUrl(url);
    if (normUrl.isEmpty()) {
        return {};
    }
    QString finalName = name.trimmed();
    if (finalName.isEmpty()) {
        finalName = QUrl(normUrl).host();
    }

    QString targetId = id.trimmed();
    if (!targetId.isEmpty() && targetId != QStringLiteral("local")) {
        for (RemoteNodeProfile &p : m_profiles) {
            if (p.id == targetId) {
                p.name = finalName;
                p.url = normUrl;
                p.secret = secret.trimmed();
                save();
                emit profilesChanged();
                return p.id;
            }
        }
    }

    // Reuse existing profile if exact URL matches and no explicit id was given
    if (targetId.isEmpty()) {
        for (RemoteNodeProfile &p : m_profiles) {
            if (p.url.compare(normUrl, Qt::CaseInsensitive) == 0) {
                p.name = finalName;
                p.secret = secret.trimmed();
                save();
                emit profilesChanged();
                return p.id;
            }
        }
        targetId = QStringLiteral("node-") + QUuid::createUuid().toString(QUuid::Id128).left(10);
    }

    RemoteNodeProfile created;
    created.id = targetId;
    created.name = finalName;
    created.url = normUrl;
    created.secret = secret.trimmed();
    m_profiles.append(created);
    save();
    emit profilesChanged();
    return created.id;
}

bool NodeProfileManager::removeProfile(const QString &id) {
    const auto oldSize = m_profiles.size();
    m_profiles.erase(std::remove_if(m_profiles.begin(), m_profiles.end(),
                                    [&id](const RemoteNodeProfile &p) { return p.id == id; }),
                     m_profiles.end());
    if (m_profiles.size() == oldSize) {
        return false;
    }
    save();
    emit profilesChanged();
    return true;
}
