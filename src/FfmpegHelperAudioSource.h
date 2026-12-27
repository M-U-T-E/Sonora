#pragma once

#include "AudioSource.h"

#include <QByteArray>
#include <memory>

class QProcess;

// Out-of-process FFmpeg audio decoder (sonora-ffmpeg-helper.exe).
// Spawned strictly for non-core formats (OGG, M4A, AAC, OPUS, WMA, AIFF).
// When closed (pause, stop, or switching back to MP3/FLAC/WAV), the helper
// exits so Windows immediately reclaims 100% of FFmpeg DLLs, threads & heap.
class FfmpegHelperAudioSource final : public IAudioSource {
public:
    FfmpegHelperAudioSource();
    ~FfmpegHelperAudioSource() override;

    static QString helperPath();
    static bool isAvailable();

    bool open(const QString &filePath, qint64 startMs,
              int &outSampleRate, qint64 &outDurationMs,
              QString &outError) override;
    AudioReadResult readStereoFrames(float *outInterleavedStereo, int maxFrames) override;
    void close() override;
    QString lastError() const override { return m_lastError; }

private:
    bool readExactHeader(FfmpegHelperHeader &header, int timeoutMs);

    std::unique_ptr<QProcess> m_proc;
    QByteArray m_pending;
    bool m_receivedAnyFrames = false;
    QString m_lastError;
};
