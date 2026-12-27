#include "AudioWorker.h"
#include "Equalizer.h"
#include "SpectrumAnalyzer.h"

#include <QAudio>
#include <QAudioDevice>
#include <QIODevice>
#include <QMediaDevices>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace {
constexpr int kFeedIntervalMs = 20;
constexpr int kSinkBufferMs = 180;
constexpr int kUiTicksPerPositionUpdate = 3; // ~60 ms UI position ticks
constexpr size_t kInitialRingFrames = 65536; // power of two (~1.36 s @ 48 kHz)
constexpr size_t kInitialMixFrames = 4096;
constexpr int kDecodeChunkFrames = 2048;
} // namespace

AudioWorker::AudioWorker(Equalizer *equalizer, SpectrumAnalyzer *analyzer,
                         PlaybackClockState *clock, QObject *parent)
    : QObject(parent),
      m_equalizer(equalizer),
      m_analyzer(analyzer),
      m_clock(clock),
      m_pcmRing(kInitialRingFrames * 2, 0.0f),
      m_ringCapacityFrames(kInitialRingFrames),
      m_ringMask(kInitialRingFrames - 1),
      m_decodeBuf(static_cast<size_t>(kDecodeChunkFrames) * 2, 0.0f) {
    m_mixBuf.reserve(kInitialMixFrames * 2);
}

AudioWorker::~AudioWorker() {
    stopInternal(false);
}

void AudioWorker::ensureObjects() {
    if (!m_feedTimer) {
        m_feedTimer = new QTimer(this);
        m_feedTimer->setInterval(kFeedIntervalMs);
        m_feedTimer->setTimerType(Qt::PreciseTimer);
        connect(m_feedTimer, &QTimer::timeout, this, &AudioWorker::feedSink);
    }
}

// ============================================================================
// Ring buffer helpers (interleaved stereo float pairs)
// ============================================================================

void AudioWorker::ringClear() {
    m_ringHead = 0;
    m_ringCount = 0;
}

void AudioWorker::ringEnsureExtra(size_t extraFrames) {
    if (m_ringCount + extraFrames <= m_ringCapacityFrames) return;
    size_t newCap = m_ringCapacityFrames;
    while (newCap < m_ringCount + extraFrames) newCap <<= 1;

    std::vector<float> grown(newCap * 2, 0.0f);
    for (size_t i = 0; i < m_ringCount; ++i) {
        const size_t src = ((m_ringHead + i) & m_ringMask) * 2;
        grown[i * 2] = m_pcmRing[src];
        grown[i * 2 + 1] = m_pcmRing[src + 1];
    }
    m_pcmRing = std::move(grown);
    m_ringCapacityFrames = newCap;
    m_ringMask = newCap - 1;
    m_ringHead = 0;
}

void AudioWorker::ringPushBlock(const float *stereo, int frames) {
    if (!stereo || frames <= 0) return;
    const size_t n = static_cast<size_t>(frames);
    ringEnsureExtra(n);
    const size_t writeStart = (m_ringHead + m_ringCount) & m_ringMask;
    const size_t firstPart = std::min(n, m_ringCapacityFrames - writeStart);
    std::memcpy(m_pcmRing.data() + writeStart * 2, stereo, firstPart * 2 * sizeof(float));
    if (firstPart < n) {
        const size_t rem = n - firstPart;
        std::memcpy(m_pcmRing.data(), stereo + firstPart * 2, rem * 2 * sizeof(float));
    }
    m_ringCount += n;
}

// ============================================================================
// Worker-thread control
// ============================================================================

void AudioWorker::start(quint64 generation, const QString &filePath, qint64 startMs,
                        const QByteArray &deviceId, double playbackRate, double volume) {
    ensureObjects();

    QAudioDevice nextDevice = QMediaDevices::defaultAudioOutput();
    if (!deviceId.isEmpty()) {
        const auto outputs = QMediaDevices::audioOutputs();
        for (const QAudioDevice &dev : outputs) {
            if (dev.id() == deviceId) { nextDevice = dev; break; }
        }
    }
    const QAudioFormat desiredFormat = chooseSinkFormat(nextDevice);
    const bool canReuseSink = m_sink != nullptr
                              && m_sinkDeviceId == nextDevice.id()
                              && m_sinkFormat == desiredFormat;

    stopInternal(canReuseSink);
    m_device = nextDevice;

    m_generation = generation;
    m_rate = playbackRate > 0.0 ? playbackRate : 1.0;
    m_volume = std::clamp(volume, 0.0, 1.0);
    m_startMs = std::max<qint64>(0, startMs);
    m_decoderFinished = false;
    m_endEmitted = false;
    m_uiTick = 0;
    m_phase = 0.0;
    ringClear();

    m_source = createAudioSource(filePath);
    int sampleRate = 48000;
    qint64 durationMs = 0;
    QString err;
    if (!m_source->open(filePath, m_startMs, sampleRate, durationMs, err)) {
        m_source.reset();
        emit decoderError(m_generation,
                          err.isEmpty() ? QStringLiteral("Could not decode this audio file") : err);
        return;
    }

    m_sourceRate = static_cast<double>(sampleRate > 0 ? sampleRate : 48000);
    if (durationMs > 0) {
        emit durationDiscovered(m_generation, durationMs);
    }

    ensureSink(desiredFormat);
    updateResampleStep();
    m_equalizer->reset();

    m_clock->baseMs.store(m_startMs);
    m_clock->rate.store(m_rate);
    m_clock->startNs.store(0);

    m_running = true;
    handleDecoderBuffer();
    if (!m_sinkStarted && m_ringCount >= 2) startSinkIfNeeded();
    if (m_running && !m_feedTimer->isActive()) m_feedTimer->start();
}

void AudioWorker::stop() {
    stopInternal(false);
}

void AudioWorker::setVolume(double volume) {
    m_volume = std::clamp(volume, 0.0, 1.0);
    if (m_sink) m_sink->setVolume(m_volume);
}

void AudioWorker::setPlaybackRate(double rate) {
    if (!(rate > 0.0)) rate = 1.0;
    m_rate = rate;
    updateResampleStep();
}

void AudioWorker::stopInternal(bool keepSink) {
    if (m_feedTimer) m_feedTimer->stop();
    if (m_source) {
        // Closes dr_libs handle or terminates sonora-ffmpeg-helper.exe immediately.
        m_source->close();
        m_source.reset();
    }
    if (m_sink) {
        if (keepSink) {
            m_sink->reset();
        } else {
            m_sink->stop();
            delete m_sink;
            m_sink = nullptr;
            m_sinkDeviceId.clear();
        }
    }
    m_sinkDevice = nullptr;
    m_sinkStarted = false;
    m_sinkEndArmed = false;
    m_running = false;
    m_endEmitted = false;
    m_decoderFinished = false;
    ringClear();
    m_phase = 0.0;
    m_startMs = 0;
    m_clock->startNs.store(0);
}

// ============================================================================
// Audio pipeline: IAudioSource -> resampler -> EQ -> analyzer tap -> sink
// ============================================================================

QAudioFormat AudioWorker::chooseSinkFormat(const QAudioDevice &device) const {
    QAudioFormat fmt;
    fmt.setSampleRate(48000);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Float);
    if (!device.isNull() && device.isFormatSupported(fmt)) return fmt;

    fmt.setSampleFormat(QAudioFormat::Int16);
    if (!device.isNull() && device.isFormatSupported(fmt)) return fmt;

    if (!device.isNull()) {
        const QAudioFormat preferred = device.preferredFormat();
        if (preferred.isValid()) return preferred;
    }

    fmt.setSampleRate(44100);
    fmt.setSampleFormat(QAudioFormat::Int16);
    return fmt;
}

void AudioWorker::ensureSink(const QAudioFormat &desiredFormat) {
    if (m_sink && m_sinkDeviceId == m_device.id() && m_sinkFormat == desiredFormat) {
        m_sink->setVolume(m_volume);
        return;
    }
    if (m_sink) {
        m_sink->stop();
        delete m_sink;
        m_sink = nullptr;
    }
    m_sinkFormat = desiredFormat;
    m_sinkDeviceId = m_device.id();
    m_sink = new QAudioSink(m_device, m_sinkFormat, this);
    m_sink->setVolume(m_volume);
    const qint32 bytes = m_sinkFormat.bytesForDuration(kSinkBufferMs * 1000);
    if (bytes > 0) m_sink->setBufferSize(bytes);
}

void AudioWorker::updateResampleStep() {
    const int sinkRate = m_sinkFormat.sampleRate() > 0 ? m_sinkFormat.sampleRate() : 48000;
    m_step = (m_sourceRate / static_cast<double>(sinkRate)) * m_rate;
}

void AudioWorker::startSinkIfNeeded() {
    if (m_sinkStarted || !m_running) return;
    ensureSink(chooseSinkFormat(m_device));
    if (!m_sink) return;
    m_sink->setVolume(m_volume);
    m_sinkDevice = m_sink->start();
    if (!m_sinkDevice) {
        const quint64 generation = m_generation;
        stopInternal(false);
        emit sinkFailed(generation, QStringLiteral("Could not open the audio output device"));
        return;
    }
    m_sinkStarted = true;
    m_sinkEndArmed = false;
    const double sinkRate = m_sinkFormat.sampleRate() > 0 ? m_sinkFormat.sampleRate() : 48000.0;
    m_equalizer->prepare(sinkRate);
    m_equalizer->reset();
    m_clock->baseMs.store(m_startMs);
    m_clock->rate.store(m_rate);
    m_clock->startNs.store(steadyNowNs());
    emit sinkStarted(m_generation);
    emit positionTick(m_generation);
}

void AudioWorker::writeOutputFrames(const float *stereo, int frames, int bpf) {
    const qsizetype totalBytes = static_cast<qsizetype>(frames) * bpf;
    if (m_outBuf.size() < totalBytes) m_outBuf.resize(totalBytes);

    char *dst = m_outBuf.data();
    const int channels = m_sinkFormat.channelCount();
    const auto fmt = m_sinkFormat.sampleFormat();

    auto writeOne = [&dst, fmt](float v) {
        v = std::clamp(v, -1.0f, 1.0f);
        switch (fmt) {
        case QAudioFormat::Float:
            std::memcpy(dst, &v, sizeof(float));
            dst += sizeof(float);
            break;
        case QAudioFormat::Int16: {
            const qint16 s = static_cast<qint16>(v * 32767.0f);
            std::memcpy(dst, &s, sizeof(s));
            dst += sizeof(s);
            break;
        }
        case QAudioFormat::Int32: {
            const qint32 s = static_cast<qint32>(static_cast<double>(v) * 2147483647.0);
            std::memcpy(dst, &s, sizeof(s));
            dst += sizeof(s);
            break;
        }
        case QAudioFormat::UInt8: {
            *dst++ = static_cast<char>(std::clamp(v * 127.0f + 128.0f, 0.0f, 255.0f));
            break;
        }
        default:
            break;
        }
    };

    if (channels == 2 && fmt == QAudioFormat::Float) {
        auto *outF = reinterpret_cast<float *>(dst);
        for (int i = 0; i < frames * 2; ++i) {
            outF[i] = std::clamp(stereo[i], -1.0f, 1.0f);
        }
    } else if (channels == 2 && fmt == QAudioFormat::Int16) {
        auto *outI = reinterpret_cast<qint16 *>(dst);
        for (int i = 0; i < frames * 2; ++i) {
            outI[i] = static_cast<qint16>(std::clamp(stereo[i], -1.0f, 1.0f) * 32767.0f);
        }
    } else if (channels <= 1) {
        for (int i = 0; i < frames; ++i) {
            writeOne((stereo[i * 2] + stereo[i * 2 + 1]) * 0.5f);
        }
    } else {
        for (int i = 0; i < frames; ++i) {
            const float l = stereo[i * 2];
            const float r = stereo[i * 2 + 1];
            writeOne(l);
            writeOne(r);
            for (int c = 2; c < channels; ++c) writeOne((c % 2 == 0) ? l : r);
        }
    }

    m_sinkDevice->write(m_outBuf.constData(), totalBytes);
}

void AudioWorker::feedSink() {
    if (!m_running) return;

    handleDecoderBuffer();
    if (!m_running) return;

    if (!m_sinkStarted) {
        if (m_ringCount >= 2) startSinkIfNeeded();
        if (!m_sinkStarted) {
            if (m_running && m_decoderFinished && m_ringCount < 2) {
                emitEndOfMedia();
            }
            return;
        }
    }
    if (!m_running || !m_sink || !m_sinkDevice) return;

    const double sinkRate = m_sinkFormat.sampleRate() > 0 ? m_sinkFormat.sampleRate() : 48000.0;
    const int bpf = m_sinkFormat.bytesPerFrame();
    if (bpf > 0) {
        const qsizetype freeBytes = m_sink->bytesFree();
        const int framesToWrite = static_cast<int>(freeBytes / bpf);
        if (framesToWrite > 0 && m_ringCount >= 2) {
            const size_t neededFloats = static_cast<size_t>(framesToWrite) * 2;
            if (m_mixBuf.size() < neededFloats) m_mixBuf.resize(neededFloats);

            int produced = 0;
            while (produced < framesToWrite) {
                while (m_phase >= 1.0 && m_ringCount >= 1) {
                    m_ringHead = (m_ringHead + 1) & m_ringMask;
                    --m_ringCount;
                    m_phase -= 1.0;
                }
                if (m_ringCount < 2) break;
                const size_t i0 = m_ringHead * 2;
                const size_t i1 = ((m_ringHead + 1) & m_ringMask) * 2;
                const float l0 = m_pcmRing[i0];
                const float r0 = m_pcmRing[i0 + 1];
                const float l1 = m_pcmRing[i1];
                const float r1 = m_pcmRing[i1 + 1];
                const float ph = static_cast<float>(m_phase);
                m_mixBuf[static_cast<size_t>(produced) * 2] = l0 + (l1 - l0) * ph;
                m_mixBuf[static_cast<size_t>(produced) * 2 + 1] = r0 + (r1 - r0) * ph;
                ++produced;
                m_phase += m_step;
            }
            if (produced > 0) {
                m_equalizer->process(m_mixBuf.data(), produced);
                m_analyzer->processFloatSamples(m_mixBuf.data(), produced, sinkRate);
                writeOutputFrames(m_mixBuf.data(), produced, bpf);
                m_sinkEndArmed = true;
            }
        }
    }

    if (++m_uiTick >= kUiTicksPerPositionUpdate) {
        m_uiTick = 0;
        emit positionTick(m_generation);
    }

    if (m_decoderFinished && m_ringCount < 2 && m_sinkEndArmed && m_sink
        && m_sink->state() == QAudio::IdleState) {
        emitEndOfMedia();
    }
}

void AudioWorker::emitEndOfMedia() {
    if (m_endEmitted) return;
    m_endEmitted = true;
    if (m_feedTimer) m_feedTimer->stop();
    emit endOfMedia(m_generation);
}

void AudioWorker::handleDecoderBuffer() {
    if (!m_running || !m_source || m_decoderFinished) return;
    const size_t highWaterFrames = static_cast<size_t>(m_sourceRate * 0.5) + 2048;

    while (m_ringCount < highWaterFrames) {
        const AudioReadResult res = m_source->readStereoFrames(m_decodeBuf.data(), kDecodeChunkFrames);
        if (res.status == AudioReadResult::Status::Ok && res.frames > 0) {
            ringPushBlock(m_decodeBuf.data(), res.frames);
            if (m_running && !m_sinkStarted && m_ringCount >= 2) startSinkIfNeeded();
        } else if (res.status == AudioReadResult::Status::WouldBlock) {
            break;
        } else if (res.status == AudioReadResult::Status::Eof) {
            m_decoderFinished = true;
            break;
        } else {
            const QString msg = m_source->lastError();
            const quint64 gen = m_generation;
            stopInternal(false);
            emit decoderError(gen, msg.isEmpty() ? QStringLiteral("Could not decode this audio file") : msg);
            return;
        }
    }
}
