#include "DrLibsAudioSource.h"
#include "FfmpegHelperAudioSource.h"

#include <QFile>
#include <QFileInfo>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
// O(1) MP3 duration reader: skips ID3v2, checks Xing/Info/VBRI VBR headers for
// exact frame count, and falls back to CBR bitrate calculation. Avoids scanning
// the entire file (crucial for large or cloud-mounted libraries like Google Drive).
qint64 estimateMp3DurationMs(const QString &filePath) {
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return 0;
    const qint64 fileSize = f.size();
    if (fileSize <= 128) return 0;

    qint64 audioStart = 0;
    const QByteArray id3 = f.read(10);
    if (id3.size() == 10 && id3.startsWith("ID3")) {
        const auto *b = reinterpret_cast<const unsigned char *>(id3.constData());
        const qint64 tagSize = ((static_cast<qint64>(b[6]) & 0x7F) << 21)
                             | ((static_cast<qint64>(b[7]) & 0x7F) << 14)
                             | ((static_cast<qint64>(b[8]) & 0x7F) << 7)
                             |  (static_cast<qint64>(b[9]) & 0x7F);
        audioStart = 10 + tagSize + ((b[5] & 0x10) ? 10 : 0);
        if (audioStart >= fileSize) return 0;
    }

    if (!f.seek(audioStart)) return 0;
    const QByteArray chunk = f.read(65536);
    const auto *d = reinterpret_cast<const unsigned char *>(chunk.constData());
    const qsizetype n = chunk.size();

    static constexpr int kBitrateV1L3[16] = { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 0 };
    static constexpr int kBitrateV2L3[16] = { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160, 0 };
    static constexpr int kSampleRates[4][3] = {
        { 11025, 12000, 8000 },  // MPEG 2.5
        { 0, 0, 0 },             // reserved
        { 22050, 24000, 16000 }, // MPEG 2
        { 44100, 48000, 32000 }  // MPEG 1
    };

    auto readBE32 = [](const unsigned char *p) -> quint32 {
        return (static_cast<quint32>(p[0]) << 24) | (static_cast<quint32>(p[1]) << 16)
             | (static_cast<quint32>(p[2]) << 8)  |  static_cast<quint32>(p[3]);
    };

    for (qsizetype i = 0; i + 4 <= n; ++i) {
        if (d[i] != 0xFF || (d[i + 1] & 0xE0) != 0xE0) continue;
        const int version = (d[i + 1] >> 3) & 0x03; // 3 = V1, 2 = V2, 0 = V2.5
        const int layer = (d[i + 1] >> 1) & 0x03;   // 1 = Layer III
        const int brIdx = (d[i + 2] >> 4) & 0x0F;
        const int srIdx = (d[i + 2] >> 2) & 0x03;
        const int channelMode = (d[i + 3] >> 6) & 0x03; // 3 = mono
        if (version == 1 || layer != 1 || srIdx == 3 || brIdx == 0 || brIdx == 15) continue;

        const int sampleRate = kSampleRates[version][srIdx];
        const int bitrateKbps = (version == 3) ? kBitrateV1L3[brIdx] : kBitrateV2L3[brIdx];
        if (sampleRate <= 0 || bitrateKbps <= 0) continue;

        const int samplesPerFrame = (version == 3) ? 1152 : 576;
        const int sideInfoSize = (version == 3)
            ? (channelMode == 3 ? 17 : 32)
            : (channelMode == 3 ? 9 : 17);
        const qsizetype xingOff = i + 4 + sideInfoSize;

        // Check Xing / Info VBR header for exact frame count.
        if (xingOff + 12 <= n && (std::memcmp(d + xingOff, "Xing", 4) == 0
                                  || std::memcmp(d + xingOff, "Info", 4) == 0)) {
            const quint32 flags = readBE32(d + xingOff + 4);
            if (flags & 0x01u) {
                const quint32 totalFrames = readBE32(d + xingOff + 8);
                if (totalFrames > 0) {
                    return static_cast<qint64>(
                        (static_cast<quint64>(totalFrames) * samplesPerFrame * 1000ULL)
                        / static_cast<quint64>(sampleRate));
                }
            }
        }

        // Check Fraunhofer VBRI header.
        const qsizetype vbriOff = i + 36;
        if (vbriOff + 18 <= n && std::memcmp(d + vbriOff, "VBRI", 4) == 0) {
            const quint32 totalFrames = readBE32(d + vbriOff + 14);
            if (totalFrames > 0) {
                return static_cast<qint64>(
                    (static_cast<quint64>(totalFrames) * samplesPerFrame * 1000ULL)
                    / static_cast<quint64>(sampleRate));
            }
        }

        // CBR estimate (subtract trailing 128-byte ID3v1 tag if present).
        const qint64 audioBytes = std::max<qint64>(0, fileSize - (audioStart + i) - 128);
        return (audioBytes * 8LL) / bitrateKbps;
    }
    return 0;
}
} // namespace

bool isCoreAudioFormat(const QString &filePath) {
    const QString ext = QFileInfo(filePath).suffix().toLower();
    return ext == QLatin1String("mp3")
           || ext == QLatin1String("flac")
           || ext == QLatin1String("wav");
}

std::unique_ptr<IAudioSource> createAudioSource(const QString &filePath) {
    if (isCoreAudioFormat(filePath)) {
        return std::make_unique<DrLibsAudioSource>();
    }
    return std::make_unique<FfmpegHelperAudioSource>();
}

DrLibsAudioSource::~DrLibsAudioSource() {
    close();
}

void DrLibsAudioSource::close() {
    switch (m_kind) {
    case Kind::Mp3:
        drmp3_uninit(&m_mp3);
        break;
    case Kind::Flac:
        if (m_flac) {
            drflac_close(m_flac);
            m_flac = nullptr;
        }
        break;
    case Kind::Wav:
        drwav_uninit(&m_wav);
        break;
    case Kind::None:
        break;
    }
    m_kind = Kind::None;
    m_lastError.clear();
}

bool DrLibsAudioSource::open(const QString &filePath, qint64 startMs,
                             int &outSampleRate, qint64 &outDurationMs,
                             QString &outError) {
    close();
    const QString ext = QFileInfo(filePath).suffix().toLower();
#ifdef Q_OS_WIN
    const wchar_t *wpath = reinterpret_cast<const wchar_t *>(filePath.utf16());
#endif
    const QByteArray pathUtf8 = filePath.toUtf8();

    outDurationMs = 0;
    bool ok = false;

    if (ext == QLatin1String("mp3")) {
#ifdef Q_OS_WIN
        ok = drmp3_init_file_w(&m_mp3, wpath, nullptr) != DRMP3_FALSE;
#else
        ok = drmp3_init_file(&m_mp3, pathUtf8.constData(), nullptr) != DRMP3_FALSE;
#endif
        if (ok) {
            m_kind = Kind::Mp3;
            m_channels = std::max(1, static_cast<int>(m_mp3.channels));
            m_sampleRate = static_cast<int>(m_mp3.sampleRate);
            if (startMs == 0) {
                outDurationMs = estimateMp3DurationMs(filePath);
            }
            if (startMs > 0 && m_sampleRate > 0) {
                const drmp3_uint64 target = static_cast<drmp3_uint64>(
                    std::llround(static_cast<double>(startMs) * m_sampleRate / 1000.0));
                drmp3_seek_to_pcm_frame(&m_mp3, target);
            }
        }
    } else if (ext == QLatin1String("flac")) {
#ifdef Q_OS_WIN
        m_flac = drflac_open_file_w(wpath, nullptr);
#else
        m_flac = drflac_open_file(pathUtf8.constData(), nullptr);
#endif
        if (m_flac) {
            ok = true;
            m_kind = Kind::Flac;
            m_channels = std::max(1, static_cast<int>(m_flac->channels));
            m_sampleRate = static_cast<int>(m_flac->sampleRate);
            if (m_sampleRate > 0 && m_flac->totalPCMFrameCount > 0) {
                outDurationMs = static_cast<qint64>(
                    (m_flac->totalPCMFrameCount * 1000ULL) / static_cast<drflac_uint64>(m_sampleRate));
            }
            if (startMs > 0 && m_sampleRate > 0) {
                const drflac_uint64 target = static_cast<drflac_uint64>(
                    std::llround(static_cast<double>(startMs) * m_sampleRate / 1000.0));
                drflac_seek_to_pcm_frame(m_flac, target);
            }
        }
    } else if (ext == QLatin1String("wav")) {
#ifdef Q_OS_WIN
        ok = drwav_init_file_w(&m_wav, wpath, nullptr) != DRWAV_FALSE;
#else
        ok = drwav_init_file(&m_wav, pathUtf8.constData(), nullptr) != DRWAV_FALSE;
#endif
        if (ok) {
            m_kind = Kind::Wav;
            m_channels = std::max(1, static_cast<int>(m_wav.channels));
            m_sampleRate = static_cast<int>(m_wav.sampleRate);
            if (m_sampleRate > 0 && m_wav.totalPCMFrameCount > 0) {
                outDurationMs = static_cast<qint64>(
                    (m_wav.totalPCMFrameCount * 1000ULL) / static_cast<drwav_uint64>(m_sampleRate));
            }
            if (startMs > 0 && m_sampleRate > 0) {
                const drwav_uint64 target = static_cast<drwav_uint64>(
                    std::llround(static_cast<double>(startMs) * m_sampleRate / 1000.0));
                drwav_seek_to_pcm_frame(&m_wav, target);
            }
        }
    }

    if (!ok || m_sampleRate < 1000) {
        close();
        outError = QStringLiteral("Could not open audio file: %1").arg(QFileInfo(filePath).fileName());
        m_lastError = outError;
        return false;
    }

    outSampleRate = m_sampleRate;
    return true;
}

void DrLibsAudioSource::downmixToStereo(const float *src, int frames, int srcChannels, float *dst) const {
    if (srcChannels == 1) {
        for (int i = 0; i < frames; ++i) {
            const float v = src[i];
            dst[i * 2] = v;
            dst[i * 2 + 1] = v;
        }
    } else {
        for (int i = 0; i < frames; ++i) {
            const int base = i * srcChannels;
            dst[i * 2] = src[base];
            dst[i * 2 + 1] = src[base + 1];
        }
    }
}

AudioReadResult DrLibsAudioSource::readStereoFrames(float *outInterleavedStereo, int maxFrames) {
    if (m_kind == Kind::None || !outInterleavedStereo || maxFrames <= 0) {
        return { AudioReadResult::Status::Eof, 0 };
    }

    // Fast path: stereo source decodes directly into caller's output buffer.
    float *target = outInterleavedStereo;
    if (m_channels != 2) {
        const size_t needed = static_cast<size_t>(maxFrames) * static_cast<size_t>(m_channels);
        if (m_scratch.size() < needed) m_scratch.resize(needed);
        target = m_scratch.data();
    }

    uint64_t got = 0;
    switch (m_kind) {
    case Kind::Mp3:
        got = drmp3_read_pcm_frames_f32(&m_mp3, static_cast<drmp3_uint64>(maxFrames), target);
        break;
    case Kind::Flac:
        got = drflac_read_pcm_frames_f32(m_flac, static_cast<drflac_uint64>(maxFrames), target);
        break;
    case Kind::Wav:
        got = drwav_read_pcm_frames_f32(&m_wav, static_cast<drwav_uint64>(maxFrames), target);
        break;
    case Kind::None:
        break;
    }

    if (got == 0) {
        return { AudioReadResult::Status::Eof, 0 };
    }
    const int frames = static_cast<int>(got);
    if (m_channels != 2) {
        downmixToStereo(target, frames, m_channels, outInterleavedStereo);
    }
    return { AudioReadResult::Status::Ok, frames };
}
