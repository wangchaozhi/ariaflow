#pragma once

#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>

struct RemoteNodeProfile {
    QString id;
    QString name;
    QString url;
    QString secret;
};

class NodeProfileManager : public QObject {
    Q_OBJECT
public:
    explicit NodeProfileManager(QObject *parent = nullptr);

    void load();
    void save() const;

    QList<RemoteNodeProfile> profiles() const { return m_profiles; }
    QVariantList toVariantList() const;

    RemoteNodeProfile findById(const QString &id) const;
    RemoteNodeProfile findByUrl(const QString &url) const;

    QString saveProfile(const QString &id,
                        const QString &name,
                        const QString &url,
                        const QString &secret);
    bool removeProfile(const QString &id);

    static QString normalizeRpcUrl(const QString &rawUrl);

signals:
    void profilesChanged();

private:
    QList<RemoteNodeProfile> m_profiles;
};
