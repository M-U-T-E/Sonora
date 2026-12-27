#include "Equalizer.h"
#include "DatabaseManager.h"

#include <QHash>
#include <QStringList>
#include <QTimer>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr double kMinGain = -12.0;
constexpr double kMaxGain = 12.0;
constexpr double kMaxPreamp = 12.0;
constexpr double kMinPreamp = -12.0;
constexpr double kBandQ = 1.41;          // roughly one-octave bandwidth
constexpr double kFlatEpsilon = 0.02;

std::array<double, Equalizer::kBandCount> makeGains(double a, double b, double c, double d,
                                                    double e, double f, double g, double h,
                                                    double i, double j) {
    return { a, b, c, d, e, f, g, h, i, j };
}
} // namespace

const std::array<double, Equalizer::kBandCount> &Equalizer::frequencies() {
    static const std::array<double, kBandCount> freqs = {
        32.0, 64.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 16000.0
    };
    return freqs;
}

const QVector<Equalizer::Preset> &Equalizer::presetTable() {
    static const QVector<Preset> table = {
        { "flat", "Flat", "Uncolored reference", makeGains(0, 0, 0, 0, 0, 0, 0, 0, 0, 0), 0.0 },
        { "bass_boost", "Bass Boost", "Deep, punchy low end", makeGains(6.5, 5.5, 4.5, 3.0, 1.5, 0, 0, 0, 0, 0), -2.0 },
        { "bass_cut", "Bass Cut", "Cleaner, tighter lows", makeGains(-5.0, -4.0, -3.0, -1.5, 0, 0, 0, 0, 0, 0), 0.0 },
        { "treble_boost", "Treble Boost", "Airy highs and sparkle", makeGains(0, 0, 0, 0, 0, 1.0, 2.5, 4.0, 5.5, 6.5), -1.5 },
        { "vocal_boost", "Vocal Boost", "Forward voices and podcasts", makeGains(-2.0, -1.5, 0, 2.0, 4.0, 4.5, 3.0, 1.5, 0, -1.0), -1.0 },
        { "rock", "Rock", "Punchy lows, biting mids", makeGains(5.0, 4.0, 2.5, 0.5, -1.0, -1.5, 0, 2.5, 4.0, 4.5), -2.0 },
        { "pop", "Pop", "Bright, polished presence", makeGains(-1.5, 0, 2.5, 4.0, 3.5, 1.5, -0.5, 1.5, 3.0, 2.5), -1.5 },
        { "jazz", "Jazz", "Warm and detailed", makeGains(3.0, 2.0, 1.0, 2.0, -1.0, -1.0, 0, 1.5, 2.5, 3.0), -1.5 },
        { "classical", "Classical", "Open hall-like balance", makeGains(4.0, 3.0, 2.0, 1.5, 0, 0, -1.0, 0, 1.5, 2.5), -1.5 },
        { "electronic", "Electronic", "Club-ready low and top", makeGains(5.5, 4.5, 2.0, 0, -1.5, 1.5, 2.5, 4.0, 5.0, 5.0), -2.0 },
        { "hiphop", "Hip-Hop", "Heavy sub and crisp hats", makeGains(6.0, 5.0, 3.0, 1.0, 0, -1.0, 0.5, 2.0, 3.0, 3.5), -2.5 },
        { "acoustic", "Acoustic", "Natural strings and wood", makeGains(3.0, 2.5, 1.5, 0.5, 1.5, 1.0, 2.0, 2.5, 2.0, 1.0), -1.0 },
        { "lounge", "Lounge", "Smooth late-night glow", makeGains(2.5, 2.0, 0.5, 0.5, 1.5, 1.5, 2.0, 2.5, 3.0, 2.5), -1.0 },
        { "loudness", "Loudness", "Smiley-face contour", makeGains(7.0, 5.5, 2.0, 0, -1.5, -1.0, 0, 2.5, 5.0, 6.5), -3.0 },
        { "podcast", "Podcast", "Speech clarity, less rumble", makeGains(-4.0, -3.0, -1.0, 1.5, 3.5, 4.5, 4.0, 2.5, 1.0, 0), -1.0 },
        { "night", "Night Mode", "Quiet listening without booms", makeGains(-3.0, -2.0, -1.0, 0, 1.5, 2.5, 2.0, 0.5, -1.5, -3.0), 0.0 },
        { "speakers", "Small Speakers", "Bigger sound on tiny drivers", makeGains(4.0, 3.5, 2.5, 1.5, 0.5, 0.5, 1.5, 2.5, 3.0, 3.5), -1.5 },
        { "live", "Live Stage", "Crowd and room ambience", makeGains(3.0, 2.0, 0, -1.0, -1.5, 0, 2.0, 3.0, 3.5, 2.5), -1.5 }
    };
    return table;
}

Equalizer::Equalizer(DatabaseManager *db, QObject *parent)
    : QObject(parent), m_persistTimer(new QTimer(this)), m_db(db) {
    m_persistTimer->setSingleShot(true);
    m_persistTimer->setInterval(200);
    connect(m_persistTimer, &QTimer::timeout, this, &Equalizer::flushPersist);
    load(db);
    publishDspSnapshot();
}

Equalizer::~Equalizer() {
    if (m_persistTimer && m_persistTimer->isActive()) {
        m_persistTimer->stop();
        flushPersist();
    }
}

bool Equalizer::enabled() const {
    QMutexLocker locker(&m_mutex);
    return m_enabled;
}

QString Equalizer::preset() const {
    QMutexLocker locker(&m_mutex);
    return m_preset;
}

double Equalizer::preamp() const {
    QMutexLocker locker(&m_mutex);
    return m_preamp;
}

const Equalizer::Preset *Equalizer::findPreset(const QString &id) const {
    for (const Preset &p : presetTable()) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void Equalizer::load(DatabaseManager *db) {
    if (!db) {
        const Preset *flat = findPreset(QStringLiteral("flat"));
        if (flat) {
            m_preset = flat->id;
            m_gains = flat->gains;
            m_preamp = flat->preamp;
        }
        return;
    }

    m_enabled = db->getSetting(QStringLiteral("eq_enabled"), QStringLiteral("1")).toInt() != 0;
    const QString savedPreset = db->getSetting(QStringLiteral("eq_preset"), QStringLiteral("flat"));
    const Preset *preset = findPreset(savedPreset);

    const QString gainsText = db->getSetting(QStringLiteral("eq_gains"), QString());
    bool parsedGains = false;
    if (!gainsText.isEmpty()) {
        const QStringList parts = gainsText.split(',', Qt::SkipEmptyParts);
        if (parts.size() == kBandCount) {
            bool ok = true;
            for (int i = 0; i < kBandCount; ++i) {
                bool bandOk = false;
                const double v = parts[i].toDouble(&bandOk);
                if (!bandOk) { ok = false; break; }
                m_gains[i] = std::clamp(v, kMinGain, kMaxGain);
            }
            parsedGains = ok;
        }
    }

    if (!parsedGains) {
        const Preset *base = preset ? preset : findPreset(QStringLiteral("flat"));
        m_gains = base->gains;
        m_preamp = base->preamp;
    } else {
        m_preamp = std::clamp(db->getSetting(QStringLiteral("eq_preamp"), "0").toDouble(),
                              kMinPreamp, kMaxPreamp);
        if (preset) m_preamp = std::clamp(db->getSetting(QStringLiteral("eq_preamp"),
                                                         QString::number(preset->preamp, 'f', 1)).toDouble(),
                                          kMinPreamp, kMaxPreamp);
    }

    if (preset) {
        m_preset = preset->id;
    } else {
        updatePresetFromGains();
    }
}

void Equalizer::schedulePersist() {
    if (!m_db || !m_persistTimer) return;
    // Debounce slider drags and keep SQLite disk I/O off the mutex held by process().
    m_persistTimer->start();
}

void Equalizer::flushPersist() {
    if (!m_db) return;
    bool enabledSnap;
    QString presetSnap;
    double preampSnap;
    std::array<double, kBandCount> gainsSnap;
    {
        QMutexLocker locker(&m_mutex);
        enabledSnap = m_enabled;
        presetSnap = m_preset;
        preampSnap = m_preamp;
        gainsSnap = m_gains;
    }
    QStringList values;
    values.reserve(kBandCount);
    for (double g : gainsSnap) values.append(QString::number(g, 'f', 2));

    QHash<QString, QString> batch;
    batch.reserve(4);
    batch.insert(QStringLiteral("eq_enabled"), enabledSnap ? QStringLiteral("1") : QStringLiteral("0"));
    batch.insert(QStringLiteral("eq_preset"), presetSnap);
    batch.insert(QStringLiteral("eq_preamp"), QString::number(preampSnap, 'f', 2));
    batch.insert(QStringLiteral("eq_gains"), values.join(QLatin1Char(',')));
    m_db->setSettingsBatch(batch);
}

QString Equalizer::presetName() const {
    QMutexLocker locker(&m_mutex);
    const Preset *p = findPreset(m_preset);
    return p ? p->name : QStringLiteral("Custom");
}

QVariantList Equalizer::gains() const {
    QMutexLocker locker(&m_mutex);
    QVariantList list;
    list.reserve(kBandCount);
    for (double g : m_gains) list.append(g);
    return list;
}

QVariantList Equalizer::bandLabels() const {
    static const QStringList labels = {
        "32", "64", "125", "250", "500", "1K", "2K", "4K", "8K", "16K"
    };
    QVariantList list;
    list.reserve(kBandCount);
    for (int i = 0; i < kBandCount; ++i) {
        QVariantMap map;
        map["label"] = labels.value(i);
        map["frequency"] = frequencies()[i];
        list.append(map);
    }
    return list;
}

QVariantList Equalizer::presets() const {
    QVariantList list;
    list.reserve(presetTable().size());
    for (const Preset &p : presetTable()) {
        QVariantMap map;
        map["id"] = p.id;
        map["name"] = p.name;
        map["description"] = p.description;
        map["preamp"] = p.preamp;
        QVariantList g;
        g.reserve(kBandCount);
        for (double v : p.gains) g.append(v);
        map["gains"] = g;
        list.append(map);
    }
    return list;
}

void Equalizer::setEnabled(bool enabled) {
    {
        QMutexLocker locker(&m_mutex);
        if (m_enabled == enabled) return;
        m_enabled = enabled;
        publishDspSnapshot();
    }
    schedulePersist();
    emit enabledChanged();
}

void Equalizer::setPreset(const QString &presetId) {
    const Preset *p = findPreset(presetId);
    if (!p) return;
    bool gainsChangedNow = false;
    bool preampChangedNow = false;
    {
        QMutexLocker locker(&m_mutex);
        if (m_preset == p->id && m_gains == p->gains
            && std::abs(m_preamp - p->preamp) < 0.001) {
            return;
        }
        gainsChangedNow = (m_gains != p->gains);
        preampChangedNow = std::abs(m_preamp - p->preamp) > 0.0001;
        m_gains = p->gains;
        m_preamp = p->preamp;
        m_preset = p->id;
        publishDspSnapshot();
    }
    schedulePersist();
    if (gainsChangedNow) emit gainsChanged();
    if (preampChangedNow) emit preampChanged();
    emit presetChanged();
}

void Equalizer::setPreamp(double preamp) {
    preamp = std::clamp(preamp, kMinPreamp, kMaxPreamp);
    {
        QMutexLocker locker(&m_mutex);
        if (std::abs(m_preamp - preamp) < 0.005) return;
        m_preamp = preamp;
        publishDspSnapshot();
    }
    schedulePersist();
    emit preampChanged();
}

void Equalizer::setBandGain(int index, double gain) {
    if (index < 0 || index >= kBandCount) return;
    gain = std::clamp(std::round(gain * 2.0) / 2.0, kMinGain, kMaxGain);
    bool presetChangedNow = false;
    {
        QMutexLocker locker(&m_mutex);
        if (std::abs(m_gains[index] - gain) < 0.001) return;
        m_gains[index] = gain;
        presetChangedNow = updatePresetFromGains();
        publishDspSnapshot();
    }
    schedulePersist();
    if (presetChangedNow) emit presetChanged();
    emit gainsChanged();
}

void Equalizer::resetFlat() {
    setPreset(QStringLiteral("flat"));
}

bool Equalizer::updatePresetFromGains() {
    QString matched = QStringLiteral("custom");
    for (const Preset &p : presetTable()) {
        bool same = true;
        for (int i = 0; i < kBandCount; ++i) {
            if (std::abs(m_gains[i] - p.gains[i]) > 0.05) { same = false; break; }
        }
        if (same) { matched = p.id; break; }
    }
    if (m_preset == matched) return false;
    m_preset = matched;
    return true;
}

void Equalizer::publishDspSnapshot() {
    const int nextSlot = (m_activeDspSlot.load(std::memory_order_relaxed) + 1) % 3;
    DspSnapshot &snap = m_dspSlots[static_cast<size_t>(nextSlot)];
    snap.preampGain = static_cast<float>(std::pow(10.0, m_preamp / 20.0));
    snap.active = m_enabled && (std::abs(m_preamp) > kFlatEpsilon
                                || std::any_of(m_gains.begin(), m_gains.end(), [](double g) {
                                       return std::abs(g) > kFlatEpsilon;
                                   }));

    const auto &freqs = frequencies();
    for (int b = 0; b < kBandCount; ++b) {
        Coeff c;
        const double gain = m_gains[b];
        const double f = freqs[b];
        if (std::abs(gain) > kFlatEpsilon && f < m_sampleRate * 0.47) {
            const double A = std::pow(10.0, gain / 40.0);
            const double w0 = 2.0 * kPi * f / m_sampleRate;
            const double cosW = std::cos(w0);
            const double alpha = std::sin(w0) / (2.0 * kBandQ);
            const double a0 = 1.0 + alpha / A;
            c.b0 = static_cast<float>((1.0 + alpha * A) / a0);
            c.b1 = static_cast<float>((-2.0 * cosW) / a0);
            c.b2 = static_cast<float>((1.0 - alpha * A) / a0);
            c.a1 = static_cast<float>((-2.0 * cosW) / a0);
            c.a2 = static_cast<float>((1.0 - alpha / A) / a0);
            c.bypass = false;
        }
        snap.coeffs[b] = c;
    }
    m_activeDspSlot.store(nextSlot, std::memory_order_release);
}

void Equalizer::prepare(double sampleRate) {
    if (sampleRate < 8000.0) sampleRate = 48000.0;
    {
        QMutexLocker locker(&m_mutex);
        if (std::abs(sampleRate - m_sampleRate) < 0.5) return;
        m_sampleRate = sampleRate;
        publishDspSnapshot();
    }
    reset();
}

void Equalizer::reset() {
    m_resetEpoch.fetch_add(1, std::memory_order_release);
}

void Equalizer::process(float *interleavedStereo, int frames) const {
    if (!interleavedStereo || frames <= 0) return;

    const quint64 epoch = m_resetEpoch.load(std::memory_order_acquire);
    if (epoch != m_seenResetEpoch) {
        m_seenResetEpoch = epoch;
        for (auto &band : m_states) {
            for (auto &ch : band) ch = FilterState {};
        }
    }

    const int slot = m_activeDspSlot.load(std::memory_order_acquire);
    const DspSnapshot &snap = m_dspSlots[static_cast<size_t>(slot)];
    if (!snap.active) return;

    const float preampGain = snap.preampGain;
    for (int f = 0; f < frames; ++f) {
        float ch[2] = {
            interleavedStereo[f * 2] * preampGain,
            interleavedStereo[f * 2 + 1] * preampGain
        };
        for (int b = 0; b < kBandCount; ++b) {
            const Coeff &c = snap.coeffs[b];
            if (c.bypass) continue;
            for (int k = 0; k < 2; ++k) {
                FilterState &s = m_states[b][k];
                const float x = ch[k];
                const float y = c.b0 * x + c.b1 * s.x1 + c.b2 * s.x2
                                - c.a1 * s.y1 - c.a2 * s.y2;
                s.x2 = s.x1;
                s.x1 = x;
                s.y2 = s.y1;
                s.y1 = y;
                ch[k] = y;
            }
        }
        // Gentle saturation guard: transparent for normal levels, tames overloads.
        for (int k = 0; k < 2; ++k) {
            float v = ch[k];
            if (v > 0.98f || v < -0.98f) v = std::tanh(v);
            interleavedStereo[f * 2 + k] = std::clamp(v, -1.0f, 1.0f);
        }
    }
}
