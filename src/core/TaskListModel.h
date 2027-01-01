#pragma once

#include <QAbstractListModel>
#include <QHash>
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
    Q_PROPERTY(int errorCount READ errorCount NOTIFY countsChanged)
    Q_PROPERTY(int downloadingCount READ downloadingCount NOTIFY countsChanged)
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

    int totalCount() const { return m_totalCount; }
    int activeCount() const { return m_activeCount; }
    int pausedCount() const { return m_pausedCount; }
    int completedCount() const { return m_completedCount; }
    int btCount() const { return m_btCount; }
    int errorCount() const { return m_errorCount; }
    int downloadingCount() const { return m_downloadingCount; }

signals:
    void countsChanged();
    void tasksRefreshed();

private:
    void rebuildVisible();
    void recomputeCounts();
    bool matchesFilter(const DownloadTask &task) const;
    static QString primaryFilePathFor(const DownloadTask &task);
    static QList<int> diffRoles(const DownloadTask &oldTask, const DownloadTask &newTask);

    QList<DownloadTask> m_allTasks;
    QHash<QString, int> m_gidToAllIndex;
    QList<DownloadTask> m_visibleTasks;
    QString m_filter{QStringLiteral("all")};
    QString m_searchQuery;

    int m_totalCount = 0;
    int m_activeCount = 0;
    int m_pausedCount = 0;
    int m_completedCount = 0;
    int m_btCount = 0;
    int m_errorCount = 0;
    int m_downloadingCount = 0;
};
