#pragma once

#include <QMutex>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVector>
#include <array>
#include <atomic>

class DatabaseManager;
class QTimer;

// Real-time 10-band graphic equalizer with ready-made presets.
// The DSP is a cascade of peaking biquad filters applied to decoded audio
// before it reaches the output device.
class Equalizer : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(QString preset READ preset WRITE setPreset NOTIFY presetChanged)
    Q_PROPERTY(QString presetName READ presetName NOTIFY presetChanged)
    Q_PROPERTY(double preamp READ preamp WRITE setPreamp NOTIFY preampChanged)
    Q_PROPERTY(QVariantList gains READ gains NOTIFY gainsChanged)
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)
    Q_PROPERTY(QVariantList bandLabels READ bandLabels CONSTANT)

public:
    static constexpr int kBandCount = 10;

    struct Preset {
        QString id;
        QString name;
        QString description;
        std::array<double, kBandCount> gains;
        double preamp;
    };

    explicit Equalizer(DatabaseManager *db = nullptr, QObject *parent = nullptr);
    ~Equalizer() override;

    bool enabled() const;
    QString preset() const;
    QString presetName() const;
    double preamp() const;
    QVariantList gains() const;
    QVariantList presets() const;
    QVariantList bandLabels() const;

    Q_INVOKABLE void setEnabled(bool enabled);
    Q_INVOKABLE void setPreset(const QString &preset);
    Q_INVOKABLE void setPreamp(double preamp);
    Q_INVOKABLE void setBandGain(int index, double gain);
    Q_INVOKABLE void resetFlat();

    static const std::array<double, kBandCount> &frequencies();
    static const QVector<Preset> &presetTable();

    // ---- DSP interface (used by AudioWorker on the audio thread) -----------
    // All methods are thread-safe: the audio thread runs process() while the
    // GUI thread may edit presets, bands, preamp or enabled state.
    void prepare(double sampleRate);
    void reset();
    void process(float *interleavedStereo, int frames) const;

signals:
    void enabledChanged();
    void presetChanged();
    void preampChanged();
    void gainsChanged();

private:
    struct Coeff {
        float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f;
        bool bypass = true;
    };
    struct DspSnapshot {
        std::array<Coeff, kBandCount> coeffs {};
        float preampGain = 1.0f;
        bool active = false;
    };
    struct FilterState {
        float x1 = 0.0f, x2 = 0.0f, y1 = 0.0f, y2 = 0.0f;
    };

    void load(DatabaseManager *db);
    void schedulePersist();
    void flushPersist();
    bool updatePresetFromGains(); // returns true when the preset id changed
    void publishDspSnapshot();    // caller must hold m_mutex
    const Preset *findPreset(const QString &id) const;

    QTimer *m_persistTimer = nullptr;
    mutable QMutex m_mutex; // guards GUI/persistence state & snapshot writer only
    DatabaseManager *m_db = nullptr;
    bool m_enabled = true;
    QString m_preset = QStringLiteral("flat");
    double m_preamp = 0.0;
    std::array<double, kBandCount> m_gains {};
    double m_sampleRate = 48000.0;

    // Triple-buffered lock-free snapshot read by the audio thread in process().
    std::array<DspSnapshot, 3> m_dspSlots {};
    std::atomic<int> m_activeDspSlot{0};
    std::atomic<quint64> m_resetEpoch{0};
    mutable quint64 m_seenResetEpoch = 0;
    mutable std::array<std::array<FilterState, 2>, kBandCount> m_states {};
};
