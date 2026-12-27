#include "WaveformSeekBarItem.h"

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <algorithm>
#include <cmath>

WaveformSeekBarItem::WaveformSeekBarItem(QQuickItem *parent)
    : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    m_batch.reserve(4096);
}

void WaveformSeekBarItem::setDisplayRatio(qreal r) {
    r = std::clamp(r, 0.0, 1.0);
    if (qAbs(m_displayRatio - r) < 0.0001) return;
    const int oldPx = static_cast<int>(std::lround(m_displayRatio * width()));
    const int newPx = static_cast<int>(std::lround(r * width()));
    m_displayRatio = r;
    emit displayRatioChanged();
    if (oldPx != newPx) update();
}

void WaveformSeekBarItem::setHoverRatio(qreal r) {
    if (qAbs(m_hoverRatio - r) < 0.0005) return;
    m_hoverRatio = r;
    emit hoverRatioChanged();
    if (m_hovered) update();
}

void WaveformSeekBarItem::setHovered(bool h) {
    if (m_hovered == h) return;
    m_hovered = h;
    emit hoveredChanged();
    update();
}

void WaveformSeekBarItem::setActive(bool a) {
    if (m_active == a) return;
    m_active = a;
    emit activeChanged();
    update();
}

void WaveformSeekBarItem::setCompact(bool c) {
    if (m_compact == c) return;
    m_compact = c;
    emit compactChanged();
    update();
}

void WaveformSeekBarItem::setSeed(int s) {
    if (m_seed == s) return;
    m_seed = s;
    emit seedChanged();
    update();
}

void WaveformSeekBarItem::setWaveform(const QVariantList &wf) {
    m_waveformRaw = wf;
    m_waveform.clear();
    m_waveform.reserve(static_cast<size_t>(wf.size()));
    for (const QVariant &v : wf) {
        bool ok = false;
        const float f = v.toFloat(&ok);
        m_waveform.push_back((ok && std::isfinite(f)) ? f : 0.12f);
    }
    emit waveformChanged();
    update();
}

void WaveformSeekBarItem::setAccentColor(const QColor &c) {
    if (m_accent == c) return;
    m_accent = c;
    emit themeChanged();
    update();
}

void WaveformSeekBarItem::setHotColor(const QColor &c) {
    if (m_hot == c) return;
    m_hot = c;
    emit themeChanged();
    update();
}

void WaveformSeekBarItem::setPlayheadColor(const QColor &c) {
    if (m_playhead == c) return;
    m_playhead = c;
    emit themeChanged();
    update();
}

float WaveformSeekBarItem::barHeight(int i, int count) const {
    if (m_waveform.size() > 1) {
        const float pos = (static_cast<float>(i) / static_cast<float>(std::max(1, count - 1)))
                          * static_cast<float>(m_waveform.size() - 1);
        const size_t i0 = static_cast<size_t>(pos);
        const size_t i1 = std::min(m_waveform.size() - 1, i0 + 1);
        const float t = pos - static_cast<float>(i0);
        const float val = m_waveform[i0] + (m_waveform[i1] - m_waveform[i0]) * t;
        return std::clamp(val, 0.10f, 1.0f);
    }
    // Deterministic track-specific silhouette while waveform analysis runs.
    const float x = static_cast<float>(i) / static_cast<float>(std::max(1, count - 1));
    const float p = std::sin(x * 21.0f + static_cast<float>(m_seed) * 1.37f) * 0.5f + 0.5f;
    const float q = std::sin(x * 9.0f - static_cast<float>(m_seed) * 0.71f + 1.3f) * 0.5f + 0.5f;
    const float c = std::sin(x * sgdraw::kPi) * 0.5f + 0.5f;
    return std::clamp(0.22f + 0.42f * p * (0.45f + 0.55f * q) + 0.36f * c * (0.5f + 0.5f * p),
                      0.16f, 1.0f);
}

void WaveformSeekBarItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

QSGNode *WaveformSeekBarItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) {
    const float w = static_cast<float>(width());
    const float h = static_cast<float>(height());
    m_batch.clear();

    if (w >= 2.0f && h >= 2.0f) {
        const float pitch = m_compact ? 2.8f : 3.0f;
        const int count = std::clamp(static_cast<int>(w / pitch), 24, 480);
        const float slot = w / static_cast<float>(count);
        const float barW = std::clamp(slot * 0.62f, 1.1f, 4.2f);
        const float gap = slot - barW;
        const float progressX = static_cast<float>(m_displayRatio) * w;
        const float pad = m_compact ? 2.0f : 4.0f;
        const float innerH = std::max(1.0f, h - pad * 2.0f);
        const QColor white(255, 255, 255);
        const float hoverR = static_cast<float>(m_hoverRatio);

        for (int i = 0; i < count; ++i) {
            const float cx = (static_cast<float>(i) + 0.5f) * slot;
            const bool played = m_active && cx <= progressX;
            const float bh = barHeight(i, count) * innerH * (m_active ? 1.0f : 0.45f);
            const float y = (h - bh) * 0.5f;
            const float x = static_cast<float>(i) * slot + gap * 0.5f;

            if (played) {
                const float r = std::min(barW * 0.5f, 2.0f);
                m_batch.pushRoundedRect(x, y, barW, bh, r, m_hot, 1.0f, m_accent, 0.85f, 5);
            } else {
                const float boost = (m_hovered && hoverR >= 0.0f)
                    ? std::max(0.0f, 1.0f - std::abs(cx / w - hoverR) * 14.0f)
                    : 0.0f;
                const float a = 0.11f + boost * 0.25f;
                const float r = std::min(barW * 0.5f, 2.0f);
                m_batch.pushRoundedRect(x, y, barW, bh, r, white, a, white, a, 5);
            }
        }

        if (m_active) {
            const float px = std::clamp(progressX, 1.0f, w - 1.0f);
            m_batch.pushRectAA(px - 3.0f, 1.0f, 6.0f, h - 2.0f, m_accent, 0.22f, 1.2f);
            m_batch.pushRectAA(px - 1.5f, 1.0f, 3.0f, h - 2.0f, m_accent, 0.40f, 0.8f);
            m_batch.pushRectAA(px - 0.75f, 1.0f, 1.5f, h - 2.0f, m_hot, 0.95f, 0.5f);
            m_batch.pushDisc(px, h * 0.5f, m_compact ? 2.6f : 3.6f, m_playhead, 1.0f, 24);
        }
    }

    return m_batch.uploadAutoTo(oldNode, window(), w, h, m_swBuffer);
}
