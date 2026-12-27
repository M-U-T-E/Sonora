#pragma once

#include <QWidget>
#include <array>

class AudioPipeline;

// 60 FPS HiDPI 32-band logarithmic FFT spectrum analyzer with peak-hold caps,
// bass/mid/high energy readouts, AGC peak line, and beat flash lamp.
class AudioFftWidget : public QWidget {
    Q_OBJECT

public:
    explicit AudioFftWidget(AudioPipeline *pipeline, bool compact = false, QWidget *parent = nullptr);

    void tick(double dtSec);

protected:
    QSize sizeHint() const override { return m_compact ? QSize(88, 22) : QSize(480, 140); }
    void paintEvent(QPaintEvent *e) override;

private:
    AudioPipeline *m_pipeline = nullptr;
    bool m_compact = false;
    std::array<float, 32> m_peaks {};
};
