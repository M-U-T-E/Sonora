#include "DatabaseManager.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QLoggingCategory>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QVariant>

Q_LOGGING_CATEGORY(lcDb, "sonora.db")

namespace {
const QString kConnectionName = QStringLiteral("SonoraConnection");
constexpr int kArtworkMaxSide = 512;

QString orderByClause(TrackMode mode, SortField field, bool ascending) {
    const QString dir = ascending ? QStringLiteral("ASC") : QStringLiteral("DESC");
    switch (field) {
    case SortField::Artist:
        return QStringLiteral("t.artist COLLATE NOCASE %1, t.title COLLATE NOCASE ASC").arg(dir);
    case SortField::Album:
        return QStringLiteral("t.album COLLATE NOCASE %1, t.title COLLATE NOCASE ASC").arg(dir);
    case SortField::Duration:
        return QStringLiteral("t.duration_ms %1, t.title COLLATE NOCASE ASC").arg(dir);
    case SortField::Recent:
        if (mode == TrackMode::Recent)
            return QStringLiteral("t.last_played_at DESC, t.id DESC");
        return QStringLiteral("t.id %1").arg(dir);
    case SortField::Default:
        if (mode == TrackMode::Playlist)
            return QStringLiteral("pt.position ASC, t.title COLLATE NOCASE ASC");
        if (mode == TrackMode::Recent)
            return QStringLiteral("t.last_played_at DESC, t.id DESC");
        return QStringLiteral("t.title COLLATE NOCASE %1").arg(dir);
    case SortField::Title:
        break;
    }
    if (mode == TrackMode::Recent)
        return QStringLiteral("t.last_played_at DESC, t.id DESC");
    return QStringLiteral("t.title COLLATE NOCASE %1").arg(dir);
}
} // namespace

DatabaseManager::DatabaseManager(QObject *parent)
    : QObject(parent) {}

DatabaseManager::~DatabaseManager() {
    if (m_db.isOpen()) m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(kConnectionName);
}

bool DatabaseManager::execPrepared(QSqlQuery &query) const {
    if (query.exec()) return true;
    qCWarning(lcDb) << "Query failed:" << query.lastError().text() << "|" << query.lastQuery();
    return false;
}

bool DatabaseManager::initialize() {
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(dataDir);
    if (!dir.exists() && !dir.mkpath(".")) {
        qCWarning(lcDb) << "Failed to create data directory:" << dataDir;
        return false;
    }

    m_artworkDir = dir.filePath("artwork");
    QDir artDir(m_artworkDir);
    if (!artDir.exists()) artDir.mkpath(".");

    const QString dbPath = dir.filePath("sonora.db");
    m_db = QSqlDatabase::addDatabase("QSQLITE", kConnectionName);
    m_db.setDatabaseName(dbPath);

    if (!m_db.open()) {
        qCWarning(lcDb) << "Failed to open SQLite DB:" << m_db.lastError().text();
        return false;
    }

    QSqlQuery q(m_db);
    q.exec(QStringLiteral("PRAGMA foreign_keys = ON;"));
    q.exec(QStringLiteral("PRAGMA journal_mode = WAL;"));
    q.exec(QStringLiteral("PRAGMA synchronous = NORMAL;"));
    q.exec(QStringLiteral("PRAGMA temp_store = MEMORY;"));

    const QStringList ddl = {
        R"(CREATE TABLE IF NOT EXISTS tracks (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            file_path TEXT UNIQUE NOT NULL,
            title TEXT NOT NULL,
            artist TEXT NOT NULL DEFAULT 'Unknown Artist',
            album TEXT NOT NULL DEFAULT 'Local Library',
            duration_ms INTEGER NOT NULL DEFAULT 0,
            is_favorite INTEGER NOT NULL DEFAULT 0,
            added_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );)",
        R"(CREATE TABLE IF NOT EXISTS playlists (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            name TEXT UNIQUE NOT NULL,
            created_at DATETIME DEFAULT CURRENT_TIMESTAMP
        );)",
        R"(CREATE TABLE IF NOT EXISTS playlist_tracks (
            playlist_id INTEGER NOT NULL,
            track_id INTEGER NOT NULL,
            position INTEGER NOT NULL DEFAULT 0,
            PRIMARY KEY (playlist_id, track_id),
            FOREIGN KEY (playlist_id) REFERENCES playlists(id) ON DELETE CASCADE,
            FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE
        );)",
        R"(CREATE TABLE IF NOT EXISTS watch_folders (
            id INTEGER PRIMARY KEY AUTOINCREMENT,
            path TEXT UNIQUE NOT NULL
        );)",
        R"(CREATE TABLE IF NOT EXISTS settings (
            key TEXT PRIMARY KEY,
            value TEXT NOT NULL
        );)",
        R"(CREATE TABLE IF NOT EXISTS waveforms (
            track_id INTEGER PRIMARY KEY,
            file_size INTEGER NOT NULL,
            file_mtime INTEGER NOT NULL,
            peaks BLOB NOT NULL,
            FOREIGN KEY (track_id) REFERENCES tracks(id) ON DELETE CASCADE
        );)"
    };

    for (const QString &stmt : ddl) {
        if (!q.exec(stmt)) {
            qCWarning(lcDb) << "DDL error:" << q.lastError().text();
            return false;
        }
    }

    // Schema migrations for libraries created by older versions.
    ensureColumn("tracks", "file_size", "INTEGER NOT NULL DEFAULT 0");
    ensureColumn("tracks", "file_mtime", "INTEGER NOT NULL DEFAULT 0");
    ensureColumn("tracks", "play_count", "INTEGER NOT NULL DEFAULT 0");
    ensureColumn("tracks", "last_played_at", "DATETIME");

    const QStringList indexes = {
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_title ON tracks(title COLLATE NOCASE);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_artist ON tracks(artist COLLATE NOCASE, title COLLATE NOCASE);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_album ON tracks(album COLLATE NOCASE, title COLLATE NOCASE);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_duration ON tracks(duration_ms);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_fav ON tracks(is_favorite);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_tracks_last_played ON tracks(last_played_at DESC);"),
        QStringLiteral("CREATE INDEX IF NOT EXISTS idx_playlist_tracks_track ON playlist_tracks(track_id);")
    };
    for (const QString &idx : indexes) {
        if (!q.exec(idx)) {
            qCWarning(lcDb) << "Index creation failed:" << q.lastError().text();
        }
    }

    if (getWatchFolders().isEmpty()) {
        const QString musicDir = QStandardPaths::writableLocation(QStandardPaths::MusicLocation);
        if (!musicDir.isEmpty() && QDir(musicDir).exists()) addWatchFolder(musicDir);
    }
    return true;
}

void DatabaseManager::ensureColumn(const QString &table, const QString &column, const QString &definition) {
    QSqlQuery info(m_db);
    if (!info.exec(QStringLiteral("PRAGMA table_info(%1)").arg(table))) return;
    while (info.next()) {
        if (info.value(1).toString() == column) return;
    }
    QSqlQuery alter(m_db);
    if (!alter.exec(QStringLiteral("ALTER TABLE %1 ADD COLUMN %2 %3").arg(table, column, definition))) {
        qCWarning(lcDb) << "Migration failed for" << table << column << ":" << alter.lastError().text();
    }
}

bool DatabaseManager::beginTransaction() {
    if (!m_db.isOpen()) return false;
    return m_db.transaction();
}

bool DatabaseManager::commitTransaction() {
    if (!m_db.isOpen()) return false;
    return m_db.commit();
}

void DatabaseManager::rollbackTransaction() {
    if (m_db.isOpen()) m_db.rollback();
}

void DatabaseManager::setSettingsBatch(const QHash<QString, QString> &entries) {
    if (entries.isEmpty()) return;
    const bool inTx = beginTransaction();
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO settings (key, value) VALUES (:k, :v) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value"));
    for (auto it = entries.constBegin(); it != entries.constEnd(); ++it) {
        q.bindValue(QStringLiteral(":k"), it.key());
        q.bindValue(QStringLiteral(":v"), it.value());
        execPrepared(q);
    }
    if (inTx) {
        if (!commitTransaction()) rollbackTransaction();
    }
}

TrackItem DatabaseManager::readTrack(const QSqlQuery &q) {
    TrackItem item;
    item.id = q.value(0).toInt();
    item.filePath = q.value(1).toString();
    item.title = q.value(2).toString();
    item.artist = q.value(3).toString();
    item.album = q.value(4).toString();
    item.durationMs = q.value(5).toLongLong();
    item.isFavorite = q.value(6).toInt() != 0;
    item.playCount = q.value(7).toInt();
    return item;
}

QString DatabaseManager::artworkPathForTrack(int trackId) const {
    return QDir(m_artworkDir).filePath(QString::number(trackId) + ".jpg");
}

bool DatabaseManager::hasArtwork(int trackId) const {
    if (trackId <= 0) return false;
    if (m_artworkCache.contains(trackId)) return true;
    if (!QFileInfo::exists(artworkPathForTrack(trackId))) return false;
    m_artworkCache.insert(trackId);
    return true;
}

bool DatabaseManager::saveTrackArtwork(int trackId, const QByteArray &rawBytes) {
    if (trackId <= 0 || rawBytes.isEmpty()) return false;
    QImage img;
    if (!img.loadFromData(rawBytes) || img.isNull()) return false;
    return saveTrackArtworkImage(trackId, img);
}

bool DatabaseManager::saveTrackArtworkImage(int trackId, const QImage &image) {
    if (trackId <= 0 || image.isNull()) return false;
    QImage scaled = image;
    if (scaled.width() > kArtworkMaxSide || scaled.height() > kArtworkMaxSide) {
        scaled = scaled.scaled(kArtworkMaxSide, kArtworkMaxSide, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    }
    if (!scaled.save(artworkPathForTrack(trackId), "JPG", 88)) return false;
    m_artworkCache.insert(trackId);
    return true;
}

void DatabaseManager::removeTrackArtwork(int trackId) {
    QFile::remove(artworkPathForTrack(trackId));
    m_artworkCache.remove(trackId);
}

QString DatabaseManager::playlistCoverPath(int playlistId) const {
    return QDir(m_artworkDir).filePath("playlist_" + QString::number(playlistId) + ".jpg");
}

bool DatabaseManager::hasPlaylistCover(int playlistId) const {
    if (playlistId <= 0) return false;
    return QFileInfo::exists(playlistCoverPath(playlistId));
}

int DatabaseManager::upsertTrack(const QString &filePath, const QString &title,
                                 const QString &artist, const QString &album, qint64 durationMs,
                                 qint64 fileSize, qint64 fileMtime) {
    QSqlQuery insert(m_db);
    insert.prepare(R"(
        INSERT INTO tracks (file_path, title, artist, album, duration_ms, file_size, file_mtime)
        VALUES (:path, :title, :artist, :album, :dur, :size, :mtime)
        ON CONFLICT(file_path) DO NOTHING
    )");
    insert.bindValue(":path", filePath);
    insert.bindValue(":title", title);
    insert.bindValue(":artist", artist);
    insert.bindValue(":album", album);
    insert.bindValue(":dur", durationMs);
    insert.bindValue(":size", fileSize);
    insert.bindValue(":mtime", fileMtime);
    if (!execPrepared(insert)) return -1;

    QSqlQuery lookup(m_db);
    lookup.prepare("SELECT id FROM tracks WHERE file_path = :path");
    lookup.bindValue(":path", filePath);
    if (lookup.exec() && lookup.next()) return lookup.value(0).toInt();
    return -1;
}

void DatabaseManager::updateTrackMetadata(int trackId, const QString &title,
                                          const QString &artist, const QString &album, qint64 durationMs) {
    QSqlQuery q(m_db);
    q.prepare(R"(
        UPDATE tracks
        SET title = COALESCE(NULLIF(:title, ''), title),
            artist = COALESCE(NULLIF(:artist, ''), artist),
            album = COALESCE(NULLIF(:album, ''), album),
            duration_ms = CASE WHEN :dur > 0 THEN :dur ELSE duration_ms END
        WHERE id = :id
    )");
    q.bindValue(":title", title);
    q.bindValue(":artist", artist);
    q.bindValue(":album", album);
    q.bindValue(":dur", durationMs);
    q.bindValue(":id", trackId);
    execPrepared(q);
}

void DatabaseManager::updateFileStamp(int trackId, qint64 fileSize, qint64 fileMtime) {
    QSqlQuery q(m_db);
    q.prepare("UPDATE tracks SET file_size = :size, file_mtime = :mtime WHERE id = :id");
    q.bindValue(":size", fileSize);
    q.bindValue(":mtime", fileMtime);
    q.bindValue(":id", trackId);
    execPrepared(q);
}

QHash<QString, FileStamp> DatabaseManager::fetchStoredFiles() const {
    QHash<QString, FileStamp> files;
    QSqlQuery q(m_db);
    if (!q.exec("SELECT id, file_path, file_size, file_mtime FROM tracks")) return files;
    while (q.next()) {
        FileStamp stamp;
        stamp.trackId = q.value(0).toInt();
        stamp.size = q.value(2).toLongLong();
        stamp.mtime = q.value(3).toLongLong();
        files.insert(q.value(1).toString(), stamp);
    }
    return files;
}

QVector<TrackItem> DatabaseManager::fetchTracks(TrackMode mode, int playlistId,
                                                const QString &searchQuery,
                                                SortField sortField,
                                                bool ascending) const {
    QVector<TrackItem> result;
    QSqlQuery q(m_db);

    const QString columns = QStringLiteral(
        "SELECT t.id, t.file_path, t.title, t.artist, t.album, t.duration_ms, t.is_favorite, t.play_count FROM tracks t ");
    QString sql;
    if (mode == TrackMode::Playlist && playlistId > 0) {
        sql = columns + "INNER JOIN playlist_tracks pt ON pt.track_id = t.id WHERE pt.playlist_id = :pid";
    } else if (mode == TrackMode::Favorites) {
        sql = columns + "WHERE t.is_favorite = 1";
    } else if (mode == TrackMode::Recent) {
        sql = columns + "WHERE t.last_played_at IS NOT NULL";
    } else {
        sql = columns + "WHERE 1 = 1";
    }

    const QString trimmed = searchQuery.trimmed();
    if (!trimmed.isEmpty()) {
        sql += " AND (t.title LIKE :q OR t.artist LIKE :q OR t.album LIKE :q)";
    }
    sql += " ORDER BY " + orderByClause(mode, sortField, ascending);

    q.prepare(sql);
    if (mode == TrackMode::Playlist && playlistId > 0) q.bindValue(":pid", playlistId);
    if (!trimmed.isEmpty()) q.bindValue(":q", "%" + trimmed + "%");

    if (!q.exec()) {
        qCWarning(lcDb) << "fetchTracks failed:" << q.lastError().text();
        return result;
    }
    while (q.next()) {
        TrackItem item = readTrack(q);
        item.hasArtwork = hasArtwork(item.id);
        result.push_back(item);
    }
    return result;
}

bool DatabaseManager::setFavorite(int trackId, bool favorite) {
    QSqlQuery q(m_db);
    q.prepare("UPDATE tracks SET is_favorite = :fav WHERE id = :id");
    q.bindValue(":fav", favorite ? 1 : 0);
    q.bindValue(":id", trackId);
    return execPrepared(q);
}

bool DatabaseManager::isFavorite(int trackId) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT is_favorite FROM tracks WHERE id = :id");
    q.bindValue(":id", trackId);
    return q.exec() && q.next() && q.value(0).toInt() != 0;
}

TrackItem DatabaseManager::getTrackById(int trackId) const {
    TrackItem item;
    QSqlQuery q(m_db);
    q.prepare("SELECT id, file_path, title, artist, album, duration_ms, is_favorite, play_count "
              "FROM tracks WHERE id = :id");
    q.bindValue(":id", trackId);
    if (q.exec() && q.next()) {
        item = readTrack(q);
        item.hasArtwork = hasArtwork(item.id);
    }
    return item;
}

QVector<TrackItem> DatabaseManager::getTracksByIds(const QVector<int> &trackIds) const {
    QVector<TrackItem> ordered;
    if (trackIds.isEmpty()) return ordered;

    // Fetch in bounded IN(...) chunks to stay well below SQLite's parameter limit.
    constexpr int kChunkSize = 500;
    QHash<int, TrackItem> byId;
    byId.reserve(trackIds.size());

    for (int offset = 0; offset < trackIds.size(); offset += kChunkSize) {
        const int count = std::min(kChunkSize, static_cast<int>(trackIds.size()) - offset);
        QStringList placeholders;
        placeholders.reserve(count);
        for (int i = 0; i < count; ++i) placeholders.append(QStringLiteral("?"));

        QSqlQuery q(m_db);
        q.prepare(QStringLiteral(
            "SELECT id, file_path, title, artist, album, duration_ms, is_favorite, play_count "
            "FROM tracks WHERE id IN (%1)").arg(placeholders.join(QLatin1Char(','))));
        for (int i = 0; i < count; ++i) q.addBindValue(trackIds[offset + i]);

        if (q.exec()) {
            while (q.next()) {
                TrackItem item = readTrack(q);
                item.hasArtwork = hasArtwork(item.id);
                byId.insert(item.id, std::move(item));
            }
        }
    }

    ordered.reserve(trackIds.size());
    for (int id : trackIds) {
        const auto it = byId.constFind(id);
        if (it != byId.constEnd()) ordered.push_back(it.value());
    }
    return ordered;
}

QVector<QPair<int, QString>> DatabaseManager::fetchAllTrackPaths() const {
    QVector<QPair<int, QString>> entries;
    QSqlQuery q(m_db);
    if (!q.exec(QStringLiteral("SELECT id, file_path FROM tracks"))) return entries;
    while (q.next()) {
        entries.push_back({ q.value(0).toInt(), q.value(1).toString() });
    }
    return entries;
}

void DatabaseManager::deleteTracksByIds(const QVector<int> &trackIds) {
    if (trackIds.isEmpty()) return;
    const bool inTx = beginTransaction();
    QSqlQuery del(m_db);
    del.prepare(QStringLiteral("DELETE FROM tracks WHERE id = :id"));
    QVector<int> deleted;
    deleted.reserve(trackIds.size());
    for (int id : trackIds) {
        del.bindValue(QStringLiteral(":id"), id);
        if (execPrepared(del)) deleted.push_back(id);
    }
    if (inTx) {
        if (!commitTransaction()) rollbackTransaction();
    }
    for (int id : deleted) removeTrackArtwork(id);
}

void DatabaseManager::markTrackPlayed(int trackId) {
    if (trackId <= 0) return;
    QSqlQuery q(m_db);
    q.prepare("UPDATE tracks SET play_count = play_count + 1, last_played_at = CURRENT_TIMESTAMP WHERE id = :id");
    q.bindValue(":id", trackId);
    execPrepared(q);
}

void DatabaseManager::pruneMissingFiles() {
    const auto entries = fetchAllTrackPaths();
    QVector<int> missingIds;
    for (const auto &entry : entries) {
        if (!QFileInfo::exists(entry.second)) missingIds.push_back(entry.first);
    }
    deleteTracksByIds(missingIds);
}

QVector<PlaylistItem> DatabaseManager::fetchPlaylists() const {
    QVector<PlaylistItem> list;
    QSqlQuery q(m_db);
    const QString sql = R"(
        SELECT p.id, p.name, COUNT(pt.track_id) AS cnt
        FROM playlists p
        LEFT JOIN playlist_tracks pt ON pt.playlist_id = p.id
        GROUP BY p.id
        ORDER BY p.name COLLATE NOCASE ASC
    )";
    if (q.exec(sql)) {
        while (q.next()) {
            PlaylistItem p;
            p.id = q.value(0).toInt();
            p.name = q.value(1).toString();
            p.trackCount = q.value(2).toInt();
            p.hasCover = hasPlaylistCover(p.id);
            list.push_back(p);
        }
    }
    return list;
}

int DatabaseManager::createPlaylist(const QString &name) {
    const QString clean = name.trimmed();
    if (clean.isEmpty()) return -1;
    QSqlQuery q(m_db);
    q.prepare("INSERT INTO playlists (name) VALUES (:name)");
    q.bindValue(":name", clean);
    return execPrepared(q) ? q.lastInsertId().toInt() : -1;
}

bool DatabaseManager::deletePlaylist(int playlistId) {
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM playlists WHERE id = :id");
    q.bindValue(":id", playlistId);
    const bool ok = execPrepared(q);
    if (ok) QFile::remove(playlistCoverPath(playlistId));
    return ok;
}

bool DatabaseManager::addTrackToPlaylist(int playlistId, int trackId) {
    QSqlQuery q(m_db);
    q.prepare(R"(
        INSERT OR IGNORE INTO playlist_tracks (playlist_id, track_id, position)
        VALUES (:pid, :tid, (SELECT COALESCE(MAX(position), -1) + 1 FROM playlist_tracks WHERE playlist_id = :pid2))
    )");
    q.bindValue(":pid", playlistId);
    q.bindValue(":tid", trackId);
    q.bindValue(":pid2", playlistId);
    if (!execPrepared(q)) return false;
    // INSERT OR IGNORE reports success even when the track was already there;
    // only count it when a row was actually inserted.
    return q.numRowsAffected() > 0;
}

bool DatabaseManager::removeTrackFromPlaylist(int playlistId, int trackId) {
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM playlist_tracks WHERE playlist_id = :pid AND track_id = :tid");
    q.bindValue(":pid", playlistId);
    q.bindValue(":tid", trackId);
    return execPrepared(q);
}

QStringList DatabaseManager::getWatchFolders() const {
    QStringList folders;
    QSqlQuery q(m_db);
    if (q.exec("SELECT path FROM watch_folders ORDER BY path ASC")) {
        while (q.next()) folders.append(q.value(0).toString());
    }
    return folders;
}

bool DatabaseManager::addWatchFolder(const QString &folderPath) {
    const QString clean = QDir::cleanPath(folderPath);
    if (clean.isEmpty()) return false;
    QSqlQuery q(m_db);
    q.prepare("INSERT OR IGNORE INTO watch_folders (path) VALUES (:path)");
    q.bindValue(":path", clean);
    return execPrepared(q);
}

bool DatabaseManager::removeWatchFolder(const QString &folderPath) {
    QSqlQuery q(m_db);
    q.prepare("DELETE FROM watch_folders WHERE path = :path");
    q.bindValue(":path", QDir::cleanPath(folderPath));
    return execPrepared(q);
}

QString DatabaseManager::getSetting(const QString &key, const QString &defaultValue) const {
    QSqlQuery q(m_db);
    q.prepare("SELECT value FROM settings WHERE key = :k");
    q.bindValue(":k", key);
    if (q.exec() && q.next()) return q.value(0).toString();
    return defaultValue;
}

void DatabaseManager::setSetting(const QString &key, const QString &value) {
    QSqlQuery q(m_db);
    q.prepare(R"(
        INSERT INTO settings (key, value) VALUES (:k, :v)
        ON CONFLICT(key) DO UPDATE SET value = excluded.value
    )");
    q.bindValue(":k", key);
    q.bindValue(":v", value);
    execPrepared(q);
}

QByteArray DatabaseManager::getCachedWaveform(int trackId, qint64 fileSize, qint64 fileMtime) const {
    if (trackId <= 0) return {};
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "SELECT peaks FROM waveforms WHERE track_id = :id AND file_size = :size AND file_mtime = :mtime"));
    q.bindValue(QStringLiteral(":id"), trackId);
    q.bindValue(QStringLiteral(":size"), fileSize);
    q.bindValue(QStringLiteral(":mtime"), fileMtime);
    if (q.exec() && q.next()) return q.value(0).toByteArray();
    return {};
}

void DatabaseManager::saveWaveform(int trackId, qint64 fileSize, qint64 fileMtime,
                                   const QByteArray &peaksBlob) {
    if (trackId <= 0 || peaksBlob.isEmpty()) return;
    QSqlQuery q(m_db);
    q.prepare(QStringLiteral(
        "INSERT INTO waveforms (track_id, file_size, file_mtime, peaks) "
        "VALUES (:id, :size, :mtime, :peaks) "
        "ON CONFLICT(track_id) DO UPDATE SET file_size = excluded.file_size, "
        "file_mtime = excluded.file_mtime, peaks = excluded.peaks"));
    q.bindValue(QStringLiteral(":id"), trackId);
    q.bindValue(QStringLiteral(":size"), fileSize);
    q.bindValue(QStringLiteral(":mtime"), fileMtime);
    q.bindValue(QStringLiteral(":peaks"), peaksBlob);
    execPrepared(q);
}
