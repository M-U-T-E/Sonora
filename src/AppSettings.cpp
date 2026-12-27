#include "AppSettings.h"
#include "DatabaseManager.h"

#include <QColor>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QProcess>
#include <QScreen>
#include <QTimer>
#include <QWindow>
#include <algorithm>

namespace {
constexpr double kMinGlass = 0.25;
constexpr double kMaxGlass = 1.0;
const QString kLegacyDefaultAccent = QStringLiteral("#1ED760");

const QStringList &knownSkins() {
    static const QStringList skins = {
        QStringLiteral("nebula"), QStringLiteral("ember"),
        QStringLiteral("glacier"), QStringLiteral("void")
    };
    return skins;
}
} // namespace

AppSettings::AppSettings(DatabaseManager *db, QObject *parent)
    : QObject(parent), m_db(db), m_persistTimer(new QTimer(this)) {
    m_persistTimer->setSingleShot(true);
    m_persistTimer->setInterval(200);
    connect(m_persistTimer, &QTimer::timeout, this, &AppSettings::flushPending);
    m_volume = std::clamp(m_db->getSetting("volume", "0.75").toDouble(), 0.0, 1.0);
    m_shuffle = m_db->getSetting("shuffle", "0").toInt() != 0;
    m_repeatMode = std::clamp(m_db->getSetting("repeat_mode", "0").toInt(), 0, 2);
    m_playbackRate = std::clamp(m_db->getSetting("playback_rate", "1.0").toDouble(), 0.5, 2.0);
    m_visualizerSensitivity = std::clamp(m_db->getSetting("viz_sensitivity", "1.25").toDouble(), 0.4, 3.0);
    m_visualizerMode = std::clamp(m_db->getSetting("viz_mode", "0").toInt(), 0, kVisualizerModeCount - 1);
    m_visualizerShaderId = m_db->getSetting("viz_shader_id", "");
    // The visualizer response curve lives under its own key so it never collides
    // with the real audio equalizer's preset (stored as "eq_preset").
    m_visualizerProfile = m_db->getSetting("viz_profile", "Flat");
    m_visualizerHud = m_db->getSetting("viz_hud", "1").toInt() != 0;

    m_accentColor = m_db->getSetting("accent_color", kDefaultAccent);
    // Migrate the old built-in green default to the new Sonora violet.
    if (m_accentColor.compare(kLegacyDefaultAccent, Qt::CaseInsensitive) == 0) {
        m_accentColor = QString::fromLatin1(kDefaultAccent);
        persist("accent_color", m_accentColor);
    }

    m_skin = m_db->getSetting("skin", "nebula");
    if (!knownSkins().contains(m_skin)) m_skin = "nebula";
    m_ambientEnabled = m_db->getSetting("ambient_enabled", "1").toInt() != 0;
    m_glassOpacity = std::clamp(m_db->getSetting("glass_opacity", "0.55").toDouble(), kMinGlass, kMaxGlass);
    m_density = m_db->getSetting("density", "comfortable") == "compact" ? "compact" : "comfortable";
    m_minimizeToTray = m_db->getSetting("minimize_to_tray", "1").toInt() != 0;
    m_hardwareAcceleration = m_db->getSetting("hardware_acceleration", "0").toInt() != 0;
    m_activeHardwareAcceleration = m_hardwareAcceleration;
    m_audioDeviceId = m_db->getSetting("audio_device_id", "");
}

AppSettings::~AppSettings() {
    if (m_persistTimer && m_persistTimer->isActive()) {
        m_persistTimer->stop();
        flushPending();
    }
}

void AppSettings::persist(const QString &key, const QString &value) {
    m_pendingSettings.insert(key, value);
    if (m_persistTimer) m_persistTimer->start();
}

void AppSettings::flushPending() {
    if (m_pendingSettings.isEmpty()) return;
    QHash<QString, QString> batch = std::move(m_pendingSettings);
    m_pendingSettings.clear();
    m_db->setSettingsBatch(batch);
}

QRectF AppSettings::screenWorkArea(QWindow *window) const {
    QScreen *screen = window ? window->screen() : nullptr;
    if (!screen) screen = QGuiApplication::primaryScreen();
    if (!screen) return QRectF();
    return QRectF(screen->availableGeometry());
}

void AppSettings::setVolume(double v) {
    v = std::clamp(v, 0.0, 1.0);
    if (qFuzzyCompare(m_volume + 1.0, v + 1.0)) return;
    m_volume = v;
    persist("volume", QString::number(v, 'f', 3));
    emit volumeChanged();
}

void AppSettings::setShuffle(bool v) {
    if (m_shuffle == v) return;
    m_shuffle = v;
    persist("shuffle", v ? "1" : "0");
    emit shuffleChanged();
}

void AppSettings::setRepeatMode(int v) {
    v = std::clamp(v, 0, 2);
    if (m_repeatMode == v) return;
    m_repeatMode = v;
    persist("repeat_mode", QString::number(v));
    emit repeatModeChanged();
}

void AppSettings::setPlaybackRate(double v) {
    v = std::clamp(v, 0.5, 2.0);
    if (qFuzzyCompare(m_playbackRate, v)) return;
    m_playbackRate = v;
    persist("playback_rate", QString::number(v, 'f', 2));
    emit playbackRateChanged();
}

void AppSettings::setVisualizerSensitivity(double v) {
    v = std::clamp(v, 0.4, 3.0);
    if (qFuzzyCompare(m_visualizerSensitivity, v)) return;
    m_visualizerSensitivity = v;
    persist("viz_sensitivity", QString::number(v, 'f', 2));
    emit visualizerSettingsChanged();
}

void AppSettings::setVisualizerMode(int v) {
    v = std::clamp(v, 0, kVisualizerModeCount - 1);
    if (m_visualizerMode == v) return;
    m_visualizerMode = v;
    persist("viz_mode", QString::number(v));
    emit visualizerSettingsChanged();
}

void AppSettings::setVisualizerShaderId(const QString &id) {
    if (m_visualizerShaderId == id) return;
    m_visualizerShaderId = id;
    persist("viz_shader_id", id);
    emit visualizerSettingsChanged();
}

void AppSettings::setVisualizerProfile(const QString &v) {
    if (m_visualizerProfile == v) return;
    m_visualizerProfile = v;
    persist("viz_profile", v);
    emit visualizerSettingsChanged();
}

void AppSettings::setVisualizerHud(bool v) {
    if (m_visualizerHud == v) return;
    m_visualizerHud = v;
    persist("viz_hud", v ? "1" : "0");
    emit visualizerSettingsChanged();
}

void AppSettings::setAccentColor(const QString &hex) {
    const QColor c(hex);
    if (!c.isValid() || m_accentColor == hex) return;
    m_accentColor = hex;
    persist("accent_color", hex);
    emit appearanceChanged();
}

void AppSettings::setSkin(const QString &skin) {
    if (!knownSkins().contains(skin) || m_skin == skin) return;
    m_skin = skin;
    persist("skin", skin);
    emit appearanceChanged();
}

void AppSettings::setAmbientEnabled(bool v) {
    if (m_ambientEnabled == v) return;
    m_ambientEnabled = v;
    persist("ambient_enabled", v ? "1" : "0");
    emit appearanceChanged();
}

void AppSettings::setGlassOpacity(double v) {
    v = std::clamp(v, kMinGlass, kMaxGlass);
    if (qFuzzyCompare(m_glassOpacity, v)) return;
    m_glassOpacity = v;
    persist("glass_opacity", QString::number(v, 'f', 2));
    emit appearanceChanged();
}

void AppSettings::setDensity(const QString &density) {
    const QString clean = density == "compact" ? "compact" : "comfortable";
    if (m_density == clean) return;
    m_density = clean;
    persist("density", clean);
    emit appearanceChanged();
}

void AppSettings::setMinimizeToTray(bool v) {
    if (m_minimizeToTray == v) return;
    m_minimizeToTray = v;
    persist("minimize_to_tray", v ? "1" : "0");
    emit generalSettingsChanged();
}

void AppSettings::setHardwareAcceleration(bool v) {
    if (m_hardwareAcceleration == v) return;
    m_hardwareAcceleration = v;
    persist("hardware_acceleration", v ? "1" : "0");
    emit generalSettingsChanged();
}

void AppSettings::restartApplication() {
    if (m_persistTimer && m_persistTimer->isActive()) {
        m_persistTimer->stop();
    }
    flushPending();
    const QString exe = QCoreApplication::applicationFilePath();
    QStringList args = QCoreApplication::arguments().mid(1);
    if (!args.contains(QStringLiteral("--restart"))) {
        args.append(QStringLiteral("--restart"));
    }
    QProcess::startDetached(exe, args);
    // Use exit(0) instead of quit() so QGuiApplication does not abort shutdown
    // when Main.qml's onClosing intercepts close events to minimize to tray.
    QCoreApplication::exit(0);
}

void AppSettings::setAudioDeviceId(const QString &id) {
    if (m_audioDeviceId == id) return;
    m_audioDeviceId = id;
    persist("audio_device_id", id);
    emit audioDeviceChanged();
}
