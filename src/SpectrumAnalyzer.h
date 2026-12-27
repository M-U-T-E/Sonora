#pragma once

#include <QMutex>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <QVector4D>
#include <QtGlobal>

#include <array>
#include <complex>
#include <vector>

class QTimer;

// Turns raw audio buffers into smoothed logarithmic spectrum bands and beat energy.
// Precomputes Hann window, FFT twiddle factors, bit-reversal indices and band bin
// mappings to keep active playback CPU overhead low.
class SpectrumAnalyzer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList spectrum READ spectrum NOTIFY spectrumChanged)
    Q_PROPERTY(double beatEnergy READ beatEnergy NOTIFY spectrumChanged)
    Q_PROPERTY(double bassEnergy READ bassEnergy NOTIFY spectrumChanged)
    Q_PROPERTY(double midEnergy READ midEnergy NOTIFY spectrumChanged)
    Q_PROPERTY(double trebleEnergy READ trebleEnergy NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands0 READ bands0 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands1 READ bands1 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands2 READ bands2 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands3 READ bands3 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands4 READ bands4 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands5 READ bands5 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands6 READ bands6 NOTIFY spectrumChanged)
    Q_PROPERTY(QVector4D bands7 READ bands7 NOTIFY spectrumChanged)
    Q_PROPERTY(bool realFftActive READ realFftActive CONSTANT)

public:
    static constexpr int kBandCount = 32;

    explicit SpectrumAnalyzer(QObject *parent = nullptr);

    QVariantList spectrum() const;
    double beatEnergy() const;
    double bassEnergy() const { return m_bassEnergy; }
    double midEnergy() const { return m_midEnergy; }
    double trebleEnergy() const { return m_trebleEnergy; }
    QVector4D bands0() const { return m_bandVecs[0]; }
    QVector4D bands1() const { return m_bandVecs[1]; }
    QVector4D bands2() const { return m_bandVecs[2]; }
    QVector4D bands3() const { return m_bandVecs[3]; }
    QVector4D bands4() const { return m_bandVecs[4]; }
    QVector4D bands5() const { return m_bandVecs[5]; }
    QVector4D bands6() const { return m_bandVecs[6]; }
    QVector4D bands7() const { return m_bandVecs[7]; }
    bool realFftActive() const;

    // Starts/stops analysis; fading out the bars when playback stops.
    void setActive(bool active);
    // Suspends timer and FFT work while the window is hidden or minimized.
    void setWindowVisible(bool visible);
    void setSensitivity(double sensitivity);
    void setProfile(const QString &profile);
    void setVolumeLevel(double volume);
    void processFloatSamples(const float *interleavedStereo, int frames, double sampleRate);
    // Lock-minimal C++ snapshot reader for GPU visualizers (avoids QVariantList boxing).
    void copySnapshot(std::array<float, kBandCount> &outBands, float &outBeat) const;

signals:
    void spectrumChanged();

private:
    enum class VisualProfile { Flat, BassBoost, Vocal, TrebleSparkle };

    struct BandBin {
        bool interpolate = false;
        size_t kStart = 1;
        size_t kEnd = 1;
        double frac = 0.0;
    };

    void precomputeTables();
    void updateBandBins(double sampleRate); // caller must hold m_mutex
    void fftRadix2();                       // caller must hold m_mutex
    void tick();
    void computeBands(double sampleRate);   // caller must hold m_mutex
    void rebuildCachedVariant();            // GUI thread; reads snapshot under m_mutex

    static constexpr size_t kFftSize = 1024;

    QTimer *m_timer;
    mutable QMutex m_mutex;
    bool m_active = false;
    bool m_windowVisible = true;

    std::array<double, kBandCount> m_bands {};
    std::array<double, kBandCount> m_targetBands {};
    std::array<double, kBandCount> m_bandTiltDb {};
    std::array<BandBin, kBandCount> m_bandBins {};
    double m_cachedSampleRate = 0.0;

    std::array<double, kFftSize> m_pcmRing {};
    std::array<double, kFftSize> m_hannWindow {};
    std::array<size_t, kFftSize> m_bitRev {};
    std::vector<std::complex<double>> m_twiddles; // size kFftSize - 1
    size_t m_ringWritePos = 0;

    // CoW snapshot rebuilt once per GUI tick so multiple QML consumers share one list.
    QVariantList m_cachedVariant;
    std::array<QVector4D, 8> m_bandVecs {};
    double m_bassEnergy = 0.0;
    double m_midEnergy = 0.0;
    double m_trebleEnergy = 0.0;

    double m_beatEnergy = 0.0;
    double m_avgBass = 0.15;
    double m_fallbackPhase = 0.0;
    double m_sensitivity = 1.25;
    double m_volumeLevel = 0.75;
    VisualProfile m_profile = VisualProfile::Flat;
    qint64 m_lastFftNs = 0;

    bool m_receivedBuffer = false;
    int m_ticksSinceBuffer = 0;

    std::vector<std::complex<double>> m_fftBuf;
    std::vector<double> m_mags;
};
