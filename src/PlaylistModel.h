#pragma once

#include <QAbstractListModel>
#include <QUrl>
#include <QVector>
#include "DatabaseManager.h"

class PlaylistModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(int coverRevision READ coverRevision NOTIFY coverRevisionChanged)

public:
    enum Roles {
        IdRole = Qt::UserRole + 1,
        NameRole,
        TrackCountRole,
        HasCoverRole
    };

    explicit PlaylistModel(DatabaseManager *db, QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    int coverRevision() const { return m_coverRevision; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE int createPlaylist(const QString &name);
    Q_INVOKABLE int createPlaylistWithCover(const QString &name, const QUrl &coverUrl);
    Q_INVOKABLE void deletePlaylist(int playlistId);
    Q_INVOKABLE bool addTrackToPlaylist(int playlistId, int trackId);
    Q_INVOKABLE void removeTrackFromPlaylist(int playlistId, int trackId);
    Q_INVOKABLE bool setPlaylistCover(int playlistId, const QUrl &imageUrl);
    Q_INVOKABLE void removePlaylistCover(int playlistId);
    Q_INVOKABLE bool hasPlaylistCover(int playlistId) const;

signals:
    void countChanged();
    void coverRevisionChanged();
    void playlistTracksModified(int playlistId);

private:
    void adjustTrackCount(int playlistId, int delta);

    DatabaseManager *m_db;
    QVector<PlaylistItem> m_playlists;
    int m_coverRevision = 1;
};
