#include "LibtorrentEngine.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <limits>

#ifdef ARIAFLOW_HAS_LIBTORRENT
#include <libtorrent/alert_types.hpp>
#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/create_torrent.hpp>
#include <libtorrent/download_priority.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/read_resume_data.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/session_params.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_handle.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>
#include <libtorrent/version.hpp>
#include <libtorrent/write_resume_data.hpp>
#include <chrono>
#include <sstream>
#include <vector>
#endif

namespace {

bool atomicWriteBytes(const QString &path, const char *data, qint64 size) {
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (size > 0 && f.write(data, size) != size) {
        f.cancelWriting();
        return false;
    }
    return f.commit();
}

} // namespace

struct LibtorrentEngine::Impl {
    QString baseDataDir;
    bool offlineTestMode = false;

#ifdef ARIAFLOW_HAS_LIBTORRENT
    std::unique_ptr<lt::session> session;
    QSet<QString> removingGids;
    QSet<QString> pausedGids;
    QSet<QString> completedGids;
    QSet<QString> metadataSavedGids;
    QHash<QString, QList<int>> pendingSelectedIndices;

    static QString hashToGid(const lt::info_hash_t &hashes) {
        std::ostringstream oss;
        oss << "lt:";
        if (hashes.has_v1()) {
            oss << hashes.v1;
        } else {
            oss << hashes.v2;
        }
        return QString::fromStdString(oss.str());
    }

    static QString buildMagnetUri(const lt::info_hash_t &hashes) {
        std::ostringstream oss;
        if (hashes.has_v1()) {
            oss << "magnet:?xt=urn:btih:" << hashes.v1;
        } else {
            oss << "magnet:?xt=urn:btmh:1220" << hashes.v2;
        }
        return QString::fromStdString(oss.str());
    }

    lt::torrent_handle findHandle(const QString &gid) const {
        if (!session) {
            return {};
        }
        for (const lt::torrent_handle &h : session->get_torrents()) {
            if (hashToGid(h.info_hashes()) == gid) {
                return h;
            }
        }
        return {};
    }

    QString resolvedBaseDir() const {
        if (!baseDataDir.isEmpty()) {
            QDir().mkpath(baseDataDir);
            return baseDataDir;
        }
        QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        if (dir.isEmpty()) {
            dir = QDir::homePath() + QStringLiteral("/.ariaflow");
        }
        QDir().mkpath(dir);
        return dir;
    }

    QString resumeDir() const {
        const QString dir = resolvedBaseDir() + QStringLiteral("/lt_resume");
        QDir().mkpath(dir);
        return dir;
    }

    static QString hashPartFromGid(const QString &gid) {
        return gid.startsWith(QStringLiteral("lt:")) ? gid.mid(3) : gid;
    }

    void saveTaskMeta(const QString &gid,
                      const QString &saveDir,
                      const QList<int> &selectedIndices,
                      const QStringList &trackers,
                      const QString &magnetUri,
                      bool paused,
                      bool completed,
                      const QByteArray &torrentBytes = QByteArray()) const {
        const QString hash = hashPartFromGid(gid);
        if (hash.isEmpty()) return;
        const QString dir = resumeDir();
        if (!torrentBytes.isEmpty()) {
            atomicWriteBytes(dir + QLatin1Char('/') + hash + QStringLiteral(".torrent"),
                             torrentBytes.constData(),
                             torrentBytes.size());
        }
        QJsonObject obj;
        obj.insert(QStringLiteral("saveDir"), saveDir);
        obj.insert(QStringLiteral("paused"), paused);
        obj.insert(QStringLiteral("completed"), completed);
        if (!magnetUri.isEmpty()) {
            obj.insert(QStringLiteral("magnetUri"), magnetUri);
        }
        QJsonArray idxArr;
        for (int idx : selectedIndices) {
            idxArr.append(idx);
        }
        obj.insert(QStringLiteral("selectedIndices"), idxArr);
        QJsonArray trArr;
        for (const QString &tr : trackers) {
            trArr.append(tr);
        }
        obj.insert(QStringLiteral("trackers"), trArr);

        const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        atomicWriteBytes(dir + QLatin1Char('/') + hash + QStringLiteral(".json"), json.constData(), json.size());
    }

    void updateTaskMetaField(const QString &gid, const QString &key, const QJsonValue &val) const {
        const QString path = resumeDir() + QLatin1Char('/') + hashPartFromGid(gid) + QStringLiteral(".json");
        QFile jf(path);
        if (!jf.open(QIODevice::ReadOnly)) return;
        QJsonObject obj = QJsonDocument::fromJson(jf.readAll()).object();
        jf.close();
        obj.insert(key, val);
        const QByteArray json = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        atomicWriteBytes(path, json.constData(), json.size());
    }

    void updateTaskMetaPaused(const QString &gid, bool paused) const {
        updateTaskMetaField(gid, QStringLiteral("paused"), paused);
    }

    void updateTaskMetaCompleted(const QString &gid, bool completed) const {
        updateTaskMetaField(gid, QStringLiteral("completed"), completed);
    }

    void updateTaskMetaSelected(const QString &gid, const QList<int> &selectedIndices) const {
        QJsonArray idxArr;
        for (int idx : selectedIndices) {
            idxArr.append(idx);
        }
        updateTaskMetaField(gid, QStringLiteral("selectedIndices"), idxArr);
    }

    void deleteTaskMeta(const QString &gid) const {
        const QString hash = hashPartFromGid(gid);
        if (hash.isEmpty()) return;
        const QString dir = resumeDir();
        QFile::remove(dir + QLatin1Char('/') + hash + QStringLiteral(".json"));
        QFile::remove(dir + QLatin1Char('/') + hash + QStringLiteral(".torrent"));
        QFile::remove(dir + QLatin1Char('/') + hash + QStringLiteral(".fastresume"));
    }

    void saveTorrentFileIfMissing(const QString &gid, const std::shared_ptr<const lt::torrent_info> &ti) {
        if (!ti || metadataSavedGids.contains(gid)) {
            return;
        }
        const QString hash = hashPartFromGid(gid);
        const QString torrentPath = resumeDir() + QLatin1Char('/') + hash + QStringLiteral(".torrent");
        if (QFileInfo::exists(torrentPath)) {
            metadataSavedGids.insert(gid);
            return;
        }
        try {
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
            lt::create_torrent ct(*ti);
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
            std::vector<char> buf;
            lt::bencode(std::back_inserter(buf), ct.generate());
            if (!buf.empty() && atomicWriteBytes(torrentPath, buf.data(), static_cast<qint64>(buf.size()))) {
                metadataSavedGids.insert(gid);
            }
        } catch (...) {
        }
    }

    void drainAlertsAndSaveResumeData(bool waitAll, int maxOutstanding = 0) {
        if (!session) return;
        int remaining = maxOutstanding;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(1200);
        do {
            std::vector<lt::alert *> alerts;
            session->pop_alerts(&alerts);
            for (lt::alert *a : alerts) {
                if (auto *rd = lt::alert_cast<lt::save_resume_data_alert>(a)) {
                    const QString gid = hashToGid(rd->handle.info_hashes());
                    if (!removingGids.contains(gid)) {
                        const auto buf = lt::write_resume_data_buf(rd->params);
                        const QString path = resumeDir() + QLatin1Char('/') + hashPartFromGid(gid) + QStringLiteral(".fastresume");
                        atomicWriteBytes(path, buf.data(), static_cast<qint64>(buf.size()));
                    }
                    if (remaining > 0) --remaining;
                } else if (lt::alert_cast<lt::save_resume_data_failed_alert>(a)) {
                    if (remaining > 0) --remaining;
                }
            }
            if (!waitAll || remaining <= 0) {
                break;
            }
            session->wait_for_alert(std::chrono::milliseconds(50));
        } while (std::chrono::steady_clock::now() < deadline);
    }

    static bool isTaskFinished(const lt::torrent_status &st) {
        return (st.is_finished || st.is_seeding) &&
               (st.total_wanted > 0 ? st.total_wanted_done >= st.total_wanted : st.has_metadata);
    }

    static void applyFilePriorities(const lt::torrent_handle &h,
                                    const std::shared_ptr<const lt::torrent_info> &ti,
                                    const QList<int> &selectedIndices1Based) {
        if (!h.is_valid() || !ti || selectedIndices1Based.isEmpty()) {
            return;
        }
        QSet<int> selectedSet;
        for (int idx : selectedIndices1Based) {
            selectedSet.insert(idx);
        }
        const int numFiles = ti->num_files();
        std::vector<lt::download_priority_t> prios(static_cast<size_t>(numFiles), lt::dont_download);
        for (int i = 0; i < numFiles; ++i) {
            if (selectedSet.contains(i + 1)) {
                prios[static_cast<size_t>(i)] = lt::default_priority;
            }
        }
        h.prioritize_files(prios);
    }
#endif
};

LibtorrentEngine::LibtorrentEngine(QObject *parent,
                                   const QString &dataDirOverride,
                                   bool offlineTestMode)
    : QObject(parent), m_impl(std::make_unique<Impl>()) {
    m_impl->baseDataDir = dataDirOverride.trimmed();
    m_impl->offlineTestMode = offlineTestMode;
#ifdef ARIAFLOW_HAS_LIBTORRENT
    lt::session_params sp;
    if (!offlineTestMode) {
        const QString statePath = m_impl->resolvedBaseDir() + QStringLiteral("/lt_session_state.bin");
        QFile stateFile(statePath);
        if (stateFile.open(QIODevice::ReadOnly)) {
            const QByteArray raw = stateFile.readAll();
            stateFile.close();
            if (!raw.isEmpty()) {
                try {
                    sp = lt::read_session_params(lt::span<const char>(raw.constData(), raw.size()),
                                                 lt::session::save_dht_state);
                } catch (const std::exception &e) {
                    qWarning() << "LibtorrentEngine: corrupted session state, resetting:" << e.what();
                    QFile::remove(statePath);
                    sp = lt::session_params{};
                }
            }
        }
    }

    lt::settings_pack &pack = sp.settings;
    pack.set_str(lt::settings_pack::user_agent, "qBittorrent/5.0.0");
    if (offlineTestMode) {
        pack.set_bool(lt::settings_pack::enable_dht, false);
        pack.set_bool(lt::settings_pack::enable_lsd, false);
        pack.set_bool(lt::settings_pack::enable_upnp, false);
        pack.set_bool(lt::settings_pack::enable_natpmp, false);
        pack.set_str(lt::settings_pack::listen_interfaces, "127.0.0.1:0");
    } else {
        pack.set_bool(lt::settings_pack::enable_dht, true);
        pack.set_bool(lt::settings_pack::enable_lsd, true);
        pack.set_bool(lt::settings_pack::enable_upnp, true);
        pack.set_bool(lt::settings_pack::enable_natpmp, true);
        pack.set_str(lt::settings_pack::dht_bootstrap_nodes,
                     "router.bittorrent.com:6881,router.utorrent.com:6881,dht.transmissionbt.com:6881,dht.aelitis.com:6881");
    }
    pack.set_bool(lt::settings_pack::enable_incoming_utp, true);
    pack.set_bool(lt::settings_pack::enable_outgoing_utp, true);
    pack.set_bool(lt::settings_pack::enable_incoming_tcp, true);
    pack.set_bool(lt::settings_pack::enable_outgoing_tcp, true);
    pack.set_int(lt::settings_pack::mixed_mode_algorithm, lt::settings_pack::prefer_tcp);
    pack.set_bool(lt::settings_pack::announce_to_all_trackers, true);
    pack.set_bool(lt::settings_pack::announce_to_all_tiers, true);
    pack.set_bool(lt::settings_pack::allow_multiple_connections_per_ip, true);
    pack.set_int(lt::settings_pack::connections_limit, 500);
    pack.set_int(lt::settings_pack::connection_speed, 60);
    pack.set_int(lt::settings_pack::max_out_request_queue, 1500);
    pack.set_int(lt::settings_pack::max_allowed_in_request_queue, 1500);
    pack.set_int(lt::settings_pack::request_queue_time, 3);
    pack.set_int(lt::settings_pack::send_buffer_watermark, 2 * 1024 * 1024);
    pack.set_int(lt::settings_pack::send_buffer_low_watermark, 512 * 1024);
    pack.set_int(lt::settings_pack::aio_threads, offlineTestMode ? 2 : 8);
    pack.set_int(lt::settings_pack::active_downloads, 8);
    pack.set_int(lt::settings_pack::active_seeds, 4);
    pack.set_int(lt::settings_pack::alert_mask, lt::alert_category::storage);

    m_impl->session = std::make_unique<lt::session>(std::move(sp));
#endif
}

LibtorrentEngine::~LibtorrentEngine() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (m_impl && m_impl->session) {
        if (!m_impl->offlineTestMode) {
            m_impl->session->pause();
            int outstanding = 0;
            for (const lt::torrent_handle &h : m_impl->session->get_torrents()) {
                if (!h.is_valid()) continue;
                const QString gid = Impl::hashToGid(h.info_hashes());
                if (m_impl->removingGids.contains(gid) || m_impl->completedGids.contains(gid)) {
                    continue;
                }
                if (h.need_save_resume_data()) {
                    h.save_resume_data(lt::torrent_handle::save_info_dict);
                    ++outstanding;
                }
            }
            if (outstanding > 0) {
                m_impl->drainAlertsAndSaveResumeData(true, outstanding);
            }
            try {
                const auto buf = lt::write_session_params_buf(
                    m_impl->session->session_state(lt::session::save_dht_state));
                atomicWriteBytes(m_impl->resolvedBaseDir() + QStringLiteral("/lt_session_state.bin"),
                                 buf.data(),
                                 static_cast<qint64>(buf.size()));
            } catch (...) {
            }
        }
    }
#endif
}

bool LibtorrentEngine::isAvailable() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    return true;
#else
    return false;
#endif
}

void LibtorrentEngine::setProxy(const QString &proxyUrl) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl || !m_impl->session) {
        return;
    }
    lt::settings_pack pack;
    const QString trimmed = proxyUrl.trimmed();
    if (trimmed.isEmpty()) {
        pack.set_int(lt::settings_pack::proxy_type, lt::settings_pack::none);
        pack.set_str(lt::settings_pack::proxy_hostname, "");
        pack.set_int(lt::settings_pack::proxy_port, 0);
        pack.set_str(lt::settings_pack::proxy_username, "");
        pack.set_str(lt::settings_pack::proxy_password, "");
        pack.set_bool(lt::settings_pack::proxy_hostnames, false);
        pack.set_bool(lt::settings_pack::proxy_peer_connections, false);
        pack.set_bool(lt::settings_pack::proxy_tracker_connections, false);
        m_impl->session->apply_settings(pack);
        return;
    }

    const QUrl url(trimmed, QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty() || url.port() <= 0) {
        return;
    }
    const QString scheme = url.scheme().toLower();
    const bool hasAuth = !url.userName().isEmpty() || !url.password().isEmpty();
    int proxyType = lt::settings_pack::none;
    if (scheme == QStringLiteral("socks5") || scheme == QStringLiteral("socks5h")) {
        proxyType = hasAuth ? lt::settings_pack::socks5_pw : lt::settings_pack::socks5;
    } else if (scheme == QStringLiteral("http") || scheme == QStringLiteral("https")) {
        proxyType = hasAuth ? lt::settings_pack::http_pw : lt::settings_pack::http;
    } else {
        return;
    }

    pack.set_int(lt::settings_pack::proxy_type, proxyType);
    pack.set_str(lt::settings_pack::proxy_hostname, url.host().toStdString());
    pack.set_int(lt::settings_pack::proxy_port, url.port());
    pack.set_str(lt::settings_pack::proxy_username, url.userName().toStdString());
    pack.set_str(lt::settings_pack::proxy_password, url.password().toStdString());
    pack.set_bool(lt::settings_pack::proxy_hostnames, true);
    pack.set_bool(lt::settings_pack::proxy_peer_connections, true);
    pack.set_bool(lt::settings_pack::proxy_tracker_connections, true);
    m_impl->session->apply_settings(pack);
#else
    Q_UNUSED(proxyUrl);
#endif
}

void LibtorrentEngine::setGlobalSpeedLimits(qint64 maxDownloadBytesPerSec, qint64 maxUploadBytesPerSec) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl || !m_impl->session) {
        return;
    }
    const qint64 maxInt = static_cast<qint64>(std::numeric_limits<int>::max());
    const int downLimit = static_cast<int>(qBound(qint64{0}, maxDownloadBytesPerSec, maxInt));
    const int upLimit = static_cast<int>(qBound(qint64{0}, maxUploadBytesPerSec, maxInt));
    lt::settings_pack pack;
    pack.set_int(lt::settings_pack::download_rate_limit, downLimit);
    pack.set_int(lt::settings_pack::upload_rate_limit, upLimit);
    m_impl->session->apply_settings(pack);
#else
    Q_UNUSED(maxDownloadBytesPerSec);
    Q_UNUSED(maxUploadBytesPerSec);
#endif
}

void LibtorrentEngine::addTrackers(const QStringList &trackers) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl || !m_impl->session || trackers.isEmpty()) {
        return;
    }
    for (lt::torrent_handle &h : m_impl->session->get_torrents()) {
        if (!h.is_valid()) continue;
        if (auto ti = h.torrent_file()) {
            if (ti->priv()) continue; // Never inject public trackers into private torrents
        }
        for (const QString &tr : trackers) {
            const QString cleaned = tr.trimmed();
            if (!cleaned.isEmpty()) {
                h.add_tracker(lt::announce_entry(cleaned.toStdString()));
            }
        }
    }
#else
    Q_UNUSED(trackers);
#endif
}

bool LibtorrentEngine::addTorrentBytes(const QByteArray &torrentBytes,
                                       const QString &saveDir,
                                       const QList<int> &selectedIndices1Based,
                                       const QStringList &extraTrackers,
                                       QString &errorOut,
                                       bool startPaused,
                                       bool persistMeta) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session || torrentBytes.isEmpty()) {
        errorOut = QStringLiteral("libtorrent 会话未初始化或种子数据为空");
        return false;
    }
    if (saveDir.trimmed().isEmpty()) {
        errorOut = QStringLiteral("保存目录不能为空");
        return false;
    }
    try {
        lt::error_code ec;
        auto ti = std::make_shared<lt::torrent_info>(torrentBytes.constData(), static_cast<int>(torrentBytes.size()), ec);
        if (ec) {
            errorOut = QString::fromStdString(ec.message());
            return false;
        }

        const QString gid = Impl::hashToGid(ti->info_hashes());
        if (lt::torrent_handle existing = m_impl->findHandle(gid); existing.is_valid()) {
            m_impl->removingGids.remove(gid);
            m_impl->completedGids.remove(gid);
            if (!selectedIndices1Based.isEmpty()) {
                Impl::applyFilePriorities(existing, ti, selectedIndices1Based);
                if (persistMeta) {
                    m_impl->updateTaskMetaSelected(gid, selectedIndices1Based);
                }
            }
            if (!startPaused) {
                resumeTask(gid);
            }
            return true;
        }

        QDir().mkpath(saveDir);
        lt::add_torrent_params params;

        // Load fastresume if available (avoids full re-hash on restart)
        const QString fastResumePath = m_impl->resumeDir() + QLatin1Char('/')
                                       + Impl::hashPartFromGid(gid) + QStringLiteral(".fastresume");
        QFile frFile(fastResumePath);
        if (frFile.open(QIODevice::ReadOnly)) {
            const QByteArray frBytes = frFile.readAll();
            frFile.close();
            if (!frBytes.isEmpty()) {
                lt::error_code frEc;
                lt::add_torrent_params loaded = lt::read_resume_data(
                    lt::span<const char>(frBytes.constData(), frBytes.size()), frEc);
                if (!frEc) {
                    params = std::move(loaded);
                }
            }
        }

        params.ti = ti;
        params.save_path = saveDir.toStdString();

        if (!selectedIndices1Based.isEmpty()) {
            const int numFiles = ti->num_files();
            QSet<int> selectedSet;
            for (int idx : selectedIndices1Based) {
                selectedSet.insert(idx);
            }
            params.file_priorities.resize(static_cast<size_t>(numFiles), lt::dont_download);
            for (int i = 0; i < numFiles; ++i) {
                if (selectedSet.contains(i + 1)) {
                    params.file_priorities[static_cast<size_t>(i)] = lt::default_priority;
                }
            }
        }

        if (!ti->priv()) {
            for (const QString &tr : extraTrackers) {
                const QString cleaned = tr.trimmed();
                if (!cleaned.isEmpty()) {
                    params.trackers.push_back(cleaned.toStdString());
                }
            }
        }

        if (startPaused) {
            params.flags |= lt::torrent_flags::paused;
            params.flags &= ~lt::torrent_flags::auto_managed;
            m_impl->pausedGids.insert(gid);
        } else {
            params.flags &= ~lt::torrent_flags::paused;
            params.flags |= lt::torrent_flags::auto_managed;
            m_impl->pausedGids.remove(gid);
        }

        m_impl->removingGids.remove(gid);
        m_impl->completedGids.remove(gid);
        m_impl->session->add_torrent(std::move(params));
        if (persistMeta) {
            m_impl->saveTaskMeta(gid, saveDir, selectedIndices1Based, extraTrackers, QString(), startPaused, false, torrentBytes);
            m_impl->metadataSavedGids.insert(gid);
        }
        return true;
    } catch (const std::exception &e) {
        errorOut = QString::fromUtf8(e.what());
        return false;
    }
#else
    Q_UNUSED(torrentBytes);
    Q_UNUSED(saveDir);
    Q_UNUSED(selectedIndices1Based);
    Q_UNUSED(extraTrackers);
    Q_UNUSED(startPaused);
    Q_UNUSED(persistMeta);
    errorOut = QStringLiteral("当前构建未启用 libtorrent");
    return false;
#endif
}

bool LibtorrentEngine::addMagnetUri(const QString &magnetUri,
                                    const QString &saveDir,
                                    const QStringList &extraTrackers,
                                    QString &errorOut,
                                    bool startPaused,
                                    const QList<int> &selectedIndices1Based,
                                    bool persistMeta) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session || magnetUri.trimmed().isEmpty()) {
        errorOut = QStringLiteral("磁力链接为空");
        return false;
    }
    if (saveDir.trimmed().isEmpty()) {
        errorOut = QStringLiteral("保存目录不能为空");
        return false;
    }
    try {
        lt::error_code ec;
        lt::add_torrent_params params = lt::parse_magnet_uri(magnetUri.trimmed().toStdString(), ec);
        if (ec) {
            errorOut = QString::fromStdString(ec.message());
            return false;
        }
        const QString gid = Impl::hashToGid(params.info_hashes);
        if (lt::torrent_handle existing = m_impl->findHandle(gid); existing.is_valid()) {
            m_impl->removingGids.remove(gid);
            m_impl->completedGids.remove(gid);
            if (!startPaused) {
                resumeTask(gid);
            }
            return true;
        }

        QDir().mkpath(saveDir);
        params.save_path = saveDir.toStdString();
        for (const QString &tr : extraTrackers) {
            const QString cleaned = tr.trimmed();
            if (!cleaned.isEmpty()) {
                params.trackers.push_back(cleaned.toStdString());
            }
        }

        if (startPaused) {
            params.flags |= lt::torrent_flags::paused;
            params.flags &= ~lt::torrent_flags::auto_managed;
            m_impl->pausedGids.insert(gid);
        } else {
            params.flags &= ~lt::torrent_flags::paused;
            params.flags |= lt::torrent_flags::auto_managed;
            m_impl->pausedGids.remove(gid);
        }

        if (!selectedIndices1Based.isEmpty()) {
            m_impl->pendingSelectedIndices.insert(gid, selectedIndices1Based);
        }

        m_impl->removingGids.remove(gid);
        m_impl->completedGids.remove(gid);
        m_impl->session->add_torrent(std::move(params));
        if (persistMeta) {
            m_impl->saveTaskMeta(gid, saveDir, selectedIndices1Based, extraTrackers, magnetUri.trimmed(), startPaused, false);
        }
        return true;
    } catch (const std::exception &e) {
        errorOut = QString::fromUtf8(e.what());
        return false;
    }
#else
    Q_UNUSED(magnetUri);
    Q_UNUSED(saveDir);
    Q_UNUSED(extraTrackers);
    Q_UNUSED(startPaused);
    Q_UNUSED(selectedIndices1Based);
    Q_UNUSED(persistMeta);
    errorOut = QStringLiteral("当前构建未启用 libtorrent");
    return false;
#endif
}

void LibtorrentEngine::pauseTask(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->pausedGids.insert(gid);
    m_impl->updateTaskMetaPaused(gid, true);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid()) {
        h.unset_flags(lt::torrent_flags::auto_managed);
        h.pause();
        if (!m_impl->offlineTestMode && h.need_save_resume_data()) {
            h.save_resume_data(lt::torrent_handle::save_info_dict);
        }
    }
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::resumeTask(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->pausedGids.remove(gid);
    m_impl->updateTaskMetaPaused(gid, false);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid()) {
        h.unset_flags(lt::torrent_flags::paused);
        h.set_flags(lt::torrent_flags::auto_managed);
        h.resume();
        if (!m_impl->offlineTestMode) {
            h.force_reannounce(0, -1, lt::torrent_handle::ignore_min_interval);
            h.force_dht_announce();
        }
    }
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::clearErrorAndResume(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid()) {
        h.clear_error();
    }
    resumeTask(gid);
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::removeTask(const QString &gid, bool deleteFiles) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->removingGids.insert(gid);
    m_impl->pausedGids.remove(gid);
    m_impl->completedGids.remove(gid);
    m_impl->metadataSavedGids.remove(gid);
    m_impl->pendingSelectedIndices.remove(gid);
    m_impl->deleteTaskMeta(gid);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid() && m_impl->session) {
        if (deleteFiles) {
            m_impl->session->remove_torrent(h, lt::session::delete_files);
        } else {
            m_impl->session->remove_torrent(h);
        }
    }
#else
    Q_UNUSED(gid);
    Q_UNUSED(deleteFiles);
#endif
}

void LibtorrentEngine::pauseAll() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) return;
    for (lt::torrent_handle &h : m_impl->session->get_torrents()) {
        if (!h.is_valid()) continue;
        const lt::torrent_status st = h.status();
        if (Impl::isTaskFinished(st)) {
            continue; // Do not move completed tasks into paused state
        }
        const QString gid = Impl::hashToGid(h.info_hashes());
        m_impl->pausedGids.insert(gid);
        m_impl->updateTaskMetaPaused(gid, true);
        h.unset_flags(lt::torrent_flags::auto_managed);
        h.pause();
    }
#endif
}

void LibtorrentEngine::resumeAll() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) return;
    for (lt::torrent_handle &h : m_impl->session->get_torrents()) {
        if (!h.is_valid()) continue;
        const lt::torrent_status st = h.status();
        if (Impl::isTaskFinished(st)) {
            continue;
        }
        const QString gid = Impl::hashToGid(h.info_hashes());
        m_impl->pausedGids.remove(gid);
        m_impl->updateTaskMetaPaused(gid, false);
        h.unset_flags(lt::torrent_flags::paused);
        h.set_flags(lt::torrent_flags::auto_managed);
        h.resume();
        if (!m_impl->offlineTestMode) {
            h.force_reannounce(0, -1, lt::torrent_handle::ignore_min_interval);
            h.force_dht_announce();
        }
    }
#endif
}

void LibtorrentEngine::selectFiles(const QString &gid, const QList<int> &selectedIndices1Based) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->updateTaskMetaSelected(gid, selectedIndices1Based);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (!h.is_valid()) return;
    auto ti = h.torrent_file();
    if (!ti) {
        m_impl->pendingSelectedIndices.insert(gid, selectedIndices1Based);
        return;
    }
    Impl::applyFilePriorities(h, ti, selectedIndices1Based);
    if (!m_impl->offlineTestMode && h.need_save_resume_data()) {
        h.save_resume_data(lt::torrent_handle::save_info_dict);
    }
#else
    Q_UNUSED(gid);
    Q_UNUSED(selectedIndices1Based);
#endif
}

void LibtorrentEngine::restoreSavedTasks() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) return;
    const QDir dir(m_impl->resumeDir());
    const QStringList jsonFiles = dir.entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const QString &fname : jsonFiles) {
        QFile jf(dir.filePath(fname));
        if (!jf.open(QIODevice::ReadOnly)) continue;
        const QJsonObject obj = QJsonDocument::fromJson(jf.readAll()).object();
        jf.close();

        if (obj.value(QStringLiteral("completed")).toBool(false)) {
            continue; // Already recorded in HistoryDatabase; avoid re-downloading if file was moved/deleted
        }

        const QString saveDir = obj.value(QStringLiteral("saveDir")).toString();
        if (saveDir.trimmed().isEmpty()) continue;
        const bool wasPaused = obj.value(QStringLiteral("paused")).toBool(false);
        const QString magnetUri = obj.value(QStringLiteral("magnetUri")).toString();

        QList<int> selectedIndices;
        for (const QJsonValue &v : obj.value(QStringLiteral("selectedIndices")).toArray()) {
            selectedIndices.append(v.toInt());
        }
        QStringList trackers;
        for (const QJsonValue &v : obj.value(QStringLiteral("trackers")).toArray()) {
            trackers.append(v.toString());
        }

        const QString base = QFileInfo(fname).completeBaseName();
        const QString torrentPath = dir.filePath(base + QStringLiteral(".torrent"));
        QString err;
        if (QFileInfo::exists(torrentPath)) {
            QFile tf(torrentPath);
            if (tf.open(QIODevice::ReadOnly)) {
                addTorrentBytes(tf.readAll(), saveDir, selectedIndices, trackers, err, wasPaused, false);
            }
        } else if (!magnetUri.isEmpty()) {
            addMagnetUri(magnetUri, saveDir, trackers, err, wasPaused, selectedIndices, false);
        }
    }
#endif
}

QList<DownloadTask> LibtorrentEngine::pollTasks(qint64 &outDownSpeed, qint64 &outUpSpeed) {
    outDownSpeed = 0;
    outUpSpeed = 0;
    QList<DownloadTask> result;
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) {
        return result;
    }
    m_impl->drainAlertsAndSaveResumeData(false);

    const auto handles = m_impl->session->get_torrents();
    result.reserve(static_cast<int>(handles.size()));

    for (const lt::torrent_handle &h : handles) {
        if (!h.is_valid()) continue;
        const QString gid = Impl::hashToGid(h.info_hashes());
        if (m_impl->removingGids.contains(gid)) {
            continue;
        }
        const lt::torrent_status st = h.status(lt::torrent_handle::query_pieces | lt::torrent_handle::query_name);

        DownloadTask t;
        t.gid = gid;
        t.protocol = QStringLiteral("BT");
        t.name = QString::fromStdString(st.name);
        if (t.name.isEmpty()) {
            t.name = QStringLiteral("BT-") + t.gid.mid(3, 10);
        }
        t.dir = QString::fromStdString(st.save_path);
        t.uri = Impl::buildMagnetUri(h.info_hashes());
        t.totalLength = st.total_wanted;
        t.completedLength = st.total_wanted_done;
        t.downloadSpeed = st.download_payload_rate;
        t.uploadSpeed = st.upload_payload_rate;
        t.connections = st.num_peers;

        const bool isFinished = Impl::isTaskFinished(st);
        const bool isPaused = m_impl->pausedGids.contains(gid) || static_cast<bool>(st.flags & lt::torrent_flags::paused);
        if (isPaused) {
            t.downloadSpeed = 0;
            t.uploadSpeed = 0;
        }
        outDownSpeed += t.downloadSpeed;
        outUpSpeed += t.uploadSpeed;

        if (st.errc) {
            t.status = QStringLiteral("error");
            t.errorMessage = QString::fromStdString(st.errc.message());
        } else if (isFinished) {
            t.status = QStringLiteral("complete");
            if (!m_impl->completedGids.contains(gid)) {
                m_impl->completedGids.insert(gid);
                m_impl->updateTaskMetaCompleted(gid, true);
            }
        } else if (isPaused) {
            t.status = QStringLiteral("paused");
        } else {
            t.status = QStringLiteral("active");
        }

        if (auto ti = h.torrent_file()) {
            // If this started as a magnet link, persist resolved .torrent & apply any pending file selections
            m_impl->saveTorrentFileIfMissing(gid, ti);
            if (m_impl->pendingSelectedIndices.contains(gid)) {
                const QList<int> pending = m_impl->pendingSelectedIndices.take(gid);
                Impl::applyFilePriorities(h, ti, pending);
            }

            t.numPieces = ti->num_pieces();
            // Aggregate piece completion density across 32 buckets (hex nibble 0..f)
            if (st.pieces.size() > 0) {
                QString bf;
                bf.reserve(32);
                const int totalPieces = st.pieces.size();
                for (int b = 0; b < 32; ++b) {
                    const int start = (b * totalPieces) / 32;
                    const int end = qMax(start + 1, ((b + 1) * totalPieces) / 32);
                    int have = 0;
                    for (int p = start; p < end && p < totalPieces; ++p) {
                        if (st.pieces.get_bit(lt::piece_index_t(p))) {
                            ++have;
                        }
                    }
                    const int span = qMax(1, qMin(end, totalPieces) - start);
                    const int nibble = qBound(0, (have * 15 + span / 2) / span, 15);
                    bf.append(QString::number(nibble, 16));
                }
                t.bitfield = bf;
            }

            const auto progresses = h.file_progress(lt::torrent_handle::piece_granularity);
            const auto prios = h.get_file_priorities();
#if LIBTORRENT_VERSION_NUM >= 20100
            const lt::file_storage &fs = ti->layout();
#else
            const lt::file_storage &fs = ti->files();
#endif
            const int nFiles = fs.num_files();
            t.files.reserve(nFiles);
            for (int i = 0; i < nFiles; ++i) {
                const lt::file_index_t fIdx(i);
                TaskFile tf;
                tf.index = i + 1;
                tf.path = QString::fromStdString(fs.file_path(fIdx));
                tf.name = QFileInfo(tf.path).fileName();
                if (tf.name.isEmpty()) tf.name = tf.path;
                tf.length = fs.file_size(fIdx);
                tf.completedLength = (i < static_cast<int>(progresses.size())) ? progresses[static_cast<size_t>(i)] : 0;
                tf.selected = (i < static_cast<int>(prios.size())) ? (prios[static_cast<size_t>(i)] != lt::dont_download) : true;
                t.files.append(tf);
            }
        }

        result.append(t);
    }
#endif
    return result;
}
