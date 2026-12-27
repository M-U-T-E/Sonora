#pragma once

#include <QColor>
#include <QImage>
#include <QQuickItem>
#include <array>

#include "SceneGraphDraw.h"
#include "SpectrumAnalyzer.h"

// Pure GPU 8-mode spectrum visualizer backed by QSGVertexColorMaterial.
// Replaces the 800-line JS HTML5 Canvas with a single vertex batch: zero QImage
// backing store, zero resize reallocation spikes, zero QV4 GC churn.
class VisualizerItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QObject *analyzer READ analyzer WRITE setAnalyzer NOTIFY analyzerChanged)
    Q_PROPERTY(int mode READ mode WRITE setMode NOTIFY modeChanged)
    Q_PROPERTY(bool compact READ compact WRITE setCompact NOTIFY compactChanged)
    Q_PROPERTY(bool playing READ playing WRITE setPlaying NOTIFY playingChanged)
    Q_PROPERTY(bool drawBackground READ drawBackground WRITE setDrawBackground NOTIFY drawBackgroundChanged)
    Q_PROPERTY(qreal phase READ phase WRITE setPhase NOTIFY phaseChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY themeChanged)
    Q_PROPERTY(QColor secondaryColor READ secondaryColor WRITE setSecondaryColor NOTIFY themeChanged)
    Q_PROPERTY(QColor altColor READ altColor WRITE setAltColor NOTIFY themeChanged)
    Q_PROPERTY(QColor hotColor READ hotColor WRITE setHotColor NOTIFY themeChanged)
    Q_PROPERTY(QColor bgWindowColor READ bgWindowColor WRITE setBgWindowColor NOTIFY themeChanged)
    Q_PROPERTY(QColor bgSurfaceColor READ bgSurfaceColor WRITE setBgSurfaceColor NOTIFY themeChanged)

public:
    explicit VisualizerItem(QQuickItem *parent = nullptr);

    QObject *analyzer() const { return m_analyzer; }
    int mode() const { return m_mode; }
    bool compact() const { return m_compact; }
    bool playing() const { return m_playing; }
    bool drawBackground() const { return m_drawBackground; }
    qreal phase() const { return m_phase; }
    QColor accentColor() const { return m_acc; }
    QColor secondaryColor() const { return m_sec; }
    QColor altColor() const { return m_alt; }
    QColor hotColor() const { return m_hot; }
    QColor bgWindowColor() const { return m_bgWindow; }
    QColor bgSurfaceColor() const { return m_bgSurface; }

    void setAnalyzer(QObject *obj);
    void setMode(int m);
    void setCompact(bool c);
    void setPlaying(bool p);
    void setDrawBackground(bool d);
    void setPhase(qreal p);
    void setAccentColor(const QColor &c);
    void setSecondaryColor(const QColor &c);
    void setAltColor(const QColor &c);
    void setHotColor(const QColor &c);
    void setBgWindowColor(const QColor &c);
    void setBgSurfaceColor(const QColor &c);

signals:
    void analyzerChanged();
    void modeChanged();
    void compactChanged();
    void playingChanged();
    void drawBackgroundChanged();
    void phaseChanged();
    void themeChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    float idleLevel(float u) const;
    float specAt(float i, int fallbackCount) const;

    void paintNeonBars(float w, float h, float beat);
    void paintWaveRibbon(float w, float h, float t, float beat);
    void paintSolarRing(float w, float h, float t, float beat);
    void paintStarburst(float w, float h, float t, float beat);
    void paintSynthwave(float w, float h, float t, float beat);
    void paintOrbital(float w, float h, float t, float beat);
    void paintAurora(float w, float h, float t, float beat);
    void paintPulseGrid(float w, float h, float t, float beat);

    SpectrumAnalyzer *m_analyzer = nullptr;
    std::array<float, SpectrumAnalyzer::kBandCount> m_bands {};
    float m_beat = 0.0f;

    int m_mode = 0;
    bool m_compact = false;
    bool m_playing = false;
    bool m_drawBackground = true;
    qreal m_phase = 0.0;
    float m_swScale = 1.0f;

    QColor m_acc{ QStringLiteral("#8B5CF6") };
    QColor m_sec{ QStringLiteral("#22D3EE") };
    QColor m_alt{ QStringLiteral("#EC4899") };
    QColor m_hot{ QStringLiteral("#DDD6FE") };
    QColor m_bgWindow{ QStringLiteral("#070812") };
    QColor m_bgSurface{ QStringLiteral("#121428") };

    sgdraw::VertexBatch m_batch;
    QImage m_swBuffer;
};
