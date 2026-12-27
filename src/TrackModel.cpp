#include "TrackModel.h"
#include "TimeFormat.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QLocale>
#include <QProcess>

namespace {
constexpr int kSearchDebounceMs = 130;

QString formatFileSize(qint64 bytes) {
    if (bytes <= 0) return QStringLiteral("—");
    static const char *units[] = { "B", "KB", "MB", "GB" };
    double value = static_cast<double>(bytes);
    int unit = 0;
    while (value >= 1024.0 && unit < 3) {
        value /= 1024.0;
        ++unit;
    }
    return unit == 0
        ? QStringLiteral("%1 %2").arg(bytes).arg(QLatin1String(units[unit]))
        : QStringLiteral("%1 %2").arg(QString::number(value, 'f', value >= 100.0 ? 0 : 1), QLatin1String(units[unit]));
}
}

TrackModel::TrackModel(DatabaseManager *db, QObject *parent)
    : QAbstractListModel(parent),
      m_db(db),
      m_searchTimer(new QTimer(this)) {
    m_searchTimer->setSingleShot(true);
    m_searchTimer->setInterval(kSearchDebounceMs);
    connect(m_searchTimer, &QTimer::timeout, this, &TrackModel::reload);
}

int TrackModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(m_tracks.size());
}

QVariant TrackModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_tracks.size()) return {};
    const TrackItem &t = m_tracks[index.row()];
    switch (role) {
    case IdRole:           return t.id;
    case FilePathRole:     return t.filePath;
    case TitleRole:        return t.title;
    case ArtistRole:       return t.artist;
    case AlbumRole:        return t.album;
    case DurationRole:     return t.durationMs;
    case DurationTextRole: return TimeFormat::format(t.durationMs, QStringLiteral("--:--"));
    case IsFavoriteRole:   return t.isFavorite;
    case HasArtworkRole:   return t.hasArtwork;
    case PlayCountRole:    return t.playCount;
    default:               return {};
    }
}

QHash<int, QByteArray> TrackModel::roleNames() const {
    return {
        { IdRole,           "trackId" },
        { FilePathRole,     "filePath" },
        { TitleRole,        "title" },
        { ArtistRole,       "artist" },
        { AlbumRole,        "album" },
        { DurationRole,     "durationMs" },
        { DurationTextRole, "durationText" },
        { IsFavoriteRole,   "isFavorite" },
        { HasArtworkRole,   "hasArtwork" },
        { PlayCountRole,    "playCount" }
    };
}

QString TrackModel::modeToString(TrackMode mode) {
    switch (mode) {
    case TrackMode::Favorites: return QStringLiteral("favorites");
    case TrackMode::Playlist:  return QStringLiteral("playlist");
    case TrackMode::Recent:    return QStringLiteral("recent");
    case TrackMode::All:       break;
    }
    return QStringLiteral("all");
}

SortField TrackModel::sortFieldFromString(const QString &field) {
    if (field == "artist") return SortField::Artist;
    if (field == "album") return SortField::Album;
    if (field == "duration") return SortField::Duration;
    if (field == "recent") return SortField::Recent;
    if (field == "default") return SortField::Default;
    return SortField::Title;
}

QString TrackModel::sortFieldToString(SortField field) {
    switch (field) {
    case SortField::Artist:   return QStringLiteral("artist");
    case SortField::Album:    return QStringLiteral("album");
    case SortField::Duration: return QStringLiteral("duration");
    case SortField::Recent:   return QStringLiteral("recent");
    case SortField::Default:  return QStringLiteral("default");
    case SortField::Title:    break;
    }
    return QStringLiteral("title");
}

void TrackModel::setMode(TrackMode mode, int playlistId, const QString &heading) {
    m_searchTimer->stop();
    m_mode = mode;
    m_playlistId = playlistId;
    m_heading = heading;
    m_sortField = (mode == TrackMode::Recent) ? SortField::Recent : SortField::Title;
    m_sortAscending = (mode != TrackMode::Recent);
    reload();
    emit sortChanged();
    emit filterChanged();
}

void TrackModel::loadAllTracks() {
    setMode(TrackMode::All, -1, QStringLiteral("All Songs"));
}

void TrackModel::loadFavorites() {
    setMode(TrackMode::Favorites, -1, QStringLiteral("Liked Songs"));
}

void TrackModel::loadRecent() {
    setMode(TrackMode::Recent, -1, QStringLiteral("Recently Played"));
}

void TrackModel::loadPlaylist(int playlistId, const QString &playlistName) {
    setMode(TrackMode::Playlist, playlistId, playlistName);
}

void TrackModel::setSearchQuery(const QString &query) {
    if (m_searchQuery == query) return;
    m_searchQuery = query;
    emit filterChanged();
    if (query.trimmed().isEmpty()) {
        m_searchTimer->stop();
        reload();
    } else {
        m_searchTimer->start();
    }
}

void TrackModel::setSort(const QString &field) {
    const SortField next = sortFieldFromString(field);
    if (m_sortField == next) {
        m_sortAscending = !m_sortAscending;
    } else {
        m_sortField = next;
        m_sortAscending = (next != SortField::Recent);
    }
    reload();
    emit sortChanged();
}

void TrackModel::reload() {
    beginResetModel();
    m_tracks = m_db->fetchTracks(m_mode, m_playlistId, m_searchQuery, m_sortField, m_sortAscending);
    if (m_tracks.capacity() > m_tracks.size() * 2 + 128) m_tracks.squeeze();
    m_totalDurationMs = 0;
    for (const TrackItem &t : m_tracks) m_totalDurationMs += t.durationMs;
    endResetModel();
    emit countChanged();
}

void TrackModel::bumpArtworkRevision() {
    ++m_artworkRevision;
    reload();
    emit artworkRevisionChanged();
}

void TrackModel::toggleFavorite(int trackId) {
    const bool newState = !m_db->isFavorite(trackId);
    m_db->setFavorite(trackId, newState);

    if (m_mode == TrackMode::Favorites && !newState) {
        reload();
    } else {
        for (int i = 0; i < m_tracks.size(); ++i) {
            if (m_tracks[i].id == trackId) {
                m_tracks[i].isFavorite = newState;
                const QModelIndex idx = index(i);
                emit dataChanged(idx, idx, { IsFavoriteRole });
                break;
            }
        }
    }
    emit favoriteToggled(trackId, newState);
}

void TrackModel::handlePlayHistoryChanged() {
    if (m_mode == TrackMode::Recent) reload();
}

QVariantMap TrackModel::getTrackDetails(int trackId) const {
    QVariantMap map;
    if (trackId <= 0) return map;

    const TrackItem t = m_db->getTrackById(trackId);
    if (t.id <= 0) return map;

    const QFileInfo fi(t.filePath);
    map.insert(QStringLiteral("trackId"), t.id);
    map.insert(QStringLiteral("title"), t.title);
    map.insert(QStringLiteral("artist"), t.artist);
    map.insert(QStringLiteral("album"), t.album);
    map.insert(QStringLiteral("filePath"), t.filePath);
    map.insert(QStringLiteral("fileName"), fi.fileName());
    map.insert(QStringLiteral("folderPath"), QDir::toNativeSeparators(fi.absolutePath()));
    map.insert(QStringLiteral("format"), fi.suffix().isEmpty() ? QStringLiteral("—") : fi.suffix().toUpper());
    map.insert(QStringLiteral("durationMs"), t.durationMs);
    map.insert(QStringLiteral("durationText"), TimeFormat::format(t.durationMs, QStringLiteral("--:--")));
    map.insert(QStringLiteral("fileExists"), fi.exists());
    map.insert(QStringLiteral("fileSizeBytes"), fi.exists() ? fi.size() : 0);
    map.insert(QStringLiteral("fileSizeText"), fi.exists() ? formatFileSize(fi.size()) : QStringLiteral("Missing"));
    map.insert(QStringLiteral("lastModifiedText"),
               fi.exists() ? QLocale().toString(fi.lastModified(), QLocale::ShortFormat) : QStringLiteral("—"));
    map.insert(QStringLiteral("playCount"), t.playCount);
    map.insert(QStringLiteral("isFavorite"), t.isFavorite);
    map.insert(QStringLiteral("hasArtwork"), t.hasArtwork);
    return map;
}

bool TrackModel::updateTrackDetails(int trackId, const QString &title,
                                    const QString &artist, const QString &album,
                                    const QUrl &newArtworkUrl, bool removeArtwork) {
    if (trackId <= 0) return false;
    const TrackItem existing = m_db->getTrackById(trackId);
    if (existing.id <= 0) return false;

    const QString cleanTitle = title.trimmed();
    if (cleanTitle.isEmpty()) return false;
    const QString cleanArtist = artist.trimmed().isEmpty() ? QStringLiteral("Unknown Artist") : artist.trimmed();
    const QString cleanAlbum = album.trimmed().isEmpty() ? QStringLiteral("Local Library") : album.trimmed();

    bool artworkChanged = false;
    if (removeArtwork) {
        if (m_db->hasArtwork(trackId)) {
            m_db->removeTrackArtwork(trackId);
            artworkChanged = true;
        }
    } else if (!newArtworkUrl.isEmpty()) {
        const QString localPath = newArtworkUrl.isLocalFile() ? newArtworkUrl.toLocalFile() : newArtworkUrl.toString();
        QImage img(localPath);
        if (img.isNull() || !m_db->saveTrackArtworkImage(trackId, img)) {
            return false;
        }
        artworkChanged = true;
    }

    m_db->updateTrackMetadata(trackId, cleanTitle, cleanArtist, cleanAlbum, 0);

    if (artworkChanged) {
        emit trackArtworkChanged(trackId);
        ++m_artworkRevision;
    }

    const bool affectsSort = (m_sortField == SortField::Title && existing.title != cleanTitle)
                             || (m_sortField == SortField::Artist && existing.artist != cleanArtist)
                             || (m_sortField == SortField::Album && existing.album != cleanAlbum);
    const bool hasFilter = !m_searchQuery.trimmed().isEmpty();

    if (affectsSort || hasFilter) {
        reload();
    } else {
        // Granular in-place row update preserves scroll position and avoids resetting delegates.
        const bool newHasArt = m_db->hasArtwork(trackId);
        for (int i = 0; i < m_tracks.size(); ++i) {
            if (m_tracks[i].id == trackId) {
                m_tracks[i].title = cleanTitle;
                m_tracks[i].artist = cleanArtist;
                m_tracks[i].album = cleanAlbum;
                m_tracks[i].hasArtwork = newHasArt;
                const QModelIndex idx = index(i);
                emit dataChanged(idx, idx, { TitleRole, ArtistRole, AlbumRole, HasArtworkRole });
                break;
            }
        }
    }

    if (artworkChanged) {
        emit artworkRevisionChanged();
    }
    emit trackMetadataUpdated(trackId, artworkChanged);
    return true;
}

void TrackModel::openFileLocation(const QString &filePath) const {
    if (filePath.isEmpty()) return;
    const QFileInfo fi(filePath);
#ifdef Q_OS_WIN
    if (fi.exists()) {
        QProcess::startDetached(QStringLiteral("explorer.exe"),
                                { QStringLiteral("/select,"), QDir::toNativeSeparators(fi.absoluteFilePath()) });
        return;
    }
#endif
    const QString dir = fi.absolutePath();
    if (!dir.isEmpty() && QDir(dir).exists()) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
    }
}
