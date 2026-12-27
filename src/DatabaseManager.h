#pragma once

#include <QHash>
#include <QObject>
#include <QPair>
#include <QSet>
#include <QSqlDatabase>
#include <QString>
#include <QStringList>
#include <QVector>

#include "Track.h"

class QSqlQuery;
class QImage;

class DatabaseManager : public QObject {
    Q_OBJECT
public:
    explicit DatabaseManager(QObject *parent = nullptr);
    ~DatabaseManager() override;

    bool initialize();

    // Transactions & batched helpers
    bool beginTransaction();
    bool commitTransaction();
    void rollbackTransaction();
    void setSettingsBatch(const QHash<QString, QString> &entries);

    // Artwork cache helpers
    QString artworkDir() const { return m_artworkDir; }
    QString artworkPathForTrack(int trackId) const;
    bool hasArtwork(int trackId) const;
    bool saveTrackArtwork(int trackId, const QByteArray &rawBytes);
    bool saveTrackArtworkImage(int trackId, const QImage &image);
    void removeTrackArtwork(int trackId);
    QString playlistCoverPath(int playlistId) const;
    bool hasPlaylistCover(int playlistId) const;

    // Tracks
    int upsertTrack(const QString &filePath, const QString &title,
                    const QString &artist, const QString &album, qint64 durationMs,
                    qint64 fileSize = 0, qint64 fileMtime = 0);
    void updateTrackMetadata(int trackId, const QString &title,
                             const QString &artist, const QString &album, qint64 durationMs);
    void updateFileStamp(int trackId, qint64 fileSize, qint64 fileMtime);
    QHash<QString, FileStamp> fetchStoredFiles() const;
    QVector<TrackItem> fetchTracks(TrackMode mode, int playlistId,
                                   const QString &searchQuery,
                                   SortField sortField = SortField::Title,
                                   bool ascending = true) const;
    bool setFavorite(int trackId, bool favorite);
    bool isFavorite(int trackId) const;
    TrackItem getTrackById(int trackId) const;
    QVector<TrackItem> getTracksByIds(const QVector<int> &trackIds) const;
    QVector<QPair<int, QString>> fetchAllTrackPaths() const;
    void deleteTracksByIds(const QVector<int> &trackIds);
    void markTrackPlayed(int trackId);
    void pruneMissingFiles();

    // Playlists
    QVector<PlaylistItem> fetchPlaylists() const;
    int createPlaylist(const QString &name);
    bool deletePlaylist(int playlistId);
    bool addTrackToPlaylist(int playlistId, int trackId);
    bool removeTrackFromPlaylist(int playlistId, int trackId);

    // Watch folders
    QStringList getWatchFolders() const;
    bool addWatchFolder(const QString &folderPath);
    bool removeWatchFolder(const QString &folderPath);

    // Settings
    QString getSetting(const QString &key, const QString &defaultValue = {}) const;
    void setSetting(const QString &key, const QString &value);

    // Waveform cache (compact 640-byte BLOB per track)
    QByteArray getCachedWaveform(int trackId, qint64 fileSize, qint64 fileMtime) const;
    void saveWaveform(int trackId, qint64 fileSize, qint64 fileMtime, const QByteArray &peaksBlob);

private:
    bool execPrepared(QSqlQuery &query) const;
    void ensureColumn(const QString &table, const QString &column, const QString &definition);
    static TrackItem readTrack(const QSqlQuery &query);

    QSqlDatabase m_db;
    QString m_artworkDir;
    mutable QSet<int> m_artworkCache;
};
