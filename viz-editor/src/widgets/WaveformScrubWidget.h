#pragma once

#include <QWidget>

// Interactive transport footer waveform progress scrubber.
class WaveformScrubWidget : public QWidget {
    Q_OBJECT

public:
    explicit WaveformScrubWidget(QWidget *parent = nullptr);

    void setProgress(double norm);
    double progress() const { return m_progress; }
    void setBeatEnergy(double beat);

signals:
    void seekRequested(double norm);

protected:
    QSize sizeHint() const override { return { 280, 26 }; }
    void paintEvent(QPaintEvent *e) override;
    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;

private:
    void emitFromX(double x);

    double m_progress = 0.25;
    double m_beat = 0.0;
    bool m_dragging = false;
};
