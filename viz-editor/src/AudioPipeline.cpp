#include "AudioPipeline.h"

#include <QFileInfo>
#include <QImage>
#include <algorithm>
#include <cmath>

AudioPipeline::AudioPipeline(QObject *parent)
    : QObject(parent) {}

float AudioPipeline::smoothAsym(float current, float target, double dt,
                                float attackSpeed, float decaySpeed) {
    const float speed = (target > current) ? attackSpeed : decaySpeed;
    const float alpha = 1.0f - std::exp(-speed * static_cast<float>(dt));
    return current + (target - current) * alpha;
}

void AudioPipeline::processFrame(double dtSec, const std::array<float, kBandCount> &rawBands,
                                 double rawBeat, double rawBass, double rawMid, double rawHigh,
                                 bool isIdle, double idlePhase) {
    const double dt = std::clamp(dtSec, 0.001, 0.1);

    // Stage 1: Logarithmic frequency weighting & sub-bass emphasis.
    std::array<float, kBandCount> logBands {};
    float frameMax = 0.0f;
    float sumVol = 0.0f;
    for (int i = 0; i < kBandCount; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(kBandCount - 1);
        float sample = 0.0f;
        if (isIdle) {
            // Subtle breathing idle wave when audio is paused.
            sample = 0.06f + 0.045f * (0.5f + 0.5f * std::sin(static_cast<float>(idlePhase) * 1.4f + u * 5.0f));
        } else {
            // Log-warped index lookup gives sub-bass & bass wider visual representation.
            const float warped = std::pow(u, 1.35f) * static_cast<float>(kBandCount - 1);
            const int i0 = std::clamp(static_cast<int>(std::floor(warped)), 0, kBandCount - 1);
            const int i1 = std::min(kBandCount - 1, i0 + 1);
            const float frac = warped - static_cast<float>(i0);
            sample = rawBands[i0] * (1.0f - frac) + rawBands[i1] * frac;
            // Gentle tilt compensation so highs stay expressive.
            sample *= (0.95f + 0.45f * u);
        }
        sample = std::clamp(sample, 0.0f, 4.0f);
        logBands[i] = sample;
        frameMax = std::max(frameMax, sample);
    }

    // Stage 2: Automatic Gain Control (AGC) with slowly decaying rolling peak.
    const float peakDecay = std::exp(-0.28f * static_cast<float>(dt));
    const float targetPeak = std::max(frameMax, static_cast<float>(m_agcPeak) * peakDecay);
    m_agcPeak = std::clamp(static_cast<double>(targetPeak), 0.18, 4.0);
    const float invPeak = 1.0f / static_cast<float>(m_agcPeak);

    // Stage 3 & 4: Non-linear power curve (0.72) + single-stage asymmetric exponential smoothing
    // (fast attack ~0.06s -> speed 16.5, smooth decay ~0.35s -> speed 2.9).
    constexpr float kAttack = 16.5f;
    constexpr float kDecay  = 2.9f;
    std::array<float, kBandCount> curvedBands {};
    for (int i = 0; i < kBandCount; ++i) {
        const float norm = std::clamp(logBands[i] * invPeak, 0.0f, 1.0f);
        curvedBands[i] = std::pow(norm, 0.72f);
        m_bands[i] = smoothAsym(m_bands[i], curvedBands[i], dt, kAttack, kDecay);
        sumVol += curvedBands[i];
    }

    for (int g = 0; g < 8; ++g) {
        const int b = g * 4;
        m_bandVecs[g] = QVector4D(m_bands[b + 0], m_bands[b + 1], m_bands[b + 2], m_bands[b + 3]);
    }

    // Aggregate targets from unsmoothed curvedBands to avoid double-smoothing lag.
    float targetBass = 0.0f;
    float targetMid = 0.0f;
    float targetHigh = 0.0f;
    for (int i = 0; i < 6; ++i) targetBass += curvedBands[i];
    targetBass /= 6.0f;
    for (int i = 6; i < 18; ++i) targetMid += curvedBands[i];
    targetMid /= 12.0f;
    for (int i = 18; i < kBandCount; ++i) targetHigh += curvedBands[i];
    targetHigh /= static_cast<float>(kBandCount - 18);

    if (!isIdle) {
        targetBass = std::clamp(std::max(targetBass, static_cast<float>(rawBass) * invPeak * 0.85f), 0.0f, 1.0f);
        targetMid  = std::clamp(std::max(targetMid,  static_cast<float>(rawMid)  * invPeak * 0.85f), 0.0f, 1.0f);
        targetHigh = std::clamp(std::max(targetHigh, static_cast<float>(rawHigh) * invPeak * 0.85f), 0.0f, 1.0f);
    }

    const float targetVol = std::clamp(sumVol / static_cast<float>(kBandCount), 0.0f, 1.0f);
    const float targetBeat = isIdle
        ? (0.04f + 0.04f * (0.5f + 0.5f * std::sin(static_cast<float>(idlePhase) * 1.1f)))
        : std::clamp(std::pow(std::clamp(static_cast<float>(rawBeat) * invPeak * 0.9f, 0.0f, 1.0f), 0.78f), 0.0f, 1.0f);

    m_bass   = smoothAsym(static_cast<float>(m_bass),   targetBass, dt, kAttack, kDecay);
    m_mid    = smoothAsym(static_cast<float>(m_mid),    targetMid,  dt, kAttack, kDecay);
    m_high   = smoothAsym(static_cast<float>(m_high),   targetHigh, dt, kAttack, kDecay);
    m_volume = smoothAsym(static_cast<float>(m_volume), targetVol,  dt, 10.0f,   3.2f);
    m_beat   = smoothAsym(static_cast<float>(m_beat),   targetBeat, dt, 22.0f,   4.5f);

    emit updated();
}

void AudioPipeline::step(double dtSec,
                         const QVector4D &b0, const QVector4D &b1,
                         const QVector4D &b2, const QVector4D &b3,
                         const QVector4D &b4, const QVector4D &b5,
                         const QVector4D &b6, const QVector4D &b7,
                         double rawBeat, double rawBass, double rawMid, double rawHigh,
                         bool isIdle, double idlePhase) {
    const QVector4D vecs[8] = { b0, b1, b2, b3, b4, b5, b6, b7 };
    std::array<float, kBandCount> raw {};
    for (int g = 0; g < 8; ++g) {
        const int b = g * 4;
        raw[b + 0] = vecs[g].x();
        raw[b + 1] = vecs[g].y();
        raw[b + 2] = vecs[g].z();
        raw[b + 3] = vecs[g].w();
    }
    processFrame(dtSec, raw, rawBeat, rawBass, rawMid, rawHigh, isIdle, idlePhase);
}

double AudioPipeline::bandAt(int index) const {
    if (index < 0 || index >= kBandCount) return 0.0;
    return m_bands[index];
}

void AudioPipeline::reset() {
    m_bands.fill(0.0f);
    m_bandVecs.fill(QVector4D(0, 0, 0, 0));
    m_agcPeak = 0.35;
    m_bass = m_mid = m_high = m_volume = m_beat = 0.0;
    emit updated();
}

QColor AudioPipeline::extractAccentFromImage(const QString &localImagePath) {
    if (localImagePath.isEmpty() || !QFileInfo::exists(localImagePath)) {
        return QColor(QStringLiteral("#00F0FF"));
    }
    QImage img(localImagePath);
    if (img.isNull()) return QColor(QStringLiteral("#00F0FF"));
    const QImage small = img.scaled(24, 24, Qt::IgnoreAspectRatio, Qt::FastTransformation)
                            .convertToFormat(QImage::Format_RGB32);
    double rSum = 0.0, gSum = 0.0, bSum = 0.0, wSum = 0.0;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const QColor c = small.pixelColor(x, y);
            const double sat = c.hsvSaturationF();
            const double val = c.valueF();
            if (val < 0.14 || val > 0.96) continue;
            const double w = 0.2 + sat * sat * 2.5;
            rSum += c.redF() * w;
            gSum += c.greenF() * w;
            bSum += c.blueF() * w;
            wSum += w;
        }
    }
    if (wSum <= 0.01) return QColor(QStringLiteral("#00F0FF"));
    QColor avg = QColor::fromRgbF(
        std::clamp(rSum / wSum, 0.0, 1.0),
        std::clamp(gSum / wSum, 0.0, 1.0),
        std::clamp(bSum / wSum, 0.0, 1.0));
    // Boost vividness slightly for neon visualizers.
    return QColor::fromHsvF(std::max(0.0f, avg.hsvHueF()),
                            std::clamp(avg.hsvSaturationF() * 1.15f, 0.55f, 0.95f),
                            std::clamp(avg.valueF() * 1.1f, 0.78f, 1.0f));
}
