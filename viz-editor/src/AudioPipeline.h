#pragma once

#include <QColor>
#include <QObject>
#include <QVariantList>
#include <QVector4D>

#include <array>

// 4-Stage Frame-Rate-Independent Audio Analysis Pipeline:
//   1. Logarithmic frequency binning / perceptual band weighting
//   2. Automatic Gain Control (AGC) with slowly decaying rolling peak
//   3. Non-linear amplitude scaling (power curve so mids/highs stay lively)
//   4. Asymmetric exponential smoothing (fast attack ~0.06s, smooth decay ~0.35s)
// Also extracts dominant accent color from album art images (QImage).
class AudioPipeline : public QObject {
    Q_OBJECT
    Q_PROPERTY(double bass READ bass NOTIFY updated)
    Q_PROPERTY(double mid READ mid NOTIFY updated)
    Q_PROPERTY(double high READ high NOTIFY updated)
    Q_PROPERTY(double volume READ volume NOTIFY updated)
    Q_PROPERTY(double beat READ beat NOTIFY updated)
    Q_PROPERTY(double agcPeak READ agcPeak NOTIFY updated)
    Q_PROPERTY(QVector4D bands0 READ bands0 NOTIFY updated)
    Q_PROPERTY(QVector4D bands1 READ bands1 NOTIFY updated)
    Q_PROPERTY(QVector4D bands2 READ bands2 NOTIFY updated)
    Q_PROPERTY(QVector4D bands3 READ bands3 NOTIFY updated)
    Q_PROPERTY(QVector4D bands4 READ bands4 NOTIFY updated)
    Q_PROPERTY(QVector4D bands5 READ bands5 NOTIFY updated)
    Q_PROPERTY(QVector4D bands6 READ bands6 NOTIFY updated)
    Q_PROPERTY(QVector4D bands7 READ bands7 NOTIFY updated)

public:
    static constexpr int kBandCount = 32;

    explicit AudioPipeline(QObject *parent = nullptr);

    double bass() const { return m_bass; }
    double mid() const { return m_mid; }
    double high() const { return m_high; }
    double volume() const { return m_volume; }
    double beat() const { return m_beat; }
    double agcPeak() const { return m_agcPeak; }
    QVector4D bands0() const { return m_bandVecs[0]; }
    QVector4D bands1() const { return m_bandVecs[1]; }
    QVector4D bands2() const { return m_bandVecs[2]; }
    QVector4D bands3() const { return m_bandVecs[3]; }
    QVector4D bands4() const { return m_bandVecs[4]; }
    QVector4D bands5() const { return m_bandVecs[5]; }
    QVector4D bands6() const { return m_bandVecs[6]; }
    QVector4D bands7() const { return m_bandVecs[7]; }

    // Pure C++ step usable both per-frame from QML and headlessly in CTest.
    void processFrame(double dtSec, const std::array<float, kBandCount> &rawBands,
                      double rawBeat, double rawBass, double rawMid, double rawHigh,
                      bool isIdle = false, double idlePhase = 0.0);

    // QML wrapper called once per FrameAnimation tick.
    Q_INVOKABLE void step(double dtSec,
                          const QVector4D &b0, const QVector4D &b1,
                          const QVector4D &b2, const QVector4D &b3,
                          const QVector4D &b4, const QVector4D &b5,
                          const QVector4D &b6, const QVector4D &b7,
                          double rawBeat, double rawBass, double rawMid, double rawHigh,
                          bool isIdle = false, double idlePhase = 0.0);

    Q_INVOKABLE double bandAt(int index) const;
    Q_INVOKABLE void reset();
    Q_INVOKABLE static QColor extractAccentFromImage(const QString &localImagePath);

signals:
    void updated();

private:
    static float smoothAsym(float current, float target, double dt, float attackSpeed, float decaySpeed);

    std::array<float, kBandCount> m_bands {};
    std::array<QVector4D, 8> m_bandVecs {};
    double m_agcPeak = 0.35;
    double m_bass = 0.0;
    double m_mid = 0.0;
    double m_high = 0.0;
    double m_volume = 0.0;
    double m_beat = 0.0;
};
