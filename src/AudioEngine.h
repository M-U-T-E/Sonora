#pragma once

#include <QAudioDevice>
#include <QByteArray>
#include <QMediaDevices>
#include <QObject>
#include <QThread>
#include <QTimer>
#include <QVariantList>
#include <QVector>
#include <QtGlobal>

#include "AudioWorker.h"
#include "QueueModel.h"
#include "Track.h"
#include "TrackModel.h"

class DatabaseManager;
class AppSettings;
class SpectrumAnalyzer;
class Equalizer;
class WindowsVolumeMixer;

// Playback, queue and media-device coordinator.
// Audio path (on a dedicated worker thread so GUI stalls never starve the
// output device): QAudioDecoder -> resampler -> Equalizer (real 10-band DSP)
// -> QAudioSink. The post-EQ samples are also tapped by SpectrumAnalyzer for
// live visuals.
class AudioEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool isPlaying READ isPlaying NOTIFY playbackStateChanged)
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(int currentTrackId READ currentTrackId NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentArtist READ currentArtist NOTIFY currentTrackChanged)
    Q_PROPERTY(QString currentAlbum READ currentAlbum NOTIFY currentTrackChanged)
    Q_PROPERTY(bool currentIsFavorite READ currentIsFavorite NOTIFY currentTrackChanged)
    Q_PROPERTY(bool currentHasArtwork READ currentHasArtwork NOTIFY currentTrackChanged)
    Q_PROPERTY(int artworkRevision READ artworkRevision NOTIFY artworkUpdated)
    Q_PROPERTY(QVariantList audioDevices READ audioDevices NOTIFY audioDevicesChanged)
    Q_PROPERTY(QString currentDeviceId READ currentDeviceId NOTIFY audioDevicesChanged)
    Q_PROPERTY(QAbstractListModel *upcomingModel READ upcomingModel CONSTANT)
    Q_PROPERTY(int queueCursor READ queueCursor NOTIFY queueChanged)
    Q_PROPERTY(int upcomingCount READ upcomingCount NOTIFY queueChanged)

public:
    AudioEngine(DatabaseManager *db, AppSettings *settings, SpectrumAnalyzer *analyzer,
                Equalizer *equalizer, QObject *parent = nullptr);
    ~AudioEngine() override;

    bool isPlaying() const { return m_playing; }
    qint64 position() const { return currentPositionMs(); }
    qint64 duration() const { return m_durationMs; }
    bool muted() const { return m_muted; }
    int currentTrackId() const { return m_currentTrack.id; }
    QString currentTitle() const { return m_currentTrack.id > 0 ? m_currentTrack.title : QStringLiteral("No track playing"); }
    QString currentArtist() const { return m_currentTrack.id > 0 ? m_currentTrack.artist : QStringLiteral("Select a song to start"); }
    QString currentAlbum() const { return m_currentTrack.album; }
    bool currentIsFavorite() const { return m_currentTrack.isFavorite; }
    bool currentHasArtwork() const { return m_currentTrack.id > 0 && m_db->hasArtwork(m_currentTrack.id); }
    int artworkRevision() const { return m_artworkRevision; }
    QVariantList audioDevices() const { return m_audioDevices; }
    QString currentDeviceId() const { return m_currentDeviceId; }
    QAbstractListModel *upcomingModel() const { return m_upcomingModel; }
    int queueCursor() const { return m_orderCursor; }
    int upcomingCount() const;

    void setMuted(bool m);

    Q_INVOKABLE void playTrackFromModel(TrackModel *model, int rowIndex);
    Q_INVOKABLE void playTrackById(int trackId);
    Q_INVOKABLE void playAllShuffled(TrackModel *model);
    Q_INVOKABLE void playNext(int trackId);
    Q_INVOKABLE void addToQueue(int trackId);
    Q_INVOKABLE void jumpToQueuePosition(int orderIndex);
    Q_INVOKABLE void removeFromQueue(int orderIndex);
    Q_INVOKABLE void clearUpcomingQueue();
    Q_INVOKABLE void togglePlayPause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(qint64 positionMs);
    Q_INVOKABLE void toggleShuffle();
    Q_INVOKABLE void cycleRepeatMode();
    void setShuffleEnabled(bool enabled);
    void setRepeatMode(int mode);
    Q_INVOKABLE void setAudioDevice(const QString &deviceId);
    Q_INVOKABLE void refreshAudioDevices();
    Q_INVOKABLE void syncFavoriteState(int trackId, bool isFavorite);
    Q_INVOKABLE void syncTrackMetadata(int trackId, bool artworkChanged);
    void applyExactDuration(int trackId, qint64 durationMs);
    Q_INVOKABLE void saveSession();
    Q_INVOKABLE QString formatTime(qint64 ms) const;
    Q_INVOKABLE QString currentFilePath() const { return m_currentTrack.filePath; }
    Q_INVOKABLE QString currentArtworkPath() const;

signals:
    void playbackStateChanged();
    void positionChanged();
    void durationChanged();
    void mutedChanged();
    void currentTrackChanged();
    void audioDevicesChanged();
    void queueChanged();
    void artworkUpdated();
    void trackMetadataEnriched();
    void playHistoryChanged();
    void playbackFailed(const QString &message);

private:
    void loadQueueIndex(int orderPos, bool autoPlay = true);
    void rebuildOrder(int anchorTrackIndex);
    void compactQueue();
    void restoreSession();
    void applyAudioDevice(const QString &deviceId);
    void handleEndOfMedia();

    // Audio pipeline control (GUI side; decoding/feeding runs in AudioWorker)
    qint64 currentPositionMs() const;
    void startPipeline(qint64 startMs);
    void stopPipeline(bool releaseResources = true);
    void handleDurationChanged(qint64 durationRaw);
    void handlePlaybackRateChanged();
    void applyVolume();
    double workerVolume() const;
    void handlePipelineFailure(const QString &message);
    void markCurrentPlayed();

    DatabaseManager *m_db;
    AppSettings *m_settings;
    SpectrumAnalyzer *m_analyzer;
    Equalizer *m_equalizer;

    QMediaDevices *m_mediaDevices;
    WindowsVolumeMixer *m_volumeMixer = nullptr;
    QThread m_audioThread;
    AudioWorker *m_worker = nullptr;
    PlaybackClockState m_clockState;
    QTimer *m_sessionTimer;

    QAudioDevice m_device;

    // Playback state
    bool m_playing = false;
    bool m_muted = false;
    bool m_syncFromMixer = false;
    bool m_pipelineStarted = false;
    bool m_currentMarkedPlayed = false;
    bool m_queueDirty = false;
    qint64 m_durationMs = 0;
    qint64 m_pausedPositionMs = 0;
    quint64 m_generation = 0;

    QVector<TrackItem> m_queue;
    QVector<int> m_playOrder;
    int m_orderCursor = -1;
    UpcomingQueueModel *m_upcomingModel = nullptr;
    TrackItem m_currentTrack;
    int m_artworkRevision = 1;
    qint64 m_restorePositionMs = -1;

    QVariantList m_audioDevices;
    QString m_currentDeviceId;
};
