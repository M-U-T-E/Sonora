#include "VisualizerItem.h"

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <algorithm>
#include <cmath>

using namespace sgdraw;

VisualizerItem::VisualizerItem(QQuickItem *parent)
    : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
    m_batch.reserve(16384);
}

void VisualizerItem::setAnalyzer(QObject *obj) {
    auto *next = qobject_cast<SpectrumAnalyzer *>(obj);
    if (m_analyzer == next) return;
    m_analyzer = next;
    emit analyzerChanged();
    update();
}

void VisualizerItem::setMode(int m) {
    if (m_mode == m) return;
    m_mode = m;
    emit modeChanged();
    update();
}

void VisualizerItem::setCompact(bool c) {
    if (m_compact == c) return;
    m_compact = c;
    emit compactChanged();
    update();
}

void VisualizerItem::setPlaying(bool p) {
    if (m_playing == p) return;
    m_playing = p;
    emit playingChanged();
    update();
}

void VisualizerItem::setDrawBackground(bool d) {
    if (m_drawBackground == d) return;
    m_drawBackground = d;
    emit drawBackgroundChanged();
    update();
}

void VisualizerItem::setPhase(qreal p) {
    if (qAbs(m_phase - p) < 0.0001) return;
    m_phase = p;
    emit phaseChanged();
    update();
}

void VisualizerItem::setAccentColor(const QColor &c) {
    if (m_acc == c) return;
    m_acc = c;
    emit themeChanged();
    update();
}

void VisualizerItem::setSecondaryColor(const QColor &c) {
    if (m_sec == c) return;
    m_sec = c;
    emit themeChanged();
    update();
}

void VisualizerItem::setAltColor(const QColor &c) {
    if (m_alt == c) return;
    m_alt = c;
    emit themeChanged();
    update();
}

void VisualizerItem::setHotColor(const QColor &c) {
    if (m_hot == c) return;
    m_hot = c;
    emit themeChanged();
    update();
}

void VisualizerItem::setBgWindowColor(const QColor &c) {
    if (m_bgWindow == c) return;
    m_bgWindow = c;
    emit themeChanged();
    update();
}

void VisualizerItem::setBgSurfaceColor(const QColor &c) {
    if (m_bgSurface == c) return;
    m_bgSurface = c;
    emit themeChanged();
    update();
}

void VisualizerItem::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) update();
}

float VisualizerItem::idleLevel(float u) const {
    const float t = static_cast<float>(m_phase);
    const float v = 0.17f + 0.11f * std::sin(t * 1.25f + u * 7.5f)
                          + 0.07f * std::sin(t * 0.65f - u * 13.0f)
                          + 0.04f * std::sin(t * 2.10f + u * 21.0f);
    return std::max(0.02f, v);
}

float VisualizerItem::specAt(float i, int fallbackCount) const {
    constexpr int n = SpectrumAnalyzer::kBandCount;
    const int cnt = std::max(1, fallbackCount > 0 ? fallbackCount : n);
    if (!m_playing) {
        return idleLevel(i / static_cast<float>(std::max(1, cnt - 1)));
    }
    const int idx = std::clamp(static_cast<int>(i * static_cast<float>(n) / static_cast<float>(cnt)),
                               0, n - 1);
    return m_bands[static_cast<size_t>(idx)];
}

// ============================================================================
// Mode 0: Neon Bars
// ============================================================================
void VisualizerItem::paintNeonBars(float w, float h, float beat) {
    constexpr int count = 32;
    const float margin = m_compact ? 3.0f : w * 0.055f;
    const float baseline = m_compact ? h * 0.97f : h * 0.82f;
    const float areaW = w - margin * 2.0f;
    const float slot = areaW / static_cast<float>(count);
    const float barW = std::max(1.5f, slot * (m_compact ? 0.56f : 0.62f));
    const float maxH = m_compact ? h * 0.94f : h * 0.66f;

    if (!m_compact) {
        const float halfW = areaW * 0.5f;
        const float lineA = 0.35f + beat * 0.30f;
        m_batch.pushHGradRect(margin, baseline, halfW, 1.5f, m_acc, 0.0f, m_acc, lineA);
        m_batch.pushHGradRect(margin + halfW, baseline, halfW, 1.5f, m_acc, lineA, m_sec, 0.0f);
    }

    for (int i = 0; i < count; ++i) {
        const float v = m_playing
            ? m_bands[static_cast<size_t>(std::min(SpectrumAnalyzer::kBandCount - 1, i))]
            : idleLevel(static_cast<float>(i) / static_cast<float>(count - 1));
        const float bh = std::max(m_compact ? 1.5f : 3.0f, v * maxH);
        const float x = margin + static_cast<float>(i) * slot + (slot - barW) * 0.5f;
        const float top = baseline - bh;
        const QColor &baseCol = (i % 2 == 0) ? m_acc : m_sec;

        if (!m_compact) {
            const float br = std::min(barW * 0.92f, 8.0f);
            m_batch.pushRoundedRect(x - barW * 0.42f, top - 2.0f, barW * 1.84f, bh + 4.0f, br,
                                    m_acc, 0.07f + v * 0.10f, m_acc, 0.03f + v * 0.05f, 6);
        }
        const float barRad = std::min(barW * 0.5f, m_compact ? 2.0f : 4.0f);
        m_batch.pushRoundedRect(x, top, barW, bh, barRad, m_hot, 0.98f, baseCol, 0.78f, 6);

        if (!m_compact && bh > 6.0f) {
            const float ch = std::min(3.0f, bh * 0.3f);
            m_batch.pushRoundedRect(x + barW * 0.18f, top, barW * 0.64f, ch, 1.5f,
                                    m_hot, 0.90f, m_hot, 0.90f, 4);
        }
        if (!m_compact) {
            const float rh = std::min(h - baseline, bh * 0.42f);
            m_batch.pushRoundedRect(x, baseline + 2.0f, barW, rh, 2.0f,
                                    baseCol, 0.22f, m_acc, 0.0f, 4);
        }
    }
}

// ============================================================================
// Mode 1: Wave Ribbon
// ============================================================================
void VisualizerItem::paintWaveRibbon(float w, float h, float t, float beat) {
    const int layers = m_compact ? 2 : 4;
    constexpr int pts = 56;
    const QColor cols[4] = { m_acc, m_sec, m_alt, mixColor(m_acc, m_sec, 0.5f) };
    const float baseY = h * (m_compact ? 0.78f : 0.74f);
    std::array<float, pts + 1> ys {};

    for (int l = 0; l < layers; ++l) {
        const QColor &col = cols[l % 4];
        const float phaseOff = static_cast<float>(l) * 1.45f;
        const float speed = 0.55f + static_cast<float>(l) * 0.22f;
        const float ampBase = (m_compact ? h * 0.34f : h * 0.30f) * (1.0f - static_cast<float>(l) * 0.13f);
        const float yOff = (static_cast<float>(l) - static_cast<float>(layers - 1) * 0.5f)
                           * (m_compact ? h * 0.06f : h * 0.075f);
        const float fillA = 0.12f + 0.06f * static_cast<float>(layers - l);

        for (int k = 0; k <= pts; ++k) {
            const float u = static_cast<float>(k) / static_cast<float>(pts);
            const float v = specAt(u * 31.0f, 32);
            const float env = std::sin(u * kPi);
            const float wave = std::sin(u * kPi * (1.6f + static_cast<float>(l) * 0.35f) + t * speed + phaseOff);
            ys[static_cast<size_t>(k)] = baseY + yOff
                + wave * ampBase * 0.34f * env
                + std::sin(u * kPi * 3.1f - t * (0.7f + static_cast<float>(l) * 0.1f) + phaseOff) * h * 0.035f
                - v * h * (m_compact ? 0.42f : 0.34f) * env
                - beat * h * 0.04f * env;
        }

        for (int k = 0; k < pts; ++k) {
            const float x0 = (static_cast<float>(k) / static_cast<float>(pts)) * w;
            const float x1 = (static_cast<float>(k + 1) / static_cast<float>(pts)) * w;
            const float y0 = ys[static_cast<size_t>(k)];
            const float y1 = ys[static_cast<size_t>(k + 1)];
            m_batch.pushQuad(makeVertex(x0, y0, col, fillA),
                             makeVertex(x1, y1, col, fillA),
                             makeVertex(x1, h, col, 0.0f),
                             makeVertex(x0, h, col, 0.0f));
        }

        const float strokeW = m_compact ? 1.4f : (2.0f + static_cast<float>(layers - l) * 0.35f);
        const float strokeA = 0.55f + static_cast<float>(layers - l) * 0.12f;
        for (int k = 0; k < pts; ++k) {
            const float x0 = (static_cast<float>(k) / static_cast<float>(pts)) * w;
            const float x1 = (static_cast<float>(k + 1) / static_cast<float>(pts)) * w;
            const float y0 = ys[static_cast<size_t>(k)];
            const float y1 = ys[static_cast<size_t>(k + 1)];
            if (!m_compact) {
                m_batch.pushLine(x0, y0, x1, y1, strokeW * 3.2f, col, 0.10f + beat * 0.10f);
            }
            m_batch.pushLine(x0, y0, x1, y1, strokeW, col, strokeA);
        }
    }

    if (!m_compact) {
        const QColor sparkCol = mixColor(m_acc, m_sec, 0.5f);
        for (int s = 0; s < 7; ++s) {
            const float su = std::fmod(static_cast<float>(s) / 7.0f + t * 0.03f, 1.0f);
            const float sv = specAt(su * 31.0f, 32);
            const float sx = su * w;
            const float sy = baseY - sv * h * 0.34f * std::sin(su * kPi) - h * 0.02f;
            m_batch.pushDisc(sx, sy, 1.2f + sv * 2.2f, sparkCol, 0.35f + 0.55f * sv, 16);
        }
    }
}

// ============================================================================
// Mode 2: Solar Ring
// ============================================================================
void VisualizerItem::paintSolarRing(float w, float h, float t, float beat) {
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float R = std::min(w, h) * (m_compact ? 0.36f : 0.27f);
    const float outer = R * 1.42f;

    m_batch.pushRadialGlow(cx, cy, R * 0.3f, outer * 1.35f, m_acc, 0.22f + beat * 0.16f, m_sec, 0.0f, 36);

    const int rays = m_compact ? 48 : 96;
    const float rayBase = R * 1.06f;
    const float rayW = m_compact ? 1.2f : 2.0f;
    for (int i = 0; i < rays; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(rays);
        const float bi = std::abs(u - 0.5f) * 2.0f;
        const float v = specAt(bi * 31.0f, 32);
        const float ang = -kPi * 0.5f + u * kTwoPi + t * 0.22f;
        const float len = R * (0.06f + v * 0.46f);
        const float cosA = std::cos(ang), sinA = std::sin(ang);
        m_batch.pushLine(cx + cosA * rayBase, cy + sinA * rayBase,
                         cx + cosA * (rayBase + len), cy + sinA * (rayBase + len),
                         rayW, (u < 0.5f) ? m_acc : m_sec, 0.25f + 0.70f * v);
    }

    // Dashed rotating orbit ring
    const float dashStep = kTwoPi / 12.0f;
    for (int d = 0; d < 12; ++d) {
        const float a0 = t * 0.3f + static_cast<float>(d) * dashStep;
        m_batch.pushArcStroke(cx, cy, R * 1.04f, a0, a0 + dashStep * 0.6f,
                              m_compact ? 1.2f : 1.8f, m_acc, 0.55f, 8);
    }
    m_batch.pushArcStroke(cx, cy, R * 0.88f, 0.0f, kTwoPi, 1.0f, m_sec, 0.35f, 72);

    const float coreR = R * (0.62f + beat * 0.09f);
    if (!m_compact) {
        m_batch.pushRadialGlow(cx, cy, coreR * 0.55f, coreR * 1.55f, m_acc, 0.34f + beat * 0.22f, m_acc, 0.0f, 48);
    }
    m_batch.pushRadialGlow(cx, cy, 0.0f, coreR, m_hot, 0.96f, m_acc, 0.0f, 48);
    m_batch.pushRadialGlow(cx, cy, 0.0f, R * 0.42f, m_hot, 0.95f, m_sec, 0.0f, 36);
}

// ============================================================================
// Mode 3: Starburst
// ============================================================================
void VisualizerItem::paintStarburst(float w, float h, float t, float beat) {
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float R = std::min(w, h) * (m_compact ? 0.42f : 0.44f);
    const int spikes = m_compact ? 40 : 72;
    const float rot = t * 0.16f;

    m_batch.pushRadialGlow(cx, cy, 0.0f, R * 0.55f, m_acc, 0.35f + beat * 0.25f, m_acc, 0.0f, 32);

    for (int i = 0; i < spikes; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(spikes);
        const float mirrored = (u < 0.5f) ? u * 2.0f : (1.0f - u) * 2.0f;
        const float v = specAt(mirrored * 31.0f, 32);
        const bool isLong = (i % 2 == 0);
        const float ang = rot + u * kTwoPi;
        const float len = R * (isLong ? (0.22f + v * 0.78f) : (0.10f + v * 0.42f)) * (1.0f + beat * 0.08f);
        const float cosA = std::cos(ang), sinA = std::sin(ang);
        const QColor &col = isLong ? ((u < 0.5f) ? m_acc : m_sec) : m_hot;

        m_batch.pushLine(cx + cosA * len * 0.12f, cy + sinA * len * 0.12f,
                         cx + cosA * len, cy + sinA * len,
                         m_compact ? 3.0f : 6.0f, col, 0.10f + 0.20f * v);
        m_batch.pushLine(cx + cosA * len * 0.16f, cy + sinA * len * 0.16f,
                         cx + cosA * len, cy + sinA * len,
                         m_compact ? 1.1f : 1.6f, col, 0.35f + 0.65f * v);
    }

    const float coreR = std::min(w, h) * (0.035f + beat * 0.018f);
    m_batch.pushRadialGlow(cx, cy, 0.0f, coreR * 2.2f, m_hot, 1.0f, m_acc, 0.0f, 24);
}

// ============================================================================
// Mode 4: Synthwave
// ============================================================================
void VisualizerItem::paintSynthwave(float w, float h, float t, float beat) {
    const float horizon = h * (m_compact ? 0.62f : 0.60f);

    // Sky
    m_batch.pushVGradRect(0.0f, 0.0f, w, horizon * 0.65f, m_bgWindow, 1.0f, m_alt, 0.16f);
    m_batch.pushVGradRect(0.0f, horizon * 0.65f, w, horizon * 0.35f, m_alt, 0.16f, m_sec, 0.32f);

    // Stars
    const int starCount = m_compact ? 18 : 46;
    const QColor white(255, 255, 255);
    for (int s = 0; s < starCount; ++s) {
        const float sx = std::fmod(static_cast<float>(s) * 73.13f, 1.0f) * w;
        const float sy = std::fmod(static_cast<float>(s) * 37.77f, 1.0f) * 0.82f * horizon;
        const float tw = 0.35f + 0.45f * (0.5f + 0.5f * std::sin(t * 1.6f + static_cast<float>(s) * 2.1f));
        m_batch.pushDisc(sx, sy, 1.1f, white, tw, 8);
    }

    // Sliced sun
    const float sunR = std::min(w, h) * (m_compact ? 0.20f : 0.23f);
    const float sunX = w * 0.5f;
    const float sunY = horizon - sunR * 0.35f;
    if (!m_compact) {
        m_batch.pushRadialGlow(sunX, sunY, sunR * 0.5f, sunR * 1.75f,
                               m_acc, 0.30f + beat * 0.16f, m_sec, 0.0f, 36);
    }
    constexpr int slices = 22;
    const float sliceH = (sunR * 2.0f) / static_cast<float>(slices);
    const QColor sunTop = m_acc.lighter(155);
    for (int i = 0; i < slices; ++i) {
        const float y0 = -sunR + static_cast<float>(i) * sliceH;
        const float yn = (y0 + sliceH * 0.5f) / sunR;
        if (yn > 0.08f) {
            const float v = (yn - 0.08f) * 10.0f;
            const float within = v - std::floor(v);
            if (within < 0.34f + yn * 0.28f) continue;
        }
        const float halfW = std::sqrt(std::max(0.0f, sunR * sunR - y0 * y0));
        const float mixT = std::clamp((yn + 1.0f) * 0.5f, 0.0f, 1.0f);
        m_batch.pushRectAA(sunX - halfW, sunY + y0, halfW * 2.0f, sliceH * 0.82f,
                           mixColor(sunTop, m_sec, mixT), 0.92f, 0.7f);
    }

    // Mountain silhouette (with feathered AA slopes)
    const int peaks = m_compact ? 5 : 9;
    const float stepW = w / static_cast<float>(peaks);
    for (int p = 0; p < peaks; ++p) {
        const float x0 = static_cast<float>(p) * stepW;
        const float ph = horizon - (static_cast<float>((p * 53 + 17) % 23) / 23.0f)
                         * h * (m_compact ? 0.10f : 0.13f) - h * 0.015f;
        m_batch.pushTriAA(x0, horizon, x0 + stepW * 0.5f, ph, x0 + stepW, horizon, m_bgWindow, 1.0f);
    }

    // Floor
    m_batch.pushVGradRect(0.0f, horizon, w, (h - horizon) * 0.35f, m_sec, 0.30f + beat * 0.12f, m_alt, 0.12f);
    m_batch.pushVGradRect(0.0f, horizon + (h - horizon) * 0.35f, w, (h - horizon) * 0.65f, m_alt, 0.12f, m_bgWindow, 1.0f);

    // Horizon glow line
    m_batch.pushHGradRect(0.0f, horizon - 1.0f, w * 0.5f, 2.0f, m_acc, 0.0f, m_hot, 0.85f);
    m_batch.pushHGradRect(w * 0.5f, horizon - 1.0f, w * 0.5f, 2.0f, m_hot, 0.85f, m_sec, 0.0f);

    // Scrolling perspective grid
    const int hLines = m_compact ? 7 : 12;
    const float flow = std::fmod(t * 0.32f, 1.0f);
    const float lw = m_compact ? 1.0f : 1.2f;
    for (int l = 0; l < hLines; ++l) {
        const float q = (static_cast<float>(l) + flow) / static_cast<float>(hLines);
        const float ly = horizon + (h - horizon) * q * q;
        m_batch.pushRect(0.0f, ly, w, lw, (l % 2 == 0) ? m_acc : m_sec, 0.10f + 0.50f * q);
    }
    const int vCount = m_compact ? 9 : 14;
    for (int vl = -vCount; vl <= vCount; ++vl) {
        const float bx = w * 0.5f + (static_cast<float>(vl) / static_cast<float>(vCount)) * w * 1.25f;
        const float a = 0.16f + 0.22f * (1.0f - static_cast<float>(std::abs(vl)) / static_cast<float>(vCount));
        m_batch.pushLine(w * 0.5f, horizon, bx, h, lw, m_acc, a);
    }

    // Audio-reactive pulse arc above the sun
    m_batch.pushArcStroke(sunX, sunY, sunR * (1.05f + beat * 0.12f), kPi, kTwoPi,
                          1.5f, m_hot, 0.25f + beat * 0.50f, 56);
}

// ============================================================================
// Mode 5: Orbital
// ============================================================================
void VisualizerItem::paintOrbital(float w, float h, float t, float beat) {
    const float cx = w * 0.5f;
    const float cy = h * 0.5f;
    const float minWH = std::min(w, h);
    const float R = minWH * 0.5f;

    m_batch.pushRadialGlow(cx, cy, 0.0f, R, m_acc, 0.20f + beat * 0.14f, m_sec, 0.0f, 36);

    // Starfield
    const int stars = m_compact ? 24 : 70;
    const QColor white(255, 255, 255);
    for (int s = 0; s < stars; ++s) {
        const float sa = static_cast<float>(s) * 2.399963f + t * 0.02f * static_cast<float>((s % 3) + 1);
        const float sr = R * (0.20f + std::fmod(static_cast<float>(s) * 0.6180339f, 1.0f) * 0.76f);
        const float sx = cx + std::cos(sa) * sr;
        const float sy = cy + std::sin(sa) * sr;
        const float tw = 0.25f + 0.6f * (0.5f + 0.5f * std::sin(t * 1.8f + static_cast<float>(s) * 1.7f));
        const float sz = (s % 4 == 0) ? 1.25f : 0.85f;
        m_batch.pushDisc(sx, sy, sz, (s % 3 == 0) ? m_sec : white, tw, 8);
    }

    // Tilted elliptical orbits + planets
    const int orbits = m_compact ? 2 : 3;
    for (int o = 0; o < orbits; ++o) {
        const float tilt = -0.42f + static_cast<float>(o) * 0.42f + std::sin(t * 0.2f + static_cast<float>(o)) * 0.05f;
        const float cosT = std::cos(tilt), sinT = std::sin(tilt);
        const float rx = R * (0.62f + static_cast<float>(o) * 0.16f);
        const float ry = rx * (0.34f + static_cast<float>(o) * 0.07f);
        const QColor &oCol = (o == 1) ? m_sec : m_acc;

        constexpr int segs = 64;
        float pxPrev = rx, pyPrev = 0.0f;
        for (int i = 1; i <= segs; ++i) {
            const float ang = kTwoPi * static_cast<float>(i) / static_cast<float>(segs);
            const float ex = std::cos(ang) * rx;
            const float ey = std::sin(ang) * ry;
            m_batch.pushLine(cx + pxPrev * cosT - pyPrev * sinT, cy + pxPrev * sinT + pyPrev * cosT,
                             cx + ex * cosT - ey * sinT, cy + ex * sinT + ey * cosT,
                             1.0f, oCol, 0.18f + 0.10f * static_cast<float>(o));
            pxPrev = ex;
            pyPrev = ey;
        }

        const float pa = t * (0.55f + static_cast<float>(o) * 0.2f) * ((o % 2 == 0) ? 1.0f : -1.0f)
                         + static_cast<float>(o) * 2.1f;
        const float plx = std::cos(pa) * rx;
        const float ply = std::sin(pa) * ry;
        const float wx = cx + plx * cosT - ply * sinT;
        const float wy = cy + plx * sinT + ply * cosT;
        const float pr = std::max(2.0f, minWH * (0.012f + static_cast<float>(o) * 0.003f));
        const QColor &pCol = (o == 1) ? m_sec : m_hot;
        m_batch.pushRadialGlow(wx, wy, pr * 0.6f, pr * 3.4f, pCol, 0.55f, pCol, 0.0f, 24);
        m_batch.pushDisc(wx, wy, pr, pCol, 0.95f, 20);
    }

    // Polar spectrum bars
    const int count = m_compact ? 40 : 72;
    const float baseR = R * 0.40f;
    const float maxLen = R * 0.34f;
    const float barW = m_compact ? 2.0f : std::max(2.0f, R * 0.022f);
    for (int i = 0; i < count; ++i) {
        const float u = static_cast<float>(i) / static_cast<float>(count);
        const float bi = std::abs(u - 0.5f) * 2.0f;
        const float v = specAt(bi * 31.0f, 32);
        const float ang = -kPi * 0.5f + u * kTwoPi - t * 0.14f;
        const float cosA = std::cos(ang), sinA = std::sin(ang);
        const float len = maxLen * (0.05f + v * 0.95f);
        m_batch.pushLine(cx + cosA * (baseR + R * 0.02f), cy + sinA * (baseR + R * 0.02f),
                         cx + cosA * (baseR + R * 0.02f + len), cy + sinA * (baseR + R * 0.02f + len),
                         barW, (u < 0.5f) ? m_acc : m_sec, 0.28f + 0.72f * v);
    }

    // Pulsing core + beat ripple
    const float coreR = R * (0.20f + beat * 0.04f);
    if (!m_compact) {
        m_batch.pushRadialGlow(cx, cy, coreR * 0.6f, coreR * 2.3f, m_acc, 0.32f + beat * 0.22f, m_acc, 0.0f, 28);
    }
    m_batch.pushRadialGlow(cx, cy, 0.0f, coreR, m_hot.lighter(120), 0.98f, m_acc, 0.0f, 28);

    const float ripple = std::fmod(t * 0.55f, 1.0f);
    m_batch.pushArcStroke(cx, cy, R * (0.22f + ripple * 0.55f), 0.0f, kTwoPi,
                          1.5f, m_hot, (1.0f - ripple) * (0.18f + beat * 0.50f), 72);
}

// ============================================================================
// Mode 6: Aurora Flow
// ============================================================================
void VisualizerItem::paintAurora(float w, float h, float t, float beat) {
    m_batch.pushVGradRect(0.0f, 0.0f, w, h * 0.55f, m_bgWindow, 1.0f, m_alt, 0.08f);
    m_batch.pushVGradRect(0.0f, h * 0.55f, w, h * 0.45f, m_alt, 0.08f, m_bgWindow, 1.0f);

    const int stars = m_compact ? 18 : 60;
    const QColor white(255, 255, 255);
    for (int s = 0; s < stars; ++s) {
        const float sx = std::fmod(static_cast<float>(s) * 91.7f, 1.0f) * w;
        const float sy = std::fmod(static_cast<float>(s) * 47.3f, 1.0f) * h * 0.7f;
        const float tw = 0.2f + 0.5f * (0.5f + 0.5f * std::sin(t * 1.4f + static_cast<float>(s) * 2.3f));
        m_batch.pushDisc(sx, sy, 0.9f, white, tw, 8);
    }

    const int curtains = m_compact ? 3 : 5;
    const int steps = m_compact ? 22 : 44;
    const QColor cols[5] = { m_acc, m_sec, m_alt, m_sec, m_acc };
    std::array<float, 45> topY {};
    std::array<float, 45> botY {};

    for (int c = 0; c < curtains; ++c) {
        const QColor &col = cols[c % 5];
        const float xShift = static_cast<float>(c) * 0.13f * w;
        const float drift = std::sin(t * 0.18f + static_cast<float>(c) * 1.7f) * w * 0.06f;
        const float baseTop = h * (0.16f + static_cast<float>(c) * 0.045f);
        const float height = h * (m_compact ? 0.55f : 0.50f);

        for (int k = 0; k <= steps; ++k) {
            const float u = static_cast<float>(k) / static_cast<float>(steps);
            const float v = specAt(std::abs(u * 2.0f - 1.0f) * 31.0f, 32);
            const float fold = std::sin(u * kPi * (2.2f + static_cast<float>(c) * 0.55f)
                                        + t * (0.45f + static_cast<float>(c) * 0.08f)
                                        + static_cast<float>(c) * 1.3f);
            const float ripple = std::sin(u * kPi * 5.0f - t * 0.8f + static_cast<float>(c));
            const float top = baseTop + fold * h * 0.085f + ripple * h * 0.018f
                              - v * h * 0.16f - beat * h * 0.025f
                              + std::sin((u * w + xShift + drift) * 0.011f + t * 0.25f) * h * 0.03f;
            const float bh = height * (0.55f + 0.45f * std::sin(u * kPi)) * (0.7f + 0.5f * v);
            topY[static_cast<size_t>(k)] = top;
            botY[static_cast<size_t>(k)] = top + bh;
        }

        const float peakA = 0.26f + 0.06f * static_cast<float>(c % 2);
        const float lineW = m_compact ? 1.0f : 1.8f;
        const float lineA = 0.22f + 0.10f * static_cast<float>(curtains - c);
        for (int k = 0; k < steps; ++k) {
            const float x0 = (static_cast<float>(k) / static_cast<float>(steps)) * w;
            const float x1 = (static_cast<float>(k + 1) / static_cast<float>(steps)) * w;
            const float ty0 = topY[static_cast<size_t>(k)], ty1 = topY[static_cast<size_t>(k + 1)];
            const float by0 = botY[static_cast<size_t>(k)], by1 = botY[static_cast<size_t>(k + 1)];
            const float my0 = ty0 + (by0 - ty0) * 0.18f;
            const float my1 = ty1 + (by1 - ty1) * 0.18f;

            m_batch.pushQuad(makeVertex(x0, ty0, col, 0.0f),
                             makeVertex(x1, ty1, col, 0.0f),
                             makeVertex(x1, my1, col, peakA),
                             makeVertex(x0, my0, col, peakA));
            m_batch.pushQuad(makeVertex(x0, my0, col, peakA),
                             makeVertex(x1, my1, col, peakA),
                             makeVertex(x1, by1, col, 0.0f),
                             makeVertex(x0, by0, col, 0.0f));
            m_batch.pushLine(x0, ty0, x1, ty1, lineW, col, lineA);
        }
    }

    m_batch.pushVGradRect(0.0f, h * 0.78f, w, h * 0.22f, m_acc, 0.0f, m_sec, 0.10f + beat * 0.06f);
}

// ============================================================================
// Mode 7: Pulse Grid
// ============================================================================
void VisualizerItem::paintPulseGrid(float w, float h, float t, float beat) {
    const float logicalW = (m_swScale > 0.01f) ? (w / m_swScale) : w;
    const float logicalH = (m_swScale > 0.01f) ? (h / m_swScale) : h;
    const int cols = m_compact ? 20 : std::clamp(static_cast<int>(std::lround(logicalW / 46.0f)), 12, 26);
    const int rows = m_compact ? 1 : std::clamp(static_cast<int>(std::lround(logicalH / 52.0f)), 6, 14);
    const float cellW = w / static_cast<float>(cols);
    const float cellH = h / static_cast<float>(rows);
    const float size = std::min(cellW, cellH);
    const float core = size * 0.78f;

    for (int r = 0; r < rows; ++r) {
        const float ny = (static_cast<float>(r) + 0.5f) / static_cast<float>(rows) - 0.5f;
        for (int c = 0; c < cols; ++c) {
            const float u = (cols > 1) ? static_cast<float>(c) / static_cast<float>(cols - 1) : 0.5f;
            const float bi = std::abs(u * 2.0f - 1.0f);
            const float v = specAt(bi * 31.0f, 32);
            const float nx = (static_cast<float>(c) + 0.5f) / static_cast<float>(cols) - 0.5f;
            const float dist = std::sqrt(nx * nx + ny * ny) * 2.0f;
            const float wave = 0.5f + 0.5f * std::sin(dist * 7.5f - t * 2.4f);
            const float cell = std::clamp(v * (0.50f + 0.50f * wave) + beat * 0.22f * wave, 0.02f, 1.0f);

            const float s = std::max(1.5f, core * (0.24f + 0.76f * cell));
            const float x = static_cast<float>(c) * cellW + (cellW - s) * 0.5f;
            const float y = static_cast<float>(r) * cellH + (cellH - s) * 0.5f;
            const QColor &col = (u < 0.5f) ? m_acc : m_sec;

            const float rad = std::min(s * 0.32f, 6.0f);
            if (cell > 0.35f) {
                const float bs = s * 1.45f;
                const float brad = std::min(bs * 0.36f, 9.0f);
                m_batch.pushRoundedRect(static_cast<float>(c) * cellW + (cellW - bs) * 0.5f,
                                        static_cast<float>(r) * cellH + (cellH - bs) * 0.5f,
                                        bs, bs, brad, col, 0.08f + 0.12f * cell, col, 0.08f + 0.12f * cell, 2);
            }
            m_batch.pushRoundedRect(x, y, s, s, rad, col, 0.14f + 0.84f * cell, col, 0.14f + 0.84f * cell, 3);
            if (cell > 0.72f) {
                const float hs = s * 0.36f;
                m_batch.pushRoundedRect(x + (s - hs) * 0.5f, y + (s - hs) * 0.5f,
                                        hs, hs, std::min(hs * 0.35f, 2.5f),
                                        m_hot, (cell - 0.72f) * 2.2f, m_hot, (cell - 0.72f) * 2.2f, 2);
            }
        }
    }
}

QSGNode *VisualizerItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) {
    const float w = static_cast<float>(width());
    const float h = static_cast<float>(height());
    m_batch.clear();

    const bool isSoftware = window() && window()->rendererInterface()
                            && window()->rendererInterface()->graphicsApi() == QSGRendererInterface::Software;
    // Software-only: render full-stage visualizers at 0.5x (4x fewer CPU pixels)
    // and let QSGImageNode bilinear-upscale smoothly. Keep compact & GPU paths 1:1.
    m_swScale = (isSoftware && !m_compact) ? 0.5f : 1.0f;
    const float dw = w * m_swScale;
    const float dh = h * m_swScale;

    if (dw >= 2.0f && dh >= 2.0f) {
        if (m_analyzer && m_playing) {
            m_analyzer->copySnapshot(m_bands, m_beat);
        } else {
            m_beat = 0.0f;
        }
        const float beat = m_playing ? std::clamp(m_beat, 0.0f, 1.0f) : 0.0f;
        const float t = static_cast<float>(m_phase);

        if (m_drawBackground) {
            m_batch.pushVGradRect(0.0f, 0.0f, dw, dh * 0.6f, m_bgWindow, 1.0f, m_bgSurface, 1.0f);
            m_batch.pushVGradRect(0.0f, dh * 0.6f, dw, dh * 0.4f, m_bgSurface, 1.0f, m_bgWindow, 1.0f);
            m_batch.pushRadialGlow(dw * 0.5f, dh * 1.05f, 0.0f, std::max(dw, dh) * 0.75f,
                                   m_acc, 0.16f + beat * 0.08f, m_acc, 0.0f, isSoftware ? 24 : 36);
        }

        switch (m_mode) {
        case 0: paintNeonBars(dw, dh, beat); break;
        case 1: paintWaveRibbon(dw, dh, t, beat); break;
        case 2: paintSolarRing(dw, dh, t, beat); break;
        case 3: paintStarburst(dw, dh, t, beat); break;
        case 4: paintSynthwave(dw, dh, t, beat); break;
        case 5: paintOrbital(dw, dh, t, beat); break;
        case 6: paintAurora(dw, dh, t, beat); break;
        case 7: paintPulseGrid(dw, dh, t, beat); break;
        default: paintNeonBars(dw, dh, beat); break;
        }

        if (m_drawBackground) {
            m_batch.pushVGradRect(0.0f, 0.0f, dw, dh * 0.25f, m_bgWindow, 0.35f, m_bgWindow, 0.0f);
            m_batch.pushVGradRect(0.0f, dh * 0.80f, dw, dh * 0.20f, m_bgWindow, 0.0f, m_bgWindow, 0.45f);
        }
    }

    return m_batch.uploadAutoTo(oldNode, window(), dw, dh, w, h, m_swBuffer);
}
