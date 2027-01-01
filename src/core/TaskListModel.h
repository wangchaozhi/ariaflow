#pragma once

#include <QAbstractListModel>
#include <QList>
#include <QString>

#include "DownloadTask.h"

class TaskListModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int totalCount READ totalCount NOTIFY countsChanged)
    Q_PROPERTY(int activeCount READ activeCount NOTIFY countsChanged)
    Q_PROPERTY(int pausedCount READ pausedCount NOTIFY countsChanged)
    Q_PROPERTY(int completedCount READ completedCount NOTIFY countsChanged)
    Q_PROPERTY(int btCount READ btCount NOTIFY countsChanged)
public:
    enum Roles {
        GidRole = Qt::UserRole + 1,
        NameRole,
        ProtocolRole,
        StatusRole,
        TotalLengthRole,
        CompletedLengthRole,
        DownloadSpeedRole,
        UploadSpeedRole,
        ConnectionsRole,
        ProgressRole,
        DirRole,
        UriRole,
        BitfieldRole,
        NumPiecesRole,
        ErrorMessageRole,
        PrimaryFilePathRole
    };

    explicit TaskListModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setAllTasks(const QList<DownloadTask> &tasks);
    void setFilter(const QString &filter);
    void setSearchQuery(const QString &query);

    Q_INVOKABLE QVariantMap taskByGid(const QString &gid) const;

    int totalCount() const { return m_allTasks.size(); }
    int activeCount() const;
    int pausedCount() const;
    int completedCount() const;
    int btCount() const;

signals:
    void countsChanged();

private:
    void rebuildVisible();
    bool matchesFilter(const DownloadTask &task) const;

    QList<DownloadTask> m_allTasks;
    QList<DownloadTask> m_visibleTasks;
    QString m_filter{QStringLiteral("all")};
    QString m_searchQuery;
};
