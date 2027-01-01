#include "TaskListModel.h"

#include <QSet>
#include <QVariantMap>

TaskListModel::TaskListModel(QObject *parent)
    : QAbstractListModel(parent) {}

int TaskListModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) {
        return 0;
    }
    return m_visibleTasks.size();
}

QString TaskListModel::primaryFilePathFor(const DownloadTask &t) {
    for (const TaskFile &f : t.files) {
        if (f.selected && !f.path.isEmpty()) {
            return f.path;
        }
    }
    return t.files.isEmpty() ? QString() : t.files.first().path;
}

QVariant TaskListModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.column() != 0 || index.row() < 0 || index.row() >= m_visibleTasks.size()) {
        return {};
    }
    const DownloadTask &t = m_visibleTasks.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case NameRole: return t.name;
    case GidRole: return t.gid;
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
    case PrimaryFilePathRole: return primaryFilePathFor(t);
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

void TaskListModel::recomputeCounts() {
    const int nextTotal = m_allTasks.size();
    int nextActive = 0;
    int nextPaused = 0;
    int nextCompleted = 0;
    int nextBt = 0;
    int nextError = 0;
    int nextDownloading = 0;

    for (const auto &t : m_allTasks) {
        if (t.status == QStringLiteral("active") || t.status == QStringLiteral("waiting")) {
            ++nextActive;
            ++nextDownloading;
        } else if (t.status == QStringLiteral("paused")) {
            ++nextPaused;
            ++nextDownloading;
        } else if (t.status == QStringLiteral("complete")) {
            ++nextCompleted;
        } else if (t.status == QStringLiteral("error")) {
            ++nextError;
            ++nextDownloading;
        }
        if (t.protocol == QStringLiteral("BT")) {
            ++nextBt;
        }
    }

    if (nextTotal != m_totalCount ||
        nextActive != m_activeCount ||
        nextPaused != m_pausedCount ||
        nextCompleted != m_completedCount ||
        nextBt != m_btCount ||
        nextError != m_errorCount ||
        nextDownloading != m_downloadingCount) {
        m_totalCount = nextTotal;
        m_activeCount = nextActive;
        m_pausedCount = nextPaused;
        m_completedCount = nextCompleted;
        m_btCount = nextBt;
        m_errorCount = nextError;
        m_downloadingCount = nextDownloading;
        emit countsChanged();
    }
}

void TaskListModel::setAllTasks(const QList<DownloadTask> &tasks) {
    const bool unchanged = (m_allTasks == tasks);
    if (unchanged) {
        return;
    }

    m_allTasks = tasks;
    m_gidToAllIndex.clear();
    m_gidToAllIndex.reserve(m_allTasks.size());
    for (int i = 0; i < m_allTasks.size(); ++i) {
        m_gidToAllIndex.insert(m_allTasks.at(i).gid, i);
    }

    rebuildVisible();
    recomputeCounts();
    emit tasksRefreshed();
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
    const auto it = m_gidToAllIndex.constFind(gid);
    if (it == m_gidToAllIndex.cend()) {
        return {};
    }
    const DownloadTask &t = m_allTasks.at(it.value());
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

QList<int> TaskListModel::diffRoles(const DownloadTask &oldTask, const DownloadTask &newTask) {
    QList<int> roles;
    if (oldTask.name != newTask.name) {
        roles.append(NameRole);
        roles.append(Qt::DisplayRole);
    }
    if (oldTask.protocol != newTask.protocol) roles.append(ProtocolRole);
    if (oldTask.status != newTask.status) roles.append(StatusRole);
    if (oldTask.totalLength != newTask.totalLength) roles.append(TotalLengthRole);
    if (oldTask.completedLength != newTask.completedLength) roles.append(CompletedLengthRole);
    if (oldTask.downloadSpeed != newTask.downloadSpeed) roles.append(DownloadSpeedRole);
    if (oldTask.uploadSpeed != newTask.uploadSpeed) roles.append(UploadSpeedRole);
    if (oldTask.connections != newTask.connections) roles.append(ConnectionsRole);
    if (!qFuzzyCompare(oldTask.progress() + 1.0, newTask.progress() + 1.0)) roles.append(ProgressRole);
    if (oldTask.dir != newTask.dir) roles.append(DirRole);
    if (oldTask.uri != newTask.uri) roles.append(UriRole);
    if (oldTask.bitfield != newTask.bitfield) roles.append(BitfieldRole);
    if (oldTask.numPieces != newTask.numPieces) roles.append(NumPiecesRole);
    if (oldTask.errorMessage != newTask.errorMessage) roles.append(ErrorMessageRole);
    if (primaryFilePathFor(oldTask) != primaryFilePathFor(newTask)) roles.append(PrimaryFilePathRole);
    return roles;
}

void TaskListModel::rebuildVisible() {
    QList<DownloadTask> nextVisible;
    nextVisible.reserve(m_allTasks.size());
    QSet<QString> nextGids;
    nextGids.reserve(m_allTasks.size());
    for (const auto &t : m_allTasks) {
        if (matchesFilter(t) && !nextGids.contains(t.gid)) {
            nextGids.insert(t.gid);
            nextVisible.append(t);
        }
    }

    // 1. Remove rows no longer visible (iterate backwards to keep indices stable)
    for (int i = m_visibleTasks.size() - 1; i >= 0; --i) {
        if (!nextGids.contains(m_visibleTasks.at(i).gid)) {
            beginRemoveRows(QModelIndex(), i, i);
            m_visibleTasks.removeAt(i);
            endRemoveRows();
        }
    }

    // 2. Insert, move, or update rows in place
    for (int targetIdx = 0; targetIdx < nextVisible.size(); ++targetIdx) {
        const DownloadTask &nextTask = nextVisible.at(targetIdx);
        int curIdx = -1;
        for (int j = targetIdx; j < m_visibleTasks.size(); ++j) {
            if (m_visibleTasks.at(j).gid == nextTask.gid) {
                curIdx = j;
                break;
            }
        }

        if (curIdx < 0) {
            beginInsertRows(QModelIndex(), targetIdx, targetIdx);
            m_visibleTasks.insert(targetIdx, nextTask);
            endInsertRows();
            continue;
        }

        if (curIdx != targetIdx) {
            beginMoveRows(QModelIndex(), curIdx, curIdx, QModelIndex(), targetIdx);
            m_visibleTasks.move(curIdx, targetIdx);
            endMoveRows();
        }

        if (m_visibleTasks.at(targetIdx) != nextTask) {
            const QList<int> changed = diffRoles(m_visibleTasks.at(targetIdx), nextTask);
            m_visibleTasks[targetIdx] = nextTask;
            if (!changed.isEmpty()) {
                const QModelIndex idx = index(targetIdx, 0);
                emit dataChanged(idx, idx, changed);
            }
        }
    }
}

bool TaskListModel::matchesFilter(const DownloadTask &task) const {
    if (m_filter == QStringLiteral("active") && task.status != QStringLiteral("active") && task.status != QStringLiteral("waiting")) {
        return false;
    }
    if (m_filter == QStringLiteral("downloading") &&
        task.status != QStringLiteral("active") &&
        task.status != QStringLiteral("waiting") &&
        task.status != QStringLiteral("paused") &&
        task.status != QStringLiteral("error")) {
        return false;
    }
    if (m_filter == QStringLiteral("paused") && task.status != QStringLiteral("paused")) {
        return false;
    }
    if (m_filter == QStringLiteral("completed") && task.status != QStringLiteral("complete")) {
        return false;
    }
    if (m_filter == QStringLiteral("error") && task.status != QStringLiteral("error")) {
        return false;
    }
    if (m_filter == QStringLiteral("bt") && task.protocol != QStringLiteral("BT")) {
        return false;
    }
    if (!m_searchQuery.isEmpty()) {
        if (!task.name.contains(m_searchQuery, Qt::CaseInsensitive) &&
            !task.protocol.contains(m_searchQuery, Qt::CaseInsensitive) &&
            !task.uri.contains(m_searchQuery, Qt::CaseInsensitive)) {
            return false;
        }
    }
    return true;
}
