#pragma once

#include <QFrame>

class AudioFftWidget;
class AudioPipeline;
class LiveBridge;
class QLabel;
class QPushButton;
class QSlider;
class WaveformScrubWidget;

// Fixed global footer transport bar with Play/Pause/Loop, track readout, waveform scrubber,
// beat lamp, volume control, mini FFT meter, and Live Sync pill.
class TransportBar : public QFrame {
    Q_OBJECT

public:
    explicit TransportBar(AudioPipeline *audio, LiveBridge *bridge, QWidget *parent = nullptr);

    void tick(double dtSec);
    double progress() const;
    bool isPlaying() const { return m_playing; }
    double volumeFactor() const;

signals:
    void playToggled(bool playing);
    void seekRequested(double norm);

private:
    AudioPipeline *m_audio = nullptr;
    LiveBridge *m_bridge = nullptr;
    QPushButton *m_btnPlay = nullptr;
    QPushButton *m_btnLoop = nullptr;
    QPushButton *m_btnLive = nullptr;
    QLabel *m_trackTitle = nullptr;
    QLabel *m_trackArtist = nullptr;
    QLabel *m_beatDot = nullptr;
    QSlider *m_volume = nullptr;
    WaveformScrubWidget *m_scrub = nullptr;
    AudioFftWidget *m_miniFft = nullptr;
    bool m_playing = true;
    bool m_loop = true;
    double m_simProgress = 0.12;
};
