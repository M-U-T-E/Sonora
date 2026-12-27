#pragma once

#include <QObject>

#include <memory>

// Keeps Sonora's volume and mute state in sync with its per-app audio session
// in the Windows Volume Mixer (WASAPI ISimpleAudioVolume). Changes made in the
// mixer are reported back through externalVolumeChanged(). On non-Windows
// platforms this is an inert stub.
class WindowsVolumeMixer : public QObject {
    Q_OBJECT

public:
    explicit WindowsVolumeMixer(QObject *parent = nullptr);
    ~WindowsVolumeMixer() override;

    bool isBound() const;

    // Push the app's volume (0..1) and mute state to the Windows audio session.
    // While no session exists the values are remembered and applied as soon as
    // the process's session appears.
    void apply(double volume, bool muted);

    // Re-scan the render endpoints for this process's audio session (after the
    // output sink was recreated, the output device changed, or the session was
    // disconnected).
    void refreshSession();

    // Enables/disables background WASAPI session polling (active playback only).
    void setActive(bool active);

    // Called on the GUI thread when WASAPI reports the session is gone.
    void invalidateSession();

    // Called on the GUI thread when WASAPI reports a volume/mute change made
    // outside the app (Volume Mixer, Windows Settings, ...).
    void applyExternalChange(double volume, bool muted);

signals:
    void sessionBoundChanged(bool bound);
    void externalVolumeChanged(double volume, bool muted);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
