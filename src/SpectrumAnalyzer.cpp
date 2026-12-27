#include "SpectrumAnalyzer.h"

#include <QTimer>
#include <algorithm>
#include <chrono>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr int kTickIntervalMs = 33; // ~30 FPS UI refresh
constexpr qint64 kMinFftIntervalNs = 28'000'000LL; // cap FFT at ~35 Hz
constexpr double kMinFreq = 55.0;
constexpr double kMaxFreq = 14500.0;

qint64 monoNowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
} // namespace

SpectrumAnalyzer::SpectrumAnalyzer(QObject *parent)
    : QObject(parent),
      m_timer(new QTimer(this)),
      m_fftBuf(kFftSize),
      m_mags(kFftSize / 2 + 1, 0.0) {
    precomputeTables();
    m_cachedVariant.reserve(kBandCount);
    for (int i = 0; i < kBandCount; ++i) m_cachedVariant.append(0.0);

    m_timer->setInterval(kTickIntervalMs);
    connect(m_timer, &QTimer::timeout, this, &SpectrumAnalyzer::tick);
}

void SpectrumAnalyzer::precomputeTables() {
    // Hann window weights
    for (size_t i = 0; i < kFftSize; ++i) {
        m_hannWindow[i] = 0.5 * (1.0 - std::cos(2.0 * kPi * static_cast<double>(i)
                                                / static_cast<double>(kFftSize - 1)));
    }

    // Bit-reversal permutation indices
    size_t logN = 0;
    for (size_t n = kFftSize; n > 1; n >>= 1) ++logN;
    for (size_t i = 0; i < kFftSize; ++i) {
        size_t rev = 0;
        size_t x = i;
        for (size_t b = 0; b < logN; ++b) {
            rev = (rev << 1) | (x & 1u);
            x >>= 1;
        }
        m_bitRev[i] = rev;
    }

    // Twiddle factors for every butterfly stage (stored sequentially by stage len).
    m_twiddles.resize(kFftSize);
    for (size_t len = 2; len <= kFftSize; len <<= 1) {
        const size_t half = len >> 1;
        const size_t offset = half; // unique slot per stage: 1, 2, 4, ..., kFftSize/2
        const double angStep = -2.0 * kPi / static_cast<double>(len);
        for (size_t j = 0; j < half; ++j) {
            const double ang = angStep * static_cast<double>(j);
            m_twiddles[offset + j] = { std::cos(ang), std::sin(ang) };
        }
    }

    // Pink-noise tilt per band
    for (int b = 0; b < kBandCount; ++b) {
        const double normPos = static_cast<double>(b) / (kBandCount - 1);
        m_bandTiltDb[b] = -8.5 + 18.0 * std::pow(normPos, 0.85);
    }
}

void SpectrumAnalyzer::updateBandBins(double sampleRate) {
    if (std::abs(sampleRate - m_cachedSampleRate) < 0.5) return;
    m_cachedSampleRate = sampleRate;

    const size_t halfN = kFftSize / 2;
    const double maxFreq = std::min(kMaxFreq, sampleRate * 0.44);
    const double freqRatio = maxFreq / kMinFreq;
    const double binHz = sampleRate / static_cast<double>(kFftSize);

    for (int b = 0; b < kBandCount; ++b) {
        const double t0 = static_cast<double>(b) / kBandCount;
        const double t1 = static_cast<double>(b + 1) / kBandCount;
        const double bin0 = std::clamp(kMinFreq * std::pow(freqRatio, t0) / binHz,
                                       1.0, static_cast<double>(halfN - 1));
        const double bin1 = std::clamp(kMinFreq * std::pow(freqRatio, t1) / binHz,
                                       bin0 + 0.25, static_cast<double>(halfN));
        BandBin bb;
        if (bin1 - bin0 < 1.25) {
            const double midBin = 0.5 * (bin0 + bin1);
            bb.interpolate = true;
            bb.kStart = static_cast<size_t>(std::floor(midBin));
            bb.kEnd = std::min(halfN, bb.kStart + 1);
            bb.frac = midBin - static_cast<double>(bb.kStart);
        } else {
            bb.interpolate = false;
            bb.kStart = static_cast<size_t>(std::floor(bin0));
            bb.kEnd = std::min(halfN, static_cast<size_t>(std::ceil(bin1)));
        }
        m_bandBins[b] = bb;
    }
}

void SpectrumAnalyzer::fftRadix2() {
    auto &a = m_fftBuf;
    for (size_t i = 0; i < kFftSize; ++i) {
        const size_t j = m_bitRev[i];
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= kFftSize; len <<= 1) {
        const size_t half = len >> 1;
        const size_t twOffset = half;
        for (size_t i = 0; i < kFftSize; i += len) {
            for (size_t j = 0; j < half; ++j) {
                const auto u = a[i + j];
                const auto v = a[i + j + half] * m_twiddles[twOffset + j];
                a[i + j] = u + v;
                a[i + j + half] = u - v;
            }
        }
    }
}

bool SpectrumAnalyzer::realFftActive() const {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
    return true;
#else
    return false;
#endif
}

QVariantList SpectrumAnalyzer::spectrum() const {
    return m_cachedVariant;
}

double SpectrumAnalyzer::beatEnergy() const {
    QMutexLocker locker(&m_mutex);
    return m_beatEnergy;
}

void SpectrumAnalyzer::copySnapshot(std::array<float, kBandCount> &outBands, float &outBeat) const {
    QMutexLocker locker(&m_mutex);
    for (int i = 0; i < kBandCount; ++i) outBands[i] = static_cast<float>(m_bands[i]);
    outBeat = static_cast<float>(m_beatEnergy);
}

void SpectrumAnalyzer::setActive(bool active) {
    bool startTimer = false;
    {
        QMutexLocker locker(&m_mutex);
        if (m_active == active) return;
        m_active = active;
        if (active) {
            m_receivedBuffer = false;
            m_ticksSinceBuffer = 0;
            startTimer = m_windowVisible;
        }
    }
    if (startTimer && !m_timer->isActive()) m_timer->start();
}

void SpectrumAnalyzer::setWindowVisible(bool visible) {
    bool startTimer = false;
    bool stopTimer = false;
    {
        QMutexLocker locker(&m_mutex);
        if (m_windowVisible == visible) return;
        m_windowVisible = visible;
        if (visible && m_active) {
            m_ticksSinceBuffer = 0;
            startTimer = true;
        } else if (!visible) {
            stopTimer = true;
        }
    }
    if (startTimer && !m_timer->isActive()) m_timer->start();
    if (stopTimer && m_timer->isActive()) m_timer->stop();
}

void SpectrumAnalyzer::setSensitivity(double sensitivity) {
    QMutexLocker locker(&m_mutex);
    m_sensitivity = std::clamp(sensitivity, 0.4, 3.0);
}

void SpectrumAnalyzer::setProfile(const QString &profile) {
    VisualProfile parsed = VisualProfile::Flat;
    if (profile == QLatin1String("Bass Boost")) parsed = VisualProfile::BassBoost;
    else if (profile == QLatin1String("Vocal")) parsed = VisualProfile::Vocal;
    else if (profile == QLatin1String("Treble Sparkle")) parsed = VisualProfile::TrebleSparkle;

    QMutexLocker locker(&m_mutex);
    m_profile = parsed;
}

void SpectrumAnalyzer::setVolumeLevel(double volume) {
    QMutexLocker locker(&m_mutex);
    m_volumeLevel = std::clamp(volume, 0.0, 1.0);
}

void SpectrumAnalyzer::processFloatSamples(const float *interleavedStereo, int frames, double sampleRate) {
    if (!interleavedStereo || frames <= 0) return;
    QMutexLocker locker(&m_mutex);
    if (!m_active || !m_windowVisible) return;
    m_receivedBuffer = true;
    m_ticksSinceBuffer = 0;

    // Always advance the ring buffer with the newest samples, keeping up to kFftSize.
    const int take = std::min(frames, static_cast<int>(kFftSize));
    const int start = frames - take;
    for (int f = start; f < frames; ++f) {
        const double mono = 0.5 * (static_cast<double>(interleavedStereo[f * 2])
                                   + static_cast<double>(interleavedStereo[f * 2 + 1]));
        m_pcmRing[m_ringWritePos] = mono;
        m_ringWritePos = (m_ringWritePos + 1) & (kFftSize - 1);
    }

    const qint64 now = monoNowNs();
    if (now - m_lastFftNs < kMinFftIntervalNs) return;
    m_lastFftNs = now;
    computeBands(std::max(8000.0, sampleRate));
}

void SpectrumAnalyzer::rebuildCachedVariant() {
    std::array<double, kBandCount> snap {};
    {
        QMutexLocker locker(&m_mutex);
        snap = m_bands;
    }
    // Mutate in place when uniquely owned to avoid reallocating the backing buffer.
    if (m_cachedVariant.size() != kBandCount) {
        m_cachedVariant.resize(kBandCount);
    }
    for (int i = 0; i < kBandCount; ++i) {
        m_cachedVariant[i] = snap[i];
    }
    for (int g = 0; g < 8; ++g) {
        const int base = g * 4;
        m_bandVecs[g] = QVector4D(
            static_cast<float>(snap[base]),
            static_cast<float>(snap[base + 1]),
            static_cast<float>(snap[base + 2]),
            static_cast<float>(snap[base + 3]));
    }
    double bass = 0.0, mid = 0.0, treble = 0.0;
    for (int i = 0; i < 8; ++i) bass += snap[i];
    for (int i = 8; i < 20; ++i) mid += snap[i];
    for (int i = 20; i < 32; ++i) treble += snap[i];
    m_bassEnergy = bass / 8.0;
    m_midEnergy = mid / 12.0;
    m_trebleEnergy = treble / 12.0;
}

void SpectrumAnalyzer::tick() {
    bool stopTimer = false;
    {
        QMutexLocker locker(&m_mutex);
        if (!m_active) {
            for (int i = 0; i < kBandCount; ++i) {
                m_targetBands[i] = 0.0;
                m_bands[i] = m_bands[i] > 0.004 ? m_bands[i] * 0.78 : 0.0;
            }
            m_beatEnergy = m_beatEnergy > 0.004 ? m_beatEnergy * 0.76 : 0.0;
            stopTimer = true;
            for (double v : m_bands) {
                if (v > 0.0) { stopTimer = false; break; }
            }
        } else {
#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
            if (m_receivedBuffer && m_ticksSinceBuffer < 15) {
                ++m_ticksSinceBuffer;
                const double decay = m_ticksSinceBuffer > 2 ? 0.84 : 0.92;
                for (int i = 0; i < kBandCount; ++i) m_bands[i] *= decay;
                m_beatEnergy *= 0.86;
            } else
#endif
            {
                m_fallbackPhase += 0.22;
                const double volScale = std::clamp(m_volumeLevel * m_sensitivity, 0.15, 1.4);
                for (int i = 0; i < kBandCount; ++i) {
                    const double wave = 0.42
                        + 0.30 * std::sin(m_fallbackPhase * 1.3 + i * 0.38)
                        + 0.24 * std::cos(m_fallbackPhase * 2.1 - i * 0.29);
                    const double target = std::clamp(wave * volScale * 0.65, 0.03, 0.95);
                    m_bands[i] = m_bands[i] * 0.62 + target * 0.38;
                }
                m_beatEnergy = 0.35 + 0.35 * std::sin(m_fallbackPhase * 1.5);
            }
        }
    }
    rebuildCachedVariant();
    emit spectrumChanged();
    if (stopTimer) m_timer->stop();
}

#if QT_VERSION >= QT_VERSION_CHECK(6, 8, 0)
void SpectrumAnalyzer::computeBands(double sampleRate) {
    updateBandBins(sampleRate);

    // 1. DC mean removal
    double dcMean = 0.0;
    for (size_t i = 0; i < kFftSize; ++i) dcMean += m_pcmRing[i];
    dcMean /= static_cast<double>(kFftSize);

    // 2. Precomputed Hann-windowed chronological complex input
    for (size_t i = 0; i < kFftSize; ++i) {
        const size_t ringIdx = (m_ringWritePos + i) & (kFftSize - 1);
        const double centered = m_pcmRing[ringIdx] - dcMean;
        m_fftBuf[i] = { centered * m_hannWindow[i], 0.0 };
    }

    fftRadix2();

    // 3. Normalized linear magnitudes for bins 0..(kFftSize/2)
    const size_t halfN = kFftSize / 2;
    const double normFactor = 2.0 / static_cast<double>(kFftSize);
    m_mags[0] = 0.0;
    for (size_t k = 1; k <= halfN; ++k) {
        m_mags[k] = std::abs(m_fftBuf[k]) * normFactor;
    }

    // 4. Cached logarithmic bands + precomputed pink-noise tilt
    for (int b = 0; b < kBandCount; ++b) {
        const BandBin &bb = m_bandBins[b];
        double bandMag = 0.0;
        if (bb.interpolate) {
            bandMag = m_mags[bb.kStart] * (1.0 - bb.frac) + m_mags[bb.kEnd] * bb.frac;
        } else {
            double sumSq = 0.0;
            size_t cnt = 0;
            for (size_t k = bb.kStart; k <= bb.kEnd; ++k) {
                sumSq += m_mags[k] * m_mags[k];
                ++cnt;
            }
            bandMag = std::sqrt(sumSq / static_cast<double>(std::max<size_t>(1, cnt)));
        }

        double db = 20.0 * std::log10(bandMag + 1e-6) + m_bandTiltDb[b];
        switch (m_profile) {
        case VisualProfile::BassBoost:
            if (b < 8) db += 4.5;
            break;
        case VisualProfile::Vocal:
            if (b >= 8 && b <= 20) db += 4.0;
            break;
        case VisualProfile::TrebleSparkle:
            if (b > 20) db += 4.5;
            break;
        case VisualProfile::Flat:
            break;
        }

        double normalized = std::clamp((db + 58.0) / 46.0, 0.0, 1.0);
        normalized = std::pow(normalized, 1.35) * m_sensitivity;
        m_targetBands[b] = std::clamp(normalized, 0.0, 1.0);
    }

    // 5. Light 3-tap spatial smoothing + asymmetric attack/release envelope
    double smoothed[kBandCount];
    for (int b = 0; b < kBandCount; ++b) {
        const double prev = m_targetBands[std::max(0, b - 1)];
        const double curr = m_targetBands[b];
        const double next = m_targetBands[std::min(kBandCount - 1, b + 1)];
        smoothed[b] = prev * 0.16 + curr * 0.68 + next * 0.16;
    }
    for (int b = 0; b < kBandCount; ++b) {
        m_bands[b] = smoothed[b] > m_bands[b]
            ? m_bands[b] * 0.25 + smoothed[b] * 0.75
            : m_bands[b] * 0.82 + smoothed[b] * 0.18;
    }

    // 6. Transient bass beat detector (bands 1..6)
    double bassNow = 0.0;
    for (int b = 1; b <= 6; ++b) bassNow += m_bands[b];
    bassNow /= 6.0;
    m_avgBass = m_avgBass * 0.92 + bassNow * 0.08;
    const double punch = std::clamp((bassNow - m_avgBass * 0.72) * 2.4, 0.0, 1.0);
    m_beatEnergy = std::max(punch, m_beatEnergy * 0.84);
}
#endif
