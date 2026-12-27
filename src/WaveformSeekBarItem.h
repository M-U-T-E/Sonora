#pragma once

#include <QColor>
#include <QImage>
#include <QQuickItem>
#include <QVariantList>
#include <vector>

#include "SceneGraphDraw.h"

// Pure GPU scene-graph waveform seek bar (single batched QSGVertexColorMaterial
// draw call, zero QImage backing store, zero reallocation during window resize).
class WaveformSeekBarItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(qreal displayRatio READ displayRatio WRITE setDisplayRatio NOTIFY displayRatioChanged)
    Q_PROPERTY(qreal hoverRatio READ hoverRatio WRITE setHoverRatio NOTIFY hoverRatioChanged)
    Q_PROPERTY(bool hovered READ hovered WRITE setHovered NOTIFY hoveredChanged)
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool compact READ compact WRITE setCompact NOTIFY compactChanged)
    Q_PROPERTY(int seed READ seed WRITE setSeed NOTIFY seedChanged)
    Q_PROPERTY(QVariantList waveform READ waveform WRITE setWaveform NOTIFY waveformChanged)
    Q_PROPERTY(QColor accentColor READ accentColor WRITE setAccentColor NOTIFY themeChanged)
    Q_PROPERTY(QColor hotColor READ hotColor WRITE setHotColor NOTIFY themeChanged)
    Q_PROPERTY(QColor playheadColor READ playheadColor WRITE setPlayheadColor NOTIFY themeChanged)

public:
    explicit WaveformSeekBarItem(QQuickItem *parent = nullptr);

    qreal displayRatio() const { return m_displayRatio; }
    qreal hoverRatio() const { return m_hoverRatio; }
    bool hovered() const { return m_hovered; }
    bool active() const { return m_active; }
    bool compact() const { return m_compact; }
    int seed() const { return m_seed; }
    QVariantList waveform() const { return m_waveformRaw; }
    QColor accentColor() const { return m_accent; }
    QColor hotColor() const { return m_hot; }
    QColor playheadColor() const { return m_playhead; }

    void setDisplayRatio(qreal r);
    void setHoverRatio(qreal r);
    void setHovered(bool h);
    void setActive(bool a);
    void setCompact(bool c);
    void setSeed(int s);
    void setWaveform(const QVariantList &wf);
    void setAccentColor(const QColor &c);
    void setHotColor(const QColor &c);
    void setPlayheadColor(const QColor &c);

signals:
    void displayRatioChanged();
    void hoverRatioChanged();
    void hoveredChanged();
    void activeChanged();
    void compactChanged();
    void seedChanged();
    void waveformChanged();
    void themeChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    float barHeight(int i, int count) const;

    qreal m_displayRatio = 0.0;
    qreal m_hoverRatio = -1.0;
    bool m_hovered = false;
    bool m_active = false;
    bool m_compact = false;
    int m_seed = 0;

    QVariantList m_waveformRaw;
    std::vector<float> m_waveform;

    QColor m_accent{ QStringLiteral("#8B5CF6") };
    QColor m_hot{ QStringLiteral("#C4B5FD") };
    QColor m_playhead{ QStringLiteral("#F4F6FC") };

    sgdraw::VertexBatch m_batch;
    QImage m_swBuffer;
};
