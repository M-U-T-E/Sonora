#pragma once

#include <QString>
#include <QtGlobal>

struct TrackItem {
    qint64 durationMs = 0;
    QString filePath;
    QString title;
    QString artist;
    QString album;
    int id = -1;
    int playCount = 0;
    bool isFavorite = false;
    bool hasArtwork = false;
};

struct PlaylistItem {
    int id = -1;
    QString name;
    int trackCount = 0;
    bool hasCover = false;
};

struct FileStamp {
    int trackId = -1;
    qint64 size = 0;
    qint64 mtime = 0;
};

enum class TrackMode {
    All,
    Favorites,
    Playlist,
    Recent
};

enum class SortField {
    Title,
    Artist,
    Album,
    Duration,
    Recent,
    Default
};

enum RepeatMode {
    RepeatOff = 0,
    RepeatAll = 1,
    RepeatOne = 2
};
