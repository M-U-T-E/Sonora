#pragma once

#include <QAbstractListModel>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
#include <QVector>

#include "DatabaseManager.h"
#include "Track.h"

class TrackModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(qint64 totalDurationMs READ totalDurationMs NOTIFY countChanged)
    Q_PROPERTY(QString currentMode READ currentMode NOTIFY filterChanged)
    Q_PROPERTY(int currentPlaylistId READ currentPlaylistId NOTIFY filterChanged)
    Q_PROPERTY(QString currentHeading READ currentHeading NOTIFY filterChanged)
    Q_PROPERTY(QString searchQuery READ searchQuery WRITE setSearchQuery NOTIFY filterChanged)
    Q_PROPERTY(QString sortField READ sortField NOTIFY sortChanged)
    Q_PROPERTY(bool sortAscending READ sortAscending NOTIFY sortChanged)
    Q_PROPERTY(int artworkRevision READ artworkRevision NOTIFY artworkRevisionChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        FilePathRole,
        TitleRole,
        ArtistRole,
        AlbumRole,
        DurationRole,
        DurationTextRole,
        IsFavoriteRole,
        HasArtworkRole,
        PlayCountRole
    };

    explicit TrackModel(DatabaseManager *db, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    qint64 totalDurationMs() const { return m_totalDurationMs; }
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    QString currentMode() const { return modeToString(m_mode); }
    int currentPlaylistId() const { return m_playlistId; }
    QString currentHeading() const { return m_heading; }
    QString searchQuery() const { return m_searchQuery; }
    QString sortField() const { return sortFieldToString(m_sortField); }
    bool sortAscending() const { return m_sortAscending; }
    int artworkRevision() const { return m_artworkRevision; }

    const QVector<TrackItem> &tracks() const { return m_tracks; }

    Q_INVOKABLE void loadAllTracks();
    Q_INVOKABLE void loadFavorites();
    Q_INVOKABLE void loadRecent();
    Q_INVOKABLE void loadPlaylist(int playlistId, const QString &playlistName);
    Q_INVOKABLE void setSearchQuery(const QString &query);
    Q_INVOKABLE void setSort(const QString &field);
    Q_INVOKABLE void reload();
    Q_INVOKABLE void bumpArtworkRevision();
    Q_INVOKABLE void toggleFavorite(int trackId);
    Q_INVOKABLE void handlePlayHistoryChanged();
    Q_INVOKABLE QVariantMap getTrackDetails(int trackId) const;
    Q_INVOKABLE bool updateTrackDetails(int trackId, const QString &title,
                                        const QString &artist, const QString &album,
                                        const QUrl &newArtworkUrl, bool removeArtwork);
    Q_INVOKABLE void openFileLocation(const QString &filePath) const;

signals:
    void countChanged();
    void filterChanged();
    void sortChanged();
    void artworkRevisionChanged();
    void favoriteToggled(int trackId, bool isFavorite);
    void trackArtworkChanged(int trackId);
    void trackMetadataUpdated(int trackId, bool artworkChanged);

private:
    static QString modeToString(TrackMode mode);
    static SortField sortFieldFromString(const QString &field);
    static QString sortFieldToString(SortField field);
    void setMode(TrackMode mode, int playlistId, const QString &heading);

    DatabaseManager *m_db;
    QTimer *m_searchTimer;
    QVector<TrackItem> m_tracks;
    qint64 m_totalDurationMs = 0;
    TrackMode m_mode = TrackMode::All;
    int m_playlistId = -1;
    QString m_heading = QStringLiteral("All Songs");
    QString m_searchQuery;
    SortField m_sortField = SortField::Title;
    bool m_sortAscending = true;
    int m_artworkRevision = 1;
};
