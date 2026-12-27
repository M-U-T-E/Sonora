#include "PlaylistModel.h"
#include "MetadataReader.h"

#include <QFile>
#include <QImage>
#include <algorithm>

PlaylistModel::PlaylistModel(DatabaseManager *db, QObject *parent)
    : QAbstractListModel(parent), m_db(db) {
    reload();
}

int PlaylistModel::rowCount(const QModelIndex &parent) const {
    if (parent.isValid()) return 0;
    return static_cast<int>(m_playlists.size());
}

QVariant PlaylistModel::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= m_playlists.size())
        return {};

    const PlaylistItem &p = m_playlists[index.row()];
    switch (role) {
    case IdRole:         return p.id;
    case NameRole:       return p.name;
    case TrackCountRole: return p.trackCount;
    case HasCoverRole:   return p.hasCover;
    default:             return {};
    }
}

QHash<int, QByteArray> PlaylistModel::roleNames() const {
    return {
        { IdRole,         "playlistId" },
        { NameRole,       "name" },
        { TrackCountRole, "trackCount" },
        { HasCoverRole,   "hasCover" }
    };
}

void PlaylistModel::reload() {
    beginResetModel();
    m_playlists = m_db->fetchPlaylists();
    endResetModel();
    emit countChanged();
}

int PlaylistModel::createPlaylist(const QString &name) {
    const int id = m_db->createPlaylist(name);
    if (id > 0) {
        reload();
    }
    return id;
}

int PlaylistModel::createPlaylistWithCover(const QString &name, const QUrl &coverUrl) {
    const int id = m_db->createPlaylist(name);
    if (id > 0) {
        if (!coverUrl.isEmpty()) {
            setPlaylistCover(id, coverUrl);
        } else {
            reload();
        }
    }
    return id;
}

void PlaylistModel::deletePlaylist(int playlistId) {
    if (m_db->deletePlaylist(playlistId)) {
        reload();
        emit playlistTracksModified(playlistId);
    }
}

bool PlaylistModel::addTrackToPlaylist(int playlistId, int trackId) {
    if (!m_db->addTrackToPlaylist(playlistId, trackId)) return false;
    adjustTrackCount(playlistId, 1);
    emit playlistTracksModified(playlistId);
    return true;
}

void PlaylistModel::removeTrackFromPlaylist(int playlistId, int trackId) {
    if (m_db->removeTrackFromPlaylist(playlistId, trackId)) {
        adjustTrackCount(playlistId, -1);
        emit playlistTracksModified(playlistId);
    }
}

// Update a single row in place so Repeater-driven menus stay alive and no full reload is needed.
void PlaylistModel::adjustTrackCount(int playlistId, int delta) {
    for (int i = 0; i < m_playlists.size(); ++i) {
        if (m_playlists[i].id != playlistId) continue;
        m_playlists[i].trackCount = std::max(0, m_playlists[i].trackCount + delta);
        const QModelIndex idx = index(i);
        emit dataChanged(idx, idx, {TrackCountRole});
        return;
    }
}

bool PlaylistModel::setPlaylistCover(int playlistId, const QUrl &imageUrl) {
    if (playlistId <= 0) return false;
    const QString localPath = imageUrl.isLocalFile() ? imageUrl.toLocalFile() : imageUrl.toString();
    if (localPath.isEmpty()) return false;

    QImage img(localPath);
    if (img.isNull()) return false;

    // Center-crop to square for crisp playlist thumbnails & hero banners
    const int side = std::min(img.width(), img.height());
    const QRect cropRect((img.width() - side) / 2, (img.height() - side) / 2, side, side);
    const QImage squared = img.copy(cropRect);

    if (!MetadataReader::saveCoverImage(squared, m_db->playlistCoverPath(playlistId))) {
        return false;
    }

    ++m_coverRevision;
    reload();
    emit coverRevisionChanged();
    return true;
}

void PlaylistModel::removePlaylistCover(int playlistId) {
    if (playlistId <= 0) return;
    QFile::remove(m_db->playlistCoverPath(playlistId));
    ++m_coverRevision;
    reload();
    emit coverRevisionChanged();
}

bool PlaylistModel::hasPlaylistCover(int playlistId) const {
    return m_db->hasPlaylistCover(playlistId);
}
