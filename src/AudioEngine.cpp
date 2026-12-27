#include "AudioEngine.h"
#include "AppSettings.h"
#include "DatabaseManager.h"
#include "Equalizer.h"
#include "SpectrumAnalyzer.h"
#include "TimeFormat.h"
#include "WindowsVolumeMixer.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>

namespace {
constexpr int kSessionSaveIntervalMs = 15000;
constexpr int kRepeatAll = 1;
constexpr int kRepeatOne = 2;
} // namespace

AudioEngine::AudioEngine(DatabaseManager *db, AppSettings *settings, SpectrumAnalyzer *analyzer,
                         Equalizer *equalizer, QObject *parent)
    : QObject(parent),
      m_db(db),
      m_settings(settings),
      m_analyzer(analyzer),
      m_equalizer(equalizer),
      m_mediaDevices(new QMediaDevices(this)),
      m_sessionTimer(new QTimer(this)) {
    m_upcomingModel = new UpcomingQueueModel(&m_queue, &m_playOrder, &m_orderCursor, m_db, this);

    m_analyzer->setSensitivity(m_settings->visualizerSensitivity());
    m_analyzer->setProfile(m_settings->visualizerProfile());
    m_analyzer->setVolumeLevel(m_settings->volume());

    // Dedicated audio thread: decoder, resampler, EQ, analyzer tap and sink
    // feeding all run here, independent of GUI repaints and window resizing.
    m_worker = new AudioWorker(m_equalizer, m_analyzer, &m_clockState);
    m_worker->moveToThread(&m_audioThread);
    connect(&m_audioThread, &QThread::finished, m_worker, &QObject::deleteLater);

    connect(m_worker, &AudioWorker::positionTick, this, [this](quint64 generation) {
        if (generation == m_generation && m_playing) emit positionChanged();
    }, Qt::QueuedConnection);
    connect(m_worker, &AudioWorker::sinkStarted, this, [this](quint64 generation) {
        if (generation == m_generation) {
            if (m_volumeMixer) m_volumeMixer->refreshSession();
            emit positionChanged();
        }
    }, Qt::QueuedConnection);
    connect(m_worker, &AudioWorker::durationDiscovered, this, [this](quint64 generation, qint64 raw) {
        if (generation != m_generation || !m_pipelineStarted) return;
        handleDurationChanged(raw);
    }, Qt::QueuedConnection);
    connect(m_worker, &AudioWorker::decoderError, this, [this](quint64 generation, const QString &message) {
        if (generation != m_generation) return;
        handlePipelineFailure(message);
    }, Qt::QueuedConnection);
    connect(m_worker, &AudioWorker::sinkFailed, this, [this](quint64 generation, const QString &message) {
        if (generation != m_generation) return;
        handlePipelineFailure(message);
    }, Qt::QueuedConnection);
    connect(m_worker, &AudioWorker::endOfMedia, this, [this](quint64 generation) {
        if (generation != m_generation || !m_pipelineStarted) return;
        handleEndOfMedia();
    }, Qt::QueuedConnection);
    m_audioThread.start();

    // Bind the app volume/mute to the Windows Volume Mixer entry for Sonora.
    m_volumeMixer = new WindowsVolumeMixer(this);
    connect(m_volumeMixer, &WindowsVolumeMixer::sessionBoundChanged, this,
            [this](bool) { applyVolume(); });
    connect(m_volumeMixer, &WindowsVolumeMixer::externalVolumeChanged, this,
            [this](double volume, bool muted) {
                // Update both values before applying so we don't echo the
                // change back to the session while the second setter runs.
                m_syncFromMixer = true;
                m_settings->setVolume(volume);
                setMuted(muted);
                m_syncFromMixer = false;
                applyVolume();
            });

    // Pick the persisted output device (or the system default).
    m_device = QMediaDevices::defaultAudioOutput();
    if (!m_settings->audioDeviceId().isEmpty()) {
        const QByteArray wanted = QByteArray::fromBase64(m_settings->audioDeviceId().toLatin1());
        const auto outputs = QMediaDevices::audioOutputs();
        for (const QAudioDevice &dev : outputs) {
            if (dev.id() == wanted) { m_device = dev; break; }
        }
    }
    refreshAudioDevices();
    connect(m_mediaDevices, &QMediaDevices::audioOutputsChanged, this, &AudioEngine::refreshAudioDevices);

    connect(m_settings, &AppSettings::volumeChanged, this, [this]() {
        applyVolume();
        m_analyzer->setVolumeLevel(m_settings->volume());
    });
    connect(m_settings, &AppSettings::playbackRateChanged, this, &AudioEngine::handlePlaybackRateChanged);
    connect(m_settings, &AppSettings::visualizerSettingsChanged, this, [this]() {
        m_analyzer->setSensitivity(m_settings->visualizerSensitivity());
        m_analyzer->setProfile(m_settings->visualizerProfile());
    });
    connect(m_settings, &AppSettings::audioDeviceChanged, this, [this]() {
        applyAudioDevice(m_settings->audioDeviceId());
    });

    m_sessionTimer->setInterval(kSessionSaveIntervalMs);
    connect(m_sessionTimer, &QTimer::timeout, this, [this]() {
        if (m_playing) saveSession();
        else m_sessionTimer->stop();
    });

    restoreSession();
}

AudioEngine::~AudioEngine() {
    saveSession();
    ++m_generation;
    m_pipelineStarted = false;
    m_clockState.startNs.store(0);
    if (m_audioThread.isRunning()) {
        m_audioThread.quit();
        m_audioThread.wait();
    }
    m_worker = nullptr;
}

int AudioEngine::upcomingCount() const {
    return std::max(0, static_cast<int>(m_playOrder.size()) - m_orderCursor - 1);
}

void AudioEngine::setMuted(bool m) {
    if (m_muted == m) return;
    m_muted = m;
    applyVolume();
    emit mutedChanged();
}

// ============================================================================
// Queue & transport
// ============================================================================

void AudioEngine::playTrackFromModel(TrackModel *model, int rowIndex) {
    if (!model) return;
    const auto &tracks = model->tracks();
    if (rowIndex < 0 || rowIndex >= tracks.size()) return;

    m_queue = tracks;
    rebuildOrder(rowIndex);
    loadQueueIndex(m_orderCursor);
}

void AudioEngine::playTrackById(int trackId) {
    const TrackItem item = m_db->getTrackById(trackId);
    if (item.id <= 0) return;

    m_queue = { item };
    m_playOrder = { 0 };
    m_orderCursor = 0;
    m_queueDirty = true;
    if (m_upcomingModel) m_upcomingModel->resetView();
    loadQueueIndex(0);
}

void AudioEngine::playAllShuffled(TrackModel *model) {
    if (!model || model->tracks().isEmpty()) return;
    if (!m_settings->shuffle()) m_settings->setShuffle(true);
    m_queue = model->tracks();
    static std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> dist(0, static_cast<int>(m_queue.size()) - 1);
    rebuildOrder(dist(rng));
    loadQueueIndex(0);
}

void AudioEngine::playNext(int trackId) {
    const TrackItem item = m_db->getTrackById(trackId);
    if (item.id <= 0) return;
    if (m_queue.isEmpty() || m_orderCursor < 0) {
        playTrackById(trackId);
        return;
    }

    const int newTrackIdx = static_cast<int>(m_queue.size());
    m_queue.push_back(item);
    const int insertPos = std::min(static_cast<int>(m_playOrder.size()), m_orderCursor + 1);
    const int upcomingOffset = insertPos - (m_orderCursor + 1);
    if (m_upcomingModel) m_upcomingModel->beginInsertUpcoming(upcomingOffset);
    m_playOrder.insert(insertPos, newTrackIdx);
    if (m_upcomingModel) m_upcomingModel->endInsertUpcoming();
    m_queueDirty = true;
    emit queueChanged();
    saveSession();
}

void AudioEngine::addToQueue(int trackId) {
    const TrackItem item = m_db->getTrackById(trackId);
    if (item.id <= 0) return;
    if (m_queue.isEmpty() || m_orderCursor < 0) {
        playTrackById(trackId);
        return;
    }

    const int newTrackIdx = static_cast<int>(m_queue.size());
    m_queue.push_back(item);
    const int upcomingOffset = static_cast<int>(m_playOrder.size()) - (m_orderCursor + 1);
    if (m_upcomingModel) m_upcomingModel->beginInsertUpcoming(upcomingOffset);
    m_playOrder.push_back(newTrackIdx);
    if (m_upcomingModel) m_upcomingModel->endInsertUpcoming();
    m_queueDirty = true;
    emit queueChanged();
    saveSession();
}

void AudioEngine::jumpToQueuePosition(int orderIndex) {
    if (orderIndex < 0 || orderIndex >= m_playOrder.size()) return;
    loadQueueIndex(orderIndex);
}

void AudioEngine::removeFromQueue(int orderIndex) {
    if (orderIndex <= m_orderCursor || orderIndex >= m_playOrder.size()) return;
    m_playOrder.removeAt(orderIndex);
    compactQueue();
    m_queueDirty = true;
    if (m_upcomingModel) m_upcomingModel->resetView();
    emit queueChanged();
    saveSession();
}

void AudioEngine::compactQueue() {
    QVector<TrackItem> newQueue;
    QVector<int> newOrder;
    newQueue.reserve(m_playOrder.size());
    newOrder.reserve(m_playOrder.size());
    for (int idx : m_playOrder) {
        if (idx < 0 || idx >= m_queue.size()) continue;
        newQueue.push_back(m_queue[idx]);
        newOrder.push_back(static_cast<int>(newQueue.size()) - 1);
    }
    m_queue = std::move(newQueue);
    m_playOrder = std::move(newOrder);
}

void AudioEngine::clearUpcomingQueue() {
    if (m_orderCursor < 0 || m_orderCursor + 1 >= m_playOrder.size()) return;
    m_playOrder.resize(m_orderCursor + 1);
    compactQueue();
    m_queueDirty = true;
    if (m_upcomingModel) m_upcomingModel->resetView();
    emit queueChanged();
    saveSession();
}

void AudioEngine::rebuildOrder(int anchorTrackIndex) {
    m_playOrder.resize(m_queue.size());
    std::iota(m_playOrder.begin(), m_playOrder.end(), 0);

    if (m_settings->shuffle() && m_queue.size() > 1) {
        static std::mt19937 rng(std::random_device{}());
        std::shuffle(m_playOrder.begin(), m_playOrder.end(), rng);
        auto it = std::find(m_playOrder.begin(), m_playOrder.end(), anchorTrackIndex);
        if (it != m_playOrder.end()) std::iter_swap(m_playOrder.begin(), it);
        m_orderCursor = 0;
    } else {
        m_orderCursor = std::clamp(anchorTrackIndex, 0, static_cast<int>(m_playOrder.size()) - 1);
    }
    m_queueDirty = true;
    if (m_upcomingModel) m_upcomingModel->resetView();
    emit queueChanged();
}

void AudioEngine::markCurrentPlayed() {
    if (m_currentTrack.id <= 0 || m_currentMarkedPlayed) return;
    m_currentMarkedPlayed = true;
    m_db->markTrackPlayed(m_currentTrack.id);
    ++m_currentTrack.playCount;
    emit playHistoryChanged();
}

void AudioEngine::loadQueueIndex(int orderPos, bool autoPlay) {
    if (m_queue.isEmpty() || orderPos < 0 || orderPos >= m_playOrder.size()) return;

    m_orderCursor = orderPos;
    const int trackIdx = m_playOrder[m_orderCursor];
    m_currentTrack = m_queue[trackIdx];
    m_currentTrack.isFavorite = m_db->isFavorite(m_currentTrack.id);
    m_currentTrack.hasArtwork = m_db->hasArtwork(m_currentTrack.id);
    m_durationMs = std::max<qint64>(0, m_currentTrack.durationMs);
    m_currentMarkedPlayed = false;

    stopPipeline(!autoPlay);
    m_pausedPositionMs = 0;

    const qint64 restorePos = m_restorePositionMs;
    m_restorePositionMs = -1;

    emit durationChanged();
    emit currentTrackChanged();
    if (m_upcomingModel) m_upcomingModel->resetView();
    emit queueChanged();

    if (autoPlay) {
        if (!m_playing) {
            m_playing = true;
            emit playbackStateChanged();
        }
        if (!m_sessionTimer->isActive()) m_sessionTimer->start();
        if (m_volumeMixer) m_volumeMixer->setActive(true);
        m_analyzer->setActive(true);
        markCurrentPlayed();
        startPipeline(0);
        saveSession();
    } else {
        if (m_playing) {
            m_playing = false;
            emit playbackStateChanged();
        }
        m_sessionTimer->stop();
        if (m_volumeMixer) m_volumeMixer->setActive(false);
        m_analyzer->setActive(false);
        if (restorePos > 0) {
            m_pausedPositionMs = m_durationMs > 0 ? std::min(restorePos, m_durationMs) : restorePos;
        }
        emit positionChanged();
    }
}

void AudioEngine::togglePlayPause() {
    if (m_currentTrack.id <= 0) return;

    if (m_playing) {
        m_pausedPositionMs = currentPositionMs();
        m_playing = false;
        m_sessionTimer->stop();
        if (m_volumeMixer) m_volumeMixer->setActive(false);
        stopPipeline();
        m_analyzer->setActive(false);
        emit playbackStateChanged();
        emit positionChanged();
        saveSession();
        return;
    }

    // Resume / start from the stored paused position. If playback was parked
    // at the very end (queue finished or the seek bar was dragged to the end),
    // restart from the beginning instead of playing the silent remainder.
    qint64 resumeMs = m_pausedPositionMs;
    if (m_durationMs > 0 && resumeMs >= m_durationMs - 300) resumeMs = 0;
    if (resumeMs != m_pausedPositionMs) {
        m_pausedPositionMs = resumeMs;
    }
    m_playing = true;
    if (!m_sessionTimer->isActive()) m_sessionTimer->start();
    if (m_volumeMixer) m_volumeMixer->setActive(true);
    m_analyzer->setActive(true);
    markCurrentPlayed();
    startPipeline(resumeMs);
    emit playbackStateChanged();
    saveSession();
}

void AudioEngine::stop() {
    const bool wasPlaying = m_playing;
    m_playing = false;
    m_sessionTimer->stop();
    if (m_volumeMixer) m_volumeMixer->setActive(false);
    stopPipeline();
    m_analyzer->setActive(false);
    m_pausedPositionMs = 0;
    if (wasPlaying) emit playbackStateChanged();
    emit positionChanged();
    saveSession();
}

void AudioEngine::next() {
    if (m_playOrder.isEmpty()) return;
    if (m_orderCursor + 1 < m_playOrder.size()) {
        loadQueueIndex(m_orderCursor + 1);
    } else if (m_settings->repeatMode() == kRepeatAll) {
        loadQueueIndex(0);
    }
}

void AudioEngine::previous() {
    if (m_playOrder.isEmpty()) return;
    if (position() > 3000) {
        seek(0);
        return;
    }
    if (m_orderCursor > 0) {
        loadQueueIndex(m_orderCursor - 1);
    } else if (m_settings->repeatMode() == kRepeatAll) {
        loadQueueIndex(static_cast<int>(m_playOrder.size()) - 1);
    } else {
        seek(0);
    }
}

void AudioEngine::seek(qint64 positionMs) {
    if (m_currentTrack.id <= 0) return;
    qint64 target = std::max<qint64>(0, positionMs);
    if (m_durationMs > 0) target = std::min(target, m_durationMs);
    m_pausedPositionMs = target;
    emit positionChanged();
    if (m_playing) startPipeline(target);
}

void AudioEngine::setShuffleEnabled(bool enabled) {
    if (m_settings->shuffle() == enabled) return;
    m_settings->setShuffle(enabled);
    if (!m_queue.isEmpty() && m_orderCursor >= 0 && m_orderCursor < m_playOrder.size()) {
        rebuildOrder(m_playOrder[m_orderCursor]);
    }
}

void AudioEngine::setRepeatMode(int mode) {
    m_settings->setRepeatMode(std::clamp(mode, 0, 2));
}

void AudioEngine::toggleShuffle() {
    setShuffleEnabled(!m_settings->shuffle());
}

void AudioEngine::cycleRepeatMode() {
    m_settings->setRepeatMode((m_settings->repeatMode() + 1) % 3);
}

// ============================================================================
// Devices & audio settings
// ============================================================================

void AudioEngine::refreshAudioDevices() {
    m_audioDevices.clear();
    if (!m_device.isNull()) {
        m_currentDeviceId = QString::fromLatin1(m_device.id().toBase64());
    } else {
        m_currentDeviceId.clear();
    }

    for (const QAudioDevice &dev : QMediaDevices::audioOutputs()) {
        QVariantMap entry;
        entry["id"] = QString::fromLatin1(dev.id().toBase64());
        entry["name"] = dev.description();
        entry["isDefault"] = dev.isDefault();
        m_audioDevices.append(entry);
    }
    emit audioDevicesChanged();
}

void AudioEngine::applyAudioDevice(const QString &deviceId) {
    QAudioDevice target = QMediaDevices::defaultAudioOutput();
    if (!deviceId.isEmpty()) {
        const QByteArray wanted = QByteArray::fromBase64(deviceId.toLatin1());
        for (const QAudioDevice &dev : QMediaDevices::audioOutputs()) {
            if (dev.id() == wanted) { target = dev; break; }
        }
    }
    if (target.isNull() || target.id() == m_device.id()) return;

    const qint64 resumeAt = currentPositionMs();
    m_device = target;
    m_currentDeviceId = QString::fromLatin1(m_device.id().toBase64());
    if (m_pipelineStarted) {
        if (m_playing) startPipeline(resumeAt);
        else stopPipeline();
    }
    emit audioDevicesChanged();
}

void AudioEngine::setAudioDevice(const QString &deviceId) {
    m_settings->setAudioDeviceId(deviceId);
}

// ============================================================================
// Audio pipeline control (GUI side). The heavy lifting (decode, resample, EQ,
// analyzer tap and sink writes) runs in AudioWorker on its own thread; here we
// only track transport state and post commands.
// ============================================================================

void AudioEngine::startPipeline(qint64 startMs) {
    // Only invalidate generation/clock here; AudioWorker::start() resets cleanly
    // while reusing QAudioSink and QAudioDecoder when device/format match.
    stopPipeline(m_currentTrack.id <= 0);
    if (m_currentTrack.id <= 0) return;

    const qint64 skipMs = std::max<qint64>(0, startMs);
    const double rate = m_settings->playbackRate() > 0.0 ? m_settings->playbackRate() : 1.0;
    const double volume = workerVolume();

    m_pausedPositionMs = skipMs;
    m_pipelineStarted = true;
    m_clockState.baseMs.store(skipMs);
    m_clockState.rate.store(rate);
    m_clockState.startNs.store(0);

    const quint64 generation = ++m_generation;
    if (!m_worker) return;

    AudioWorker *worker = m_worker;
    const QString filePath = m_currentTrack.filePath;
    const QByteArray deviceId = m_device.id();
    QMetaObject::invokeMethod(worker,
                              [worker, generation, filePath, skipMs, deviceId, rate, volume]() {
                                  worker->start(generation, filePath, skipMs, deviceId, rate, volume);
                              },
                              Qt::QueuedConnection);
}

void AudioEngine::stopPipeline(bool releaseResources) {
    ++m_generation;
    m_pipelineStarted = false;
    m_clockState.startNs.store(0);
    if (!releaseResources || !m_worker) return;
    AudioWorker *worker = m_worker;
    QMetaObject::invokeMethod(worker, [worker]() { worker->stop(); }, Qt::QueuedConnection);
}

double AudioEngine::workerVolume() const {
    // When the Windows audio session is bound, it owns the app volume (so the
    // Volume Mixer slider is the single source of truth) and the sink runs at
    // unity gain. Without a bound session fall back to scaling in the sink.
    if (m_volumeMixer && m_volumeMixer->isBound()) return 1.0;
    return m_muted ? 0.0 : std::clamp(m_settings->volume(), 0.0, 1.0);
}

void AudioEngine::applyVolume() {
    const double volume = std::clamp(m_settings->volume(), 0.0, 1.0);
    if (m_volumeMixer && !m_syncFromMixer) m_volumeMixer->apply(volume, m_muted);
    const double volumeForWorker = workerVolume();
    if (!m_worker) return;
    AudioWorker *worker = m_worker;
    QMetaObject::invokeMethod(worker,
                              [worker, volumeForWorker]() { worker->setVolume(volumeForWorker); },
                              Qt::QueuedConnection);
}

void AudioEngine::handlePipelineFailure(const QString &message) {
    stopPipeline();
    if (m_playing) {
        m_playing = false;
        m_sessionTimer->stop();
        if (m_volumeMixer) m_volumeMixer->setActive(false);
        m_analyzer->setActive(false);
        emit playbackStateChanged();
    }
    emit playbackFailed(message.isEmpty() ? QStringLiteral("Could not decode this audio file") : message);
}

void AudioEngine::handleDurationChanged(qint64 durationRaw) {
    if (!m_pipelineStarted || durationRaw <= 0) return;

    // Qt 6's FFmpeg decoder backend reports this value in milliseconds even
    // though the signal is documented in microseconds. Accept either unit:
    // anything that would mean more than 12 hours as milliseconds is treated
    // as microseconds.
    constexpr qint64 kMaxPlausibleMs = 12LL * 3600 * 1000;
    qint64 newDuration = durationRaw;
    if (newDuration > kMaxPlausibleMs) {
        newDuration /= 1000;
        if (newDuration < 1000 || newDuration > kMaxPlausibleMs) return;
    }

    // Library metadata is authoritative when present; the decoder only fills
    // in unknown durations or refines them when both values agree closely.
    const qint64 known = m_currentTrack.durationMs;
    if (known > 0) {
        const qint64 tolerance = std::max<qint64>(500, known / 100);
        if (std::abs(newDuration - known) > tolerance) return;
    }
    if (std::abs(newDuration - m_durationMs) <= 50) return;

    m_durationMs = newDuration;
    emit durationChanged();
    if (m_currentTrack.id > 0 && std::abs(m_currentTrack.durationMs - newDuration) > 300) {
        m_currentTrack.durationMs = newDuration;
        m_db->updateTrackMetadata(m_currentTrack.id, m_currentTrack.title,
                                  m_currentTrack.artist, m_currentTrack.album, newDuration);
        emit trackMetadataEnriched();
        emit currentTrackChanged();
    }
}

void AudioEngine::applyExactDuration(int trackId, qint64 durationMs) {
    if (trackId <= 0 || durationMs <= 0) return;
    if (m_currentTrack.id == trackId && std::abs(m_durationMs - durationMs) > 300) {
        m_durationMs = durationMs;
        m_currentTrack.durationMs = durationMs;
        for (auto &t : m_queue) {
            if (t.id == trackId) t.durationMs = durationMs;
        }
        m_db->updateTrackMetadata(trackId, m_currentTrack.title,
                                  m_currentTrack.artist, m_currentTrack.album, durationMs);
        emit durationChanged();
        emit trackMetadataEnriched();
        emit currentTrackChanged();
    }
}

void AudioEngine::handlePlaybackRateChanged() {
    const double rate = m_settings->playbackRate() > 0.0 ? m_settings->playbackRate() : 1.0;
    if (m_playing) {
        const qint64 pos = currentPositionMs();
        m_pausedPositionMs = pos;
        // Rebase the shared clock so the displayed position stays continuous
        // across the speed change.
        m_clockState.baseMs.store(pos);
        m_clockState.rate.store(rate);
        if (m_clockState.startNs.load() != 0) m_clockState.startNs.store(steadyNowNs());
    } else {
        m_clockState.rate.store(rate);
    }
    if (!m_worker) return;
    AudioWorker *worker = m_worker;
    QMetaObject::invokeMethod(worker, [worker, rate]() { worker->setPlaybackRate(rate); },
                              Qt::QueuedConnection);
}

void AudioEngine::handleEndOfMedia() {
    const int repeat = m_settings->repeatMode();
    if (repeat == kRepeatOne) {
        startPipeline(0);
        return;
    }
    if (m_orderCursor + 1 < m_playOrder.size()) {
        loadQueueIndex(m_orderCursor + 1);
        return;
    }
    if (repeat == kRepeatAll && !m_playOrder.isEmpty()) {
        loadQueueIndex(0);
        return;
    }

    // End of the queue: stop cleanly and park at the end of the last track.
    stopPipeline();
    m_pausedPositionMs = m_durationMs;
    if (m_playing) {
        m_playing = false;
        m_sessionTimer->stop();
        if (m_volumeMixer) m_volumeMixer->setActive(false);
        m_analyzer->setActive(false);
        emit playbackStateChanged();
    }
    emit positionChanged();
    saveSession();
}

qint64 AudioEngine::currentPositionMs() const {
    if (m_playing && m_pipelineStarted) {
        const qint64 startNs = m_clockState.startNs.load(std::memory_order_acquire);
        if (startNs != 0) {
            const qint64 elapsedNs = std::max<qint64>(0, steadyNowNs() - startNs);
            const double rate = m_clockState.rate.load(std::memory_order_relaxed);
            qint64 pos = m_clockState.baseMs.load(std::memory_order_relaxed)
                         + static_cast<qint64>((elapsedNs / 1000000.0) * rate);
            if (m_durationMs > 0) pos = std::min(pos, m_durationMs);
            return std::max<qint64>(0, pos);
        }
    }
    return std::max<qint64>(0, m_pausedPositionMs);
}

// ============================================================================
// Favorites, formatting, session
// ============================================================================

void AudioEngine::syncFavoriteState(int trackId, bool isFavorite) {
    if (m_currentTrack.id == trackId) {
        m_currentTrack.isFavorite = isFavorite;
        emit currentTrackChanged();
    }
    for (auto &t : m_queue) {
        if (t.id == trackId) t.isFavorite = isFavorite;
    }
}

void AudioEngine::syncTrackMetadata(int trackId, bool artworkChanged) {
    if (trackId <= 0) return;
    const TrackItem fresh = m_db->getTrackById(trackId);
    if (fresh.id <= 0) return;

    bool queueTouched = false;
    for (auto &t : m_queue) {
        if (t.id == trackId) {
            t.title = fresh.title;
            t.artist = fresh.artist;
            t.album = fresh.album;
            t.hasArtwork = fresh.hasArtwork;
            queueTouched = true;
        }
    }
    if (queueTouched) {
        if (m_upcomingModel) m_upcomingModel->notifyTrackUpdated(trackId);
        emit queueChanged();
    }

    if (m_currentTrack.id == trackId) {
        m_currentTrack.title = fresh.title;
        m_currentTrack.artist = fresh.artist;
        m_currentTrack.album = fresh.album;
        m_currentTrack.hasArtwork = fresh.hasArtwork;
        emit currentTrackChanged();
        emit trackMetadataEnriched();
    }

    if (artworkChanged) {
        ++m_artworkRevision;
        emit artworkUpdated();
    }
}

QString AudioEngine::formatTime(qint64 ms) const {
    return TimeFormat::format(ms);
}

QString AudioEngine::currentArtworkPath() const {
    if (m_currentTrack.id <= 0) return {};
    return m_db->artworkPathForTrack(m_currentTrack.id);
}

void AudioEngine::saveSession() {
    if (m_queue.isEmpty() || m_orderCursor < 0 || m_orderCursor >= m_playOrder.size()) return;
    QHash<QString, QString> batch;
    batch.reserve(3);
    if (m_queueDirty) {
        QStringList ids;
        ids.reserve(m_playOrder.size());
        for (int idx : m_playOrder) {
            if (idx >= 0 && idx < m_queue.size()) ids.append(QString::number(m_queue[idx].id));
        }
        batch.insert(QStringLiteral("session_queue"), ids.join(QLatin1Char(',')));
        m_queueDirty = false;
    }
    batch.insert(QStringLiteral("session_cursor"), QString::number(m_orderCursor));
    batch.insert(QStringLiteral("session_position"), QString::number(std::max<qint64>(0, currentPositionMs())));
    m_db->setSettingsBatch(batch);
}

void AudioEngine::restoreSession() {
    const QStringList parts = m_db->getSetting(QStringLiteral("session_queue"), QString())
                                  .split(QLatin1Char(','), Qt::SkipEmptyParts);
    if (parts.isEmpty()) return;

    QVector<int> ids;
    ids.reserve(parts.size());
    for (const QString &part : parts) {
        bool ok = false;
        const int id = part.toInt(&ok);
        if (ok && id > 0) ids.push_back(id);
    }
    if (ids.isEmpty()) return;

    QVector<TrackItem> ordered = m_db->getTracksByIds(ids);
    if (ordered.isEmpty()) return;

    m_queue = std::move(ordered);
    m_playOrder.resize(m_queue.size());
    std::iota(m_playOrder.begin(), m_playOrder.end(), 0);
    m_queueDirty = false;

    const int cursor = std::clamp(m_db->getSetting(QStringLiteral("session_cursor"), QStringLiteral("0")).toInt(),
                                  0, static_cast<int>(m_queue.size()) - 1);
    m_restorePositionMs = m_db->getSetting(QStringLiteral("session_position"), QStringLiteral("0")).toLongLong();
    loadQueueIndex(cursor, false);
}
