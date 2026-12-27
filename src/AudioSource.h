#pragma once

#include <QString>
#include <QtGlobal>
#include <memory>

// Shared binary pipe header written once by sonora-ffmpeg-helper.exe to stdout.
struct FfmpegHelperHeader {
    char magic[4];      // "SNRM"
    quint32 status;     // 0 = OK, 1 = error (followed by UTF-8 message)
    qint64 durationMs;  // 0 if unknown
    quint32 sampleRate; // e.g. 44100 / 48000
    quint32 channels;   // always 2 (interleaved stereo float32 stream)
};
static_assert(sizeof(FfmpegHelperHeader) == 24, "FfmpegHelperHeader layout must remain 24 bytes");

struct AudioReadResult {
    enum class Status {
        Ok,
        WouldBlock,
        Eof,
        Error
    };
    Status status = Status::Eof;
    int frames = 0; // interleaved stereo float frames written to destination
};

// Coarse-grained audio decoder interface (virtual dispatch happens once per
// multi-thousand-frame chunk, never per sample).
class IAudioSource {
public:
    virtual ~IAudioSource() = default;

    // Opens filePath starting at startMs (already seeked/skipped by the source).
    virtual bool open(const QString &filePath, qint64 startMs,
                      int &outSampleRate, qint64 &outDurationMs,
                      QString &outError) = 0;

    virtual AudioReadResult readStereoFrames(float *outInterleavedStereo, int maxFrames) = 0;
    virtual void close() = 0;
    virtual QString lastError() const { return {}; }
};

bool isCoreAudioFormat(const QString &filePath);
std::unique_ptr<IAudioSource> createAudioSource(const QString &filePath);
