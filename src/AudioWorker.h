#pragma once

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <QtGlobal>

#include <atomic>
#include <chrono>
#include <memory>
#include <vector>

#include "AudioSource.h"

class QIODevice;
class Equalizer;
class SpectrumAnalyzer;

// Position clock shared between the audio worker thread (writer) and the GUI
// thread (reader). All fields are atomics, so currentPositionMs() never blocks
// on the audio thread.
struct PlaybackClockState {
    std::atomic<qint64> baseMs{0};
    std::atomic<qint64> startNs{0}; // steady-clock ns when the sink opened; 0 = idle
    std::atomic<double> rate{1.0};
};

inline qint64 steadyNowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Dedicated audio-thread worker. Decodes MP3/FLAC/WAV in-process via dr_libs
// (zero FFmpeg in SonoraApp.exe) and spawns the disposable sonora-ffmpeg-helper
// subprocess strictly while an extended format (OGG/M4A/AAC/OPUS/WMA/AIFF) plays.
class AudioWorker : public QObject {
    Q_OBJECT

public:
    AudioWorker(Equalizer *equalizer, SpectrumAnalyzer *analyzer,
                PlaybackClockState *clock, QObject *parent = nullptr);
    ~AudioWorker() override;

public slots:
    void start(quint64 generation, const QString &filePath, qint64 startMs,
               const QByteArray &deviceId, double playbackRate, double volume);
    void stop();
    void setVolume(double volume);
    void setPlaybackRate(double rate);

signals:
    void positionTick(quint64 generation);
    void sinkStarted(quint64 generation);
    void durationDiscovered(quint64 generation, qint64 durationRaw);
    void decoderError(quint64 generation, const QString &message);
    void sinkFailed(quint64 generation, const QString &message);
    void endOfMedia(quint64 generation);

private:
    void ensureObjects();
    void ensureSink(const QAudioFormat &desiredFormat);
    void startSinkIfNeeded();
    void stopInternal(bool keepSink = false);
    void feedSink();
    void handleDecoderBuffer();
    void emitEndOfMedia();
    void updateResampleStep();
    QAudioFormat chooseSinkFormat(const QAudioDevice &device) const;
    void writeOutputFrames(const float *stereo, int frames, int bpf);

    // Pre-allocated power-of-two circular buffer storing interleaved stereo frames.
    void ringClear();
    void ringEnsureExtra(size_t extraFrames);
    void ringPushBlock(const float *stereo, int frames);

    Equalizer *m_equalizer;
    SpectrumAnalyzer *m_analyzer;
    PlaybackClockState *m_clock;

    std::unique_ptr<IAudioSource> m_source;
    QAudioSink *m_sink = nullptr;
    QByteArray m_sinkDeviceId;
    QIODevice *m_sinkDevice = nullptr;
    QAudioFormat m_sinkFormat;
    QAudioDevice m_device;
    QTimer *m_feedTimer = nullptr;

    quint64 m_generation = 0;
    bool m_running = false;
    bool m_sinkStarted = false;
    bool m_sinkEndArmed = false;
    bool m_decoderFinished = false;
    bool m_endEmitted = false;
    int m_uiTick = 0;

    double m_volume = 0.75;
    double m_rate = 1.0;

    // Reusable buffers — no per-tick heap allocations during steady playback.
    std::vector<float> m_pcmRing;
    size_t m_ringCapacityFrames = 65536; // ~1.36 s @ 48 kHz stereo (512 KB)
    size_t m_ringMask = 65535;
    size_t m_ringHead = 0;
    size_t m_ringCount = 0;
    std::vector<float> m_decodeBuf;
    std::vector<float> m_mixBuf;
    QByteArray m_outBuf;

    double m_phase = 0.0;
    double m_step = 1.0;
    double m_sourceRate = 48000.0;
    qint64 m_startMs = 0;
};
