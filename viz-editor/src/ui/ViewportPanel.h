#pragma once

#include <QWidget>

class AudioPipeline;
class LiveBridge;
class MaskPainter;
class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class RhiViewportWidget;
class ShaderBuilder;

// Center Studio Viewport panel wrapping RhiViewportWidget with:
// - Floating Unreal-style minimal glass toolbar (2D|3D, Camera Rig, Orbit, Reset, Grid, Clean, Detach, Res·FPS)
// - Transparent overlay drawing mask brush cursor ring + live HUD layer previews (title/artist/clock/progress)
class ViewportPanel : public QWidget {
    Q_OBJECT

public:
    explicit ViewportPanel(ShaderBuilder *builder, AudioPipeline *audio,
                           MaskPainter *mask, LiveBridge *bridge,
                           QWidget *parent = nullptr);

    RhiViewportWidget *rhiViewport() const { return m_viewport; }
    void setCleanOutput(bool clean);
    void setCameraMode(const QString &mode);
    void setTelemetry(double fps, double frameMs);
    void setHudState(const QString &title, const QString &artist, double progressNorm);
    void refreshHudVisibility();

signals:
    void detachRequested();
    void fullscreenRequested();
    void cameraModeChanged(const QString &mode);
    void cleanOutputToggled(bool clean);

protected:
    void resizeEvent(QResizeEvent *e) override;

private:
    void repositionOverlays();

    ShaderBuilder *m_builder = nullptr;
    MaskPainter *m_mask = nullptr;
    RhiViewportWidget *m_viewport = nullptr;
    QWidget *m_overlay = nullptr;
    QFrame *m_toolbar = nullptr;

    QPushButton *m_btn2d = nullptr;
    QPushButton *m_btn3d = nullptr;
    QComboBox *m_rigCombo = nullptr;
    QPushButton *m_btnOrbit = nullptr;
    QPushButton *m_btnResetCam = nullptr;
    QPushButton *m_btnGrid = nullptr;
    QPushButton *m_btnClean = nullptr;
    QPushButton *m_btnDetach = nullptr;
    QLabel *m_resLabel = nullptr;

    QString m_hudTitle;
    QString m_hudArtist;
    double m_hudProgress = 0.0;
    bool m_cleanOutput = false;
    bool m_showHudTitle = false;
    bool m_showHudProgress = false;
    bool m_showHudClock = false;
};
