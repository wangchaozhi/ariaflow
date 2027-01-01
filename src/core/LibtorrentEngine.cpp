#include "LibtorrentEngine.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QStandardPaths>

#ifdef ARIAFLOW_HAS_LIBTORRENT
#include <libtorrent/add_torrent_params.hpp>
#include <libtorrent/bencode.hpp>
#include <libtorrent/download_priority.hpp>
#include <libtorrent/magnet_uri.hpp>
#include <libtorrent/session.hpp>
#include <libtorrent/session_params.hpp>
#include <libtorrent/settings_pack.hpp>
#include <libtorrent/torrent_handle.hpp>
#include <libtorrent/torrent_info.hpp>
#include <libtorrent/torrent_status.hpp>
#include <sstream>
#include <iomanip>
#endif

struct LibtorrentEngine::Impl {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    std::unique_ptr<lt::session> session;
    QSet<QString> removingGids;
    QSet<QString> pausedGids;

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
#endif
};

LibtorrentEngine::LibtorrentEngine(QObject *parent)
    : QObject(parent), m_impl(std::make_unique<Impl>()) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    lt::session_params sp;
    const QString statePath = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)
                              + QStringLiteral("/lt_session_state.bin");
    QFile stateFile(statePath);
    if (stateFile.open(QIODevice::ReadOnly)) {
        const QByteArray raw = stateFile.readAll();
        if (!raw.isEmpty()) {
            sp = lt::read_session_params(lt::span<const char>(raw.constData(), raw.size()),
                                         lt::session::save_dht_state);
        }
    }

    lt::settings_pack &pack = sp.settings;
    pack.set_str(lt::settings_pack::user_agent, "qBittorrent/5.0.0");
    pack.set_bool(lt::settings_pack::enable_dht, true);
    pack.set_bool(lt::settings_pack::enable_lsd, true);
    pack.set_bool(lt::settings_pack::enable_upnp, true);
    pack.set_bool(lt::settings_pack::enable_natpmp, true);
    pack.set_bool(lt::settings_pack::enable_incoming_utp, true);
    pack.set_bool(lt::settings_pack::enable_outgoing_utp, true);
    pack.set_bool(lt::settings_pack::enable_incoming_tcp, true);
    pack.set_bool(lt::settings_pack::enable_outgoing_tcp, true);
    // Prefer TCP throughput while still keeping uTP for NAT traversal
    pack.set_int(lt::settings_pack::mixed_mode_algorithm, lt::settings_pack::prefer_tcp);
    // Announce concurrently to all trackers across all tiers for maximum peer discovery
    pack.set_bool(lt::settings_pack::announce_to_all_trackers, true);
    pack.set_bool(lt::settings_pack::announce_to_all_tiers, true);
    pack.set_bool(lt::settings_pack::allow_multiple_connections_per_ip, true);
    pack.set_str(lt::settings_pack::dht_bootstrap_nodes,
                 "router.bittorrent.com:6881,router.utorrent.com:6881,dht.transmissionbt.com:6881,dht.aelitis.com:6881");
    pack.set_int(lt::settings_pack::connections_limit, 500);
    pack.set_int(lt::settings_pack::connection_speed, 60);
    pack.set_int(lt::settings_pack::max_out_request_queue, 1500);
    pack.set_int(lt::settings_pack::max_allowed_in_request_queue, 1500);
    pack.set_int(lt::settings_pack::request_queue_time, 3);
    pack.set_int(lt::settings_pack::send_buffer_watermark, 2 * 1024 * 1024);
    pack.set_int(lt::settings_pack::send_buffer_low_watermark, 512 * 1024);
    pack.set_int(lt::settings_pack::aio_threads, 8);
    pack.set_int(lt::settings_pack::active_downloads, 8);
    pack.set_int(lt::settings_pack::active_seeds, 4);
    pack.set_int(lt::settings_pack::alert_mask, 0);

    m_impl->session = std::make_unique<lt::session>(std::move(sp));
#endif
}

LibtorrentEngine::~LibtorrentEngine() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (m_impl && m_impl->session) {
        const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(dataDir);
        const auto buf = lt::write_session_params_buf(m_impl->session->session_state(lt::session::save_dht_state));
        QFile stateFile(dataDir + QStringLiteral("/lt_session_state.bin"));
        if (stateFile.open(QIODevice::WriteOnly)) {
            stateFile.write(buf.data(), static_cast<qint64>(buf.size()));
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

bool LibtorrentEngine::addTorrentBytes(const QByteArray &torrentBytes,
                                       const QString &saveDir,
                                       const QList<int> &selectedIndices1Based,
                                       const QStringList &extraTrackers,
                                       QString &errorOut) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session || torrentBytes.isEmpty()) {
        errorOut = QStringLiteral("libtorrent 会话未初始化或种子数据为空");
        return false;
    }
    try {
        lt::error_code ec;
        auto ti = std::make_shared<lt::torrent_info>(torrentBytes.constData(), static_cast<int>(torrentBytes.size()), ec);
        if (ec) {
            errorOut = QString::fromStdString(ec.message());
            return false;
        }

        QDir().mkpath(saveDir);
        lt::add_torrent_params params;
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

        for (const QString &tr : extraTrackers) {
            const QString cleaned = tr.trimmed();
            if (!cleaned.isEmpty()) {
                params.trackers.push_back(cleaned.toStdString());
            }
        }

        m_impl->removingGids.remove(Impl::hashToGid(ti->info_hashes()));
        m_impl->pausedGids.remove(Impl::hashToGid(ti->info_hashes()));
        m_impl->session->add_torrent(std::move(params));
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
    errorOut = QStringLiteral("当前构建未启用 libtorrent");
    return false;
#endif
}

bool LibtorrentEngine::addMagnetUri(const QString &magnetUri,
                                    const QString &saveDir,
                                    const QStringList &extraTrackers,
                                    QString &errorOut) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session || magnetUri.trimmed().isEmpty()) {
        errorOut = QStringLiteral("磁力链接为空");
        return false;
    }
    try {
        lt::error_code ec;
        lt::add_torrent_params params = lt::parse_magnet_uri(magnetUri.trimmed().toStdString(), ec);
        if (ec) {
            errorOut = QString::fromStdString(ec.message());
            return false;
        }
        QDir().mkpath(saveDir);
        params.save_path = saveDir.toStdString();
        for (const QString &tr : extraTrackers) {
            const QString cleaned = tr.trimmed();
            if (!cleaned.isEmpty()) {
                params.trackers.push_back(cleaned.toStdString());
            }
        }
        m_impl->removingGids.remove(Impl::hashToGid(params.info_hashes));
        m_impl->pausedGids.remove(Impl::hashToGid(params.info_hashes));
        m_impl->session->add_torrent(std::move(params));
        return true;
    } catch (const std::exception &e) {
        errorOut = QString::fromUtf8(e.what());
        return false;
    }
#else
    Q_UNUSED(magnetUri);
    Q_UNUSED(saveDir);
    Q_UNUSED(extraTrackers);
    errorOut = QStringLiteral("当前构建未启用 libtorrent");
    return false;
#endif
}

void LibtorrentEngine::pauseTask(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->pausedGids.insert(gid);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid()) {
        h.unset_flags(lt::torrent_flags::auto_managed);
        h.pause();
    }
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::resumeTask(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->pausedGids.remove(gid);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid()) {
        h.unset_flags(lt::torrent_flags::paused);
        h.set_flags(lt::torrent_flags::auto_managed);
        h.resume();
        h.force_reannounce(0, -1, lt::torrent_handle::ignore_min_interval | lt::torrent_handle::high_priority);
        h.force_dht_announce();
    }
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::removeTask(const QString &gid) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    m_impl->removingGids.insert(gid);
    m_impl->pausedGids.remove(gid);
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (h.is_valid() && m_impl->session) {
        m_impl->session->remove_torrent(h);
    }
#else
    Q_UNUSED(gid);
#endif
}

void LibtorrentEngine::pauseAll() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) return;
    for (lt::torrent_handle &h : m_impl->session->get_torrents()) {
        m_impl->pausedGids.insert(Impl::hashToGid(h.info_hashes()));
        h.unset_flags(lt::torrent_flags::auto_managed);
        h.pause();
    }
#endif
}

void LibtorrentEngine::resumeAll() {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    if (!m_impl->session) return;
    m_impl->pausedGids.clear();
    for (lt::torrent_handle &h : m_impl->session->get_torrents()) {
        h.unset_flags(lt::torrent_flags::paused);
        h.set_flags(lt::torrent_flags::auto_managed);
        h.resume();
        h.force_reannounce(0, -1, lt::torrent_handle::ignore_min_interval | lt::torrent_handle::high_priority);
        h.force_dht_announce();
    }
#endif
}

void LibtorrentEngine::selectFiles(const QString &gid, const QList<int> &selectedIndices1Based) {
#ifdef ARIAFLOW_HAS_LIBTORRENT
    lt::torrent_handle h = m_impl->findHandle(gid);
    if (!h.is_valid()) return;
    auto ti = h.torrent_file();
    if (!ti) return;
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
#else
    Q_UNUSED(gid);
    Q_UNUSED(selectedIndices1Based);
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
        t.uri = QStringLiteral("magnet:?xt=urn:btih:") + t.gid.mid(3);
        t.totalLength = st.total_wanted;
        t.completedLength = st.total_wanted_done;
        t.downloadSpeed = st.download_payload_rate;
        t.uploadSpeed = st.upload_payload_rate;
        t.connections = st.num_peers;

        const bool isPaused = m_impl->pausedGids.contains(gid) || static_cast<bool>(st.flags & lt::torrent_flags::paused);
        if (isPaused) {
            t.downloadSpeed = 0;
            t.uploadSpeed = 0;
        }
        outDownSpeed += t.downloadSpeed;
        outUpSpeed += t.uploadSpeed;

        if (st.errc) {
            t.status = QStringLiteral("error");
        } else if (isPaused) {
            t.status = QStringLiteral("paused");
        } else if (st.is_seeding && t.totalLength > 0 && t.completedLength >= t.totalLength) {
            t.status = QStringLiteral("complete");
        } else {
            t.status = QStringLiteral("active");
        }

        if (auto ti = h.torrent_file()) {
            t.numPieces = ti->num_pieces();
            // Sample bitfield into 32 hex chars for TaskInspector piece map
            if (st.pieces.size() > 0) {
                QString bf;
                bf.reserve(32);
                for (int i = 0; i < 32; ++i) {
                    const int pieceIdx = qMin(st.pieces.size() - 1, (i * st.pieces.size()) / 32);
                    bf.append(st.pieces.get_bit(lt::piece_index_t(pieceIdx)) ? QLatin1Char('f') : QLatin1Char('0'));
                }
                t.bitfield = bf;
            }

            const auto progresses = h.file_progress(lt::torrent_handle::piece_granularity);
            const auto prios = h.get_file_priorities();
            const lt::file_storage &fs = ti->layout();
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
