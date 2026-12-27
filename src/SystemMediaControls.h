#pragma once

#include <QObject>
#include <QTimer>

#include <memory>

class AppSettings;
class AudioEngine;
class QWindow;

// Publishes playback to Windows System Media Transport Controls (SMTC): the
// session API used by the Windows media overlay, hardware media keys,
// Rainmeter's NowPlaying measure, Windhawk taskbar media mods and similar
// desktop widgets.
class SystemMediaControls : public QObject {
    Q_OBJECT

public:
    explicit SystemMediaControls(AudioEngine *engine, AppSettings *settings,
                                 QObject *parent = nullptr);
    ~SystemMediaControls() override;

    // Call once the main window has a native handle (after QML is loaded).
    void initialize(QWindow *window);
    bool isAvailable() const;

    // Re-publish metadata, e.g. after the library scanner has extracted artwork.
    void refreshMetadata();

    // Invoked on the GUI thread after being marshalled from WinRT callbacks.
    void handleButton(int button);
    void handleSeekRequest(qint64 positionMs);
    void handleShuffleRequest(bool enabled);
    void handleAutoRepeatRequest(int smtcMode);

private:
    void updateMetadata();
    void updatePlaybackState();
    void updateTimeline();
    void updatePlaybackOptions();

    struct Impl;
    std::unique_ptr<Impl> m_impl;
    AudioEngine *m_engine = nullptr;
    AppSettings *m_settings = nullptr;
    QTimer *m_timelineTimer = nullptr;
    bool m_initialized = false;
    qint64 m_lastTimelinePosMs = -1;
};
