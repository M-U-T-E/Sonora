#pragma once

#include "AudioSource.h"

#include <vector>

#include "../third_party/dr_libs/dr_flac.h"
#include "../third_party/dr_libs/dr_mp3.h"
#include "../third_party/dr_libs/dr_wav.h"

// Native zero-FFmpeg audio decoder for core formats: MP3, FLAC, WAV.
// Supports instant native frame-accurate seeking and Unicode Windows paths.
class DrLibsAudioSource final : public IAudioSource {
public:
    DrLibsAudioSource() = default;
    ~DrLibsAudioSource() override;

    bool open(const QString &filePath, qint64 startMs,
              int &outSampleRate, qint64 &outDurationMs,
              QString &outError) override;
    AudioReadResult readStereoFrames(float *outInterleavedStereo, int maxFrames) override;
    void close() override;
    QString lastError() const override { return m_lastError; }

private:
    enum class Kind { None, Mp3, Flac, Wav };

    void downmixToStereo(const float *src, int frames, int srcChannels, float *dst) const;

    Kind m_kind = Kind::None;
    drmp3 m_mp3 {};
    drflac *m_flac = nullptr;
    drwav m_wav {};
    int m_channels = 2;
    int m_sampleRate = 48000;
    QString m_lastError;
    std::vector<float> m_scratch; // used only when source is mono or >2 channels
};
