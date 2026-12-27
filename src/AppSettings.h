#pragma once

#include <QHash>
#include <QObject>
#include <QRectF>
#include <QString>

class DatabaseManager;
class QTimer;
class QWindow;

// Typed, persisted application settings. Every value is clamped and saved in one place.
class AppSettings : public QObject {
    Q_OBJECT
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY shuffleChanged)
    Q_PROPERTY(int repeatMode READ repeatMode WRITE setRepeatMode NOTIFY repeatModeChanged)
    Q_PROPERTY(double playbackRate READ playbackRate WRITE setPlaybackRate NOTIFY playbackRateChanged)
    Q_PROPERTY(double visualizerSensitivity READ visualizerSensitivity WRITE setVisualizerSensitivity NOTIFY visualizerSettingsChanged)
    Q_PROPERTY(int visualizerMode READ visualizerMode WRITE setVisualizerMode NOTIFY visualizerSettingsChanged)
    Q_PROPERTY(QString visualizerShaderId READ visualizerShaderId WRITE setVisualizerShaderId NOTIFY visualizerSettingsChanged)
    Q_PROPERTY(QString visualizerProfile READ visualizerProfile WRITE setVisualizerProfile NOTIFY visualizerSettingsChanged)
    Q_PROPERTY(bool visualizerHud READ visualizerHud WRITE setVisualizerHud NOTIFY visualizerSettingsChanged)
    Q_PROPERTY(QString accentColor READ accentColor WRITE setAccentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QString skin READ skin WRITE setSkin NOTIFY appearanceChanged)
    Q_PROPERTY(bool ambientEnabled READ ambientEnabled WRITE setAmbientEnabled NOTIFY appearanceChanged)
    Q_PROPERTY(double glassOpacity READ glassOpacity WRITE setGlassOpacity NOTIFY appearanceChanged)
    Q_PROPERTY(QString density READ density WRITE setDensity NOTIFY appearanceChanged)
    Q_PROPERTY(bool minimizeToTray READ minimizeToTray WRITE setMinimizeToTray NOTIFY generalSettingsChanged)
    Q_PROPERTY(bool hardwareAcceleration READ hardwareAcceleration WRITE setHardwareAcceleration NOTIFY generalSettingsChanged)
    Q_PROPERTY(bool activeHardwareAcceleration READ activeHardwareAcceleration CONSTANT)
    Q_PROPERTY(QString audioDeviceId READ audioDeviceId WRITE setAudioDeviceId NOTIFY audioDeviceChanged)

public:
    static constexpr int kVisualizerModeCount = 8;
    static constexpr const char *kDefaultAccent = "#8B5CF6";

    explicit AppSettings(DatabaseManager *db, QObject *parent = nullptr);
    ~AppSettings() override;

    double volume() const { return m_volume; }
    bool shuffle() const { return m_shuffle; }
    int repeatMode() const { return m_repeatMode; }
    double playbackRate() const { return m_playbackRate; }
    double visualizerSensitivity() const { return m_visualizerSensitivity; }
    int visualizerMode() const { return m_visualizerMode; }
    QString visualizerShaderId() const { return m_visualizerShaderId; }
    QString visualizerProfile() const { return m_visualizerProfile; }
    bool visualizerHud() const { return m_visualizerHud; }
    QString accentColor() const { return m_accentColor; }
    QString skin() const { return m_skin; }
    bool ambientEnabled() const { return m_ambientEnabled; }
    double glassOpacity() const { return m_glassOpacity; }
    QString density() const { return m_density; }
    bool minimizeToTray() const { return m_minimizeToTray; }
    bool hardwareAcceleration() const { return m_hardwareAcceleration; }
    bool activeHardwareAcceleration() const { return m_activeHardwareAcceleration; }
    void setActiveHardwareAcceleration(bool v) { m_activeHardwareAcceleration = v; }
    QString audioDeviceId() const { return m_audioDeviceId; }

    // Flushes pending writes, spawns a fresh Sonora instance, and quits.
    Q_INVOKABLE void restartApplication();

    // Work area (screen minus taskbar/dock) of the screen a window sits on, in
    // virtual-desktop coordinates. Used by the custom maximize button because
    // QML's Screen.desktopAvailable* spans every display.
    Q_INVOKABLE QRectF screenWorkArea(QWindow *window) const;

    void setVolume(double v);
    void setShuffle(bool v);
    void setRepeatMode(int v);
    void setPlaybackRate(double v);
    void setVisualizerSensitivity(double v);
    void setVisualizerMode(int v);
    void setVisualizerShaderId(const QString &id);
    void setVisualizerProfile(const QString &v);
    void setVisualizerHud(bool v);
    void setAccentColor(const QString &hex);
    void setSkin(const QString &skin);
    void setAmbientEnabled(bool v);
    void setGlassOpacity(double v);
    void setDensity(const QString &density);
    void setMinimizeToTray(bool v);
    void setHardwareAcceleration(bool v);
    void setAudioDeviceId(const QString &id);

signals:
    void volumeChanged();
    void shuffleChanged();
    void repeatModeChanged();
    void playbackRateChanged();
    void visualizerSettingsChanged();
    void appearanceChanged();
    void generalSettingsChanged();
    void audioDeviceChanged();

private:
    void persist(const QString &key, const QString &value);
    void flushPending();

    DatabaseManager *m_db;
    QTimer *m_persistTimer = nullptr;
    QHash<QString, QString> m_pendingSettings;
    double m_volume = 0.75;
    bool m_shuffle = false;
    int m_repeatMode = 0;
    double m_playbackRate = 1.0;
    double m_visualizerSensitivity = 1.25;
    int m_visualizerMode = 0;
    QString m_visualizerShaderId;
    QString m_visualizerProfile = QStringLiteral("Flat");
    bool m_visualizerHud = true;
    QString m_accentColor = QStringLiteral("#8B5CF6");
    QString m_skin = QStringLiteral("nebula");
    bool m_ambientEnabled = true;
    double m_glassOpacity = 0.55;
    QString m_density = QStringLiteral("comfortable");
    bool m_minimizeToTray = true;
    bool m_hardwareAcceleration = false;
    bool m_activeHardwareAcceleration = false;
    QString m_audioDeviceId;
};
