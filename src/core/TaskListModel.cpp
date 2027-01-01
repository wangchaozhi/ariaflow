#include "TaskListModel.h"

#include <QVariantMap>

TaskListModel::TaskListModel(QObject *parent)
    : QAbstractListModel(parent) {}

int TaskListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleTasks.size();
}

QVariant TaskListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_visibleTasks.size()) {
        return {};
    }
    const DownloadTask &t = m_visibleTasks.at(index.row());
    switch (role) {
    case GidRole: return t.gid;
    case NameRole: return t.name;
    case ProtocolRole: return t.protocol;
    case StatusRole: return t.status;
    case TotalLengthRole: return t.totalLength;
    case CompletedLengthRole: return t.completedLength;
    case DownloadSpeedRole: return t.downloadSpeed;
    case UploadSpeedRole: return t.uploadSpeed;
    case ConnectionsRole: return t.connections;
    case ProgressRole: return t.progress();
    case DirRole: return t.dir;
    case UriRole: return t.uri;
    case BitfieldRole: return t.bitfield;
    case NumPiecesRole: return t.numPieces;
    case ErrorMessageRole: return t.errorMessage;
    case PrimaryFilePathRole: {
        for (const TaskFile &f : t.files) {
            if (f.selected && !f.path.isEmpty()) {
                return f.path;
            }
        }
        return t.files.isEmpty() ? QString() : t.files.first().path;
    }
    default: return {};
    }
}

QHash<int, QByteArray> TaskListModel::roleNames() const {
    return {
        {GidRole, "gid"},
        {NameRole, "name"},
        {ProtocolRole, "protocol"},
        {StatusRole, "status"},
        {TotalLengthRole, "totalLength"},
        {CompletedLengthRole, "completedLength"},
        {DownloadSpeedRole, "downloadSpeed"},
        {UploadSpeedRole, "uploadSpeed"},
        {ConnectionsRole, "connections"},
        {ProgressRole, "progress"},
        {DirRole, "dir"},
        {UriRole, "uri"},
        {BitfieldRole, "bitfield"},
        {NumPiecesRole, "numPieces"},
        {ErrorMessageRole, "errorMessage"},
        {PrimaryFilePathRole, "primaryFilePath"}
    };
}

void TaskListModel::setAllTasks(const QList<DownloadTask> &tasks) {
    m_allTasks = tasks;
    rebuildVisible();
    emit countsChanged();
}

void TaskListModel::setFilter(const QString &filter) {
    if (m_filter == filter) {
        return;
    }
    m_filter = filter;
    rebuildVisible();
}

void TaskListModel::setSearchQuery(const QString &query) {
    const QString trimmed = query.trimmed();
    if (m_searchQuery == trimmed) {
        return;
    }
    m_searchQuery = trimmed;
    rebuildVisible();
}

QVariantMap TaskListModel::taskByGid(const QString &gid) const {
    for (const DownloadTask &t : m_allTasks) {
        if (t.gid == gid) {
            QVariantList fileList;
            fileList.reserve(t.files.size());
            for (const TaskFile &f : t.files) {
                fileList.append(QVariantMap{
                    {QStringLiteral("index"), f.index},
                    {QStringLiteral("name"), f.name},
                    {QStringLiteral("path"), f.path},
                    {QStringLiteral("length"), f.length},
                    {QStringLiteral("completedLength"), f.completedLength},
                    {QStringLiteral("progress"), f.progress()},
                    {QStringLiteral("selected"), f.selected}
                });
            }
            return {
                {QStringLiteral("gid"), t.gid},
                {QStringLiteral("name"), t.name},
                {QStringLiteral("protocol"), t.protocol},
                {QStringLiteral("status"), t.status},
                {QStringLiteral("totalLength"), t.totalLength},
                {QStringLiteral("completedLength"), t.completedLength},
                {QStringLiteral("downloadSpeed"), t.downloadSpeed},
                {QStringLiteral("uploadSpeed"), t.uploadSpeed},
                {QStringLiteral("connections"), t.connections},
                {QStringLiteral("progress"), t.progress()},
                {QStringLiteral("dir"), t.dir},
                {QStringLiteral("uri"), t.uri},
                {QStringLiteral("bitfield"), t.bitfield},
                {QStringLiteral("numPieces"), t.numPieces},
                {QStringLiteral("errorMessage"), t.errorMessage},
                {QStringLiteral("files"), fileList}
            };
        }
    }
    return {};
}

int TaskListModel::activeCount() const {
    int n = 0;
    for (const auto &t : m_allTasks) {
        if (t.status == QStringLiteral("active") || t.status == QStringLiteral("waiting")) {
            ++n;
        }
    }
    return n;
}

int TaskListModel::pausedCount() const {
    int n = 0;
    for (const auto &t : m_allTasks) {
        if (t.status == QStringLiteral("paused")) {
            ++n;
        }
    }
    return n;
}

int TaskListModel::completedCount() const {
    int n = 0;
    for (const auto &t : m_allTasks) {
        if (t.status == QStringLiteral("complete")) {
            ++n;
        }
    }
    return n;
}

int TaskListModel::btCount() const {
    int n = 0;
    for (const auto &t : m_allTasks) {
        if (t.protocol == QStringLiteral("BT")) {
            ++n;
        }
    }
    return n;
}

void TaskListModel::rebuildVisible() {
    QList<DownloadTask> nextVisible;
    nextVisible.reserve(m_allTasks.size());
    for (const auto &t : m_allTasks) {
        if (matchesFilter(t)) {
            nextVisible.append(t);
        }
    }

    bool sameStructure = (nextVisible.size() == m_visibleTasks.size());
    if (sameStructure) {
        for (int i = 0; i < nextVisible.size(); ++i) {
            if (nextVisible.at(i).gid != m_visibleTasks.at(i).gid) {
                sameStructure = false;
                break;
            }
        }
    }

    if (sameStructure) {
        m_visibleTasks = std::move(nextVisible);
        if (!m_visibleTasks.isEmpty()) {
            emit dataChanged(index(0, 0), index(m_visibleTasks.size() - 1, 0));
        }
        return;
    }

    beginResetModel();
    m_visibleTasks = std::move(nextVisible);
    endResetModel();
}

bool TaskListModel::matchesFilter(const DownloadTask &task) const {
    if (m_filter == QStringLiteral("active") && task.status != QStringLiteral("active") && task.status != QStringLiteral("waiting")) {
        return false;
    }
    if (m_filter == QStringLiteral("paused") && task.status != QStringLiteral("paused")) {
        return false;
    }
    if (m_filter == QStringLiteral("completed") && task.status != QStringLiteral("complete")) {
        return false;
    }
    if (m_filter == QStringLiteral("bt") && task.protocol != QStringLiteral("BT")) {
        return false;
    }
    if (!m_searchQuery.isEmpty()) {
        if (!task.name.contains(m_searchQuery, Qt::CaseInsensitive) &&
            !task.protocol.contains(m_searchQuery, Qt::CaseInsensitive)) {
            return false;
        }
    }
    return true;
}
