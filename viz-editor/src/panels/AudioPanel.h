#pragma once

#include <QWidget>

class AudioFftWidget;
class AudioPipeline;
class LiveBridge;
class QLabel;

// Full 32-band Audio Spectrum FFT analyzer dock panel + LiveBridge telemetry.
class AudioPanel : public QWidget {
    Q_OBJECT

public:
    explicit AudioPanel(AudioPipeline *audio, LiveBridge *bridge, QWidget *parent = nullptr);
    void tick(double dtSec);

private:
    AudioPipeline *m_audio = nullptr;
    LiveBridge *m_bridge = nullptr;
    AudioFftWidget *m_fft = nullptr;
    QLabel *m_bridgeLbl = nullptr;
    QLabel *m_metricsLbl = nullptr;
};
