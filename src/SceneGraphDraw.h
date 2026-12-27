#pragma once

#include <QColor>
#include <QImage>
#include <QQuickWindow>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGImageNode>
#include <QSGNode>
#include <QSGTexture>
#include <QSGVertexColorMaterial>
#include <QSGRendererInterface>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// Shared lightweight vertex-batch builder for pure GPU QSGVertexColorMaterial
// rendering with analytic ~1px alpha-feather anti-aliasing and true rounded
// corners/caps (zero QImage backing stores, zero MSAA overhead, zero per-frame
// allocations after warmup).
namespace sgdraw {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 2.0f * kPi;
constexpr float kHalfPi = 0.5f * kPi;
constexpr float kAaWidth = 1.0f;

inline QSGGeometry::ColoredPoint2D makeVertex(float x, float y, const QColor &c, float alpha) {
    const float a = std::clamp(alpha * static_cast<float>(c.alphaF()), 0.0f, 1.0f);
    QSGGeometry::ColoredPoint2D v;
    v.x = x;
    v.y = y;
    // QSGVertexColorMaterial expects premultiplied RGBA.
    v.r = static_cast<unsigned char>(std::lround(static_cast<float>(c.redF()) * a * 255.0f));
    v.g = static_cast<unsigned char>(std::lround(static_cast<float>(c.greenF()) * a * 255.0f));
    v.b = static_cast<unsigned char>(std::lround(static_cast<float>(c.blueF()) * a * 255.0f));
    v.a = static_cast<unsigned char>(std::lround(a * 255.0f));
    return v;
}

inline QColor mixColor(const QColor &a, const QColor &b, float t) {
    t = std::clamp(t, 0.0f, 1.0f);
    return QColor::fromRgbF(
        a.redF() + (b.redF() - a.redF()) * t,
        a.greenF() + (b.greenF() - a.greenF()) * t,
        a.blueF() + (b.blueF() - a.blueF()) * t,
        a.alphaF() + (b.alphaF() - a.alphaF()) * t);
}

class VertexBatch {
public:
    void reserve(size_t vertices) { m_verts.reserve(vertices); }
    void clear() { m_verts.clear(); }
    bool empty() const { return m_verts.empty(); }
    size_t size() const { return m_verts.size(); }

    void uploadTo(QSGGeometry *geom) const {
        const int count = static_cast<int>(m_verts.size());
        if (geom->vertexCount() != count) geom->allocate(count);
        if (count > 0) {
            std::memcpy(geom->vertexDataAsColoredPoint2D(), m_verts.data(),
                        static_cast<size_t>(count) * sizeof(QSGGeometry::ColoredPoint2D));
        }
    }

    // Uploads into one or more reusable child QSGGeometryNodes, each strictly
    // below Qt Quick's 65,535-vertex batch renderer index limit (UINT16_MAX).
    // Uses StreamPattern + rounded-up capacity buckets so fluctuating vertex
    // counts never trigger per-frame D3D11 buffer reallocations.
    QSGNode *uploadChunkedTo(QSGNode *oldRoot) const {
        constexpr size_t kMaxVertsPerNode = 54000; // divisible by 3 (18,000 tris)
        constexpr size_t kAllocQuantum = 3072;     // divisible by 3 (1,024 tris)
        QSGNode *root = oldRoot ? oldRoot : new QSGNode;

        const size_t total = m_verts.size();
        const size_t chunkCount = (total == 0) ? 0 : ((total + kMaxVertsPerNode - 1) / kMaxVertsPerNode);

        // Remove any excess child nodes from previous larger frames.
        while (static_cast<size_t>(root->childCount()) > chunkCount) {
            QSGNode *last = root->lastChild();
            root->removeChildNode(last);
            delete last;
        }

        // Reuse/create child nodes and upload each chunk.
        QSGNode *child = root->firstChild();
        for (size_t c = 0; c < chunkCount; ++c) {
            QSGGeometryNode *gnode = nullptr;
            if (child) {
                gnode = static_cast<QSGGeometryNode *>(child);
                child = child->nextSibling();
            } else {
                gnode = new QSGGeometryNode;
                auto *geom = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
                geom->setDrawingMode(QSGGeometry::DrawTriangles);
                geom->setVertexDataPattern(QSGGeometry::StreamPattern);
                gnode->setGeometry(geom);
                gnode->setFlag(QSGNode::OwnsGeometry);
                gnode->setMaterial(new QSGVertexColorMaterial);
                gnode->setFlag(QSGNode::OwnsMaterial);
                root->appendChildNode(gnode);
            }

            const size_t offset = c * kMaxVertsPerNode;
            const size_t activeCount = std::min(kMaxVertsPerNode, total - offset);
            const size_t bucketCap = std::min(
                kMaxVertsPerNode,
                ((activeCount + kAllocQuantum - 1) / kAllocQuantum) * kAllocQuantum);

            QSGGeometry *geom = gnode->geometry();
            const size_t curCap = static_cast<size_t>(geom->vertexCount());
            // Only grow, or shrink when vastly oversized (> 2x active + 2 buckets).
            if (curCap < activeCount || curCap > bucketCap * 2 + kAllocQuantum * 2) {
                geom->allocate(static_cast<int>(bucketCap));
            }
            const size_t finalCap = static_cast<size_t>(geom->vertexCount());
            auto *dst = geom->vertexDataAsColoredPoint2D();
            std::memcpy(dst, m_verts.data() + offset,
                        activeCount * sizeof(QSGGeometry::ColoredPoint2D));
            if (finalCap > activeCount) {
                // Degenerate zero-area transparent triangles in unused tail slots.
                std::memset(dst + activeCount, 0,
                            (finalCap - activeCount) * sizeof(QSGGeometry::ColoredPoint2D));
            }
            gnode->markDirty(QSGNode::DirtyGeometry);
        }

        return root;
    }

    // Software-backend fallback: rasterizes the exact same premultiplied vertex-
    // colored triangles onto a reusable QImage and presents via QSGImageNode,
    // because QSGSoftwareRenderer does not implement QSGVertexColorMaterial.
    // srcW/srcH may be smaller than destW/destH (e.g. 0.5x) for fast CPU scaling.
    QSGNode *uploadSoftwareTo(QSGNode *oldNode, QQuickWindow *window,
                              float srcW, float srcH, float destW, float destH,
                              QImage &scratch) const {
        if (!window || srcW < 2.0f || srcH < 2.0f || destW < 2.0f || destH < 2.0f
            || m_verts.size() < 3) {
            delete oldNode;
            return nullptr;
        }

        const int iw = std::max(1, static_cast<int>(std::ceil(srcW)));
        const int ih = std::max(1, static_cast<int>(std::ceil(srcH)));
        if (scratch.size() != QSize(iw, ih) || scratch.format() != QImage::Format_ARGB32_Premultiplied) {
            scratch = QImage(iw, ih, QImage::Format_ARGB32_Premultiplied);
        }
        scratch.fill(0);

        const int stride = scratch.bytesPerLine() / 4;
        auto *pixels = reinterpret_cast<uint32_t *>(scratch.bits());

        // Exact integer division by 255 for x in [0, 65025] (no idiv instruction).
        auto div255 = [](uint32_t x) -> uint32_t {
            const uint32_t t = x + 128u;
            return (t + (t >> 8)) >> 8;
        };

        for (size_t i = 0; i + 2 < m_verts.size(); i += 3) {
            QSGGeometry::ColoredPoint2D v0 = m_verts[i];
            QSGGeometry::ColoredPoint2D v1 = m_verts[i + 1];
            QSGGeometry::ColoredPoint2D v2 = m_verts[i + 2];

            if ((v0.a | v1.a | v2.a) == 0) continue;

            // Snap vertices to 1/16th-pixel fixed point (int64_t) so shared edges
            // between adjacent triangles match bit-for-bit with zero float drift
            // (eliminates flickering 1 px seam cracks in radial glows and fans).
            auto snap = [](float v) -> int64_t {
                return static_cast<int64_t>(std::llround(std::clamp(v, -8192.0f, 8192.0f) * 16.0f));
            };
            int64_t x0 = snap(v0.x), y0 = snap(v0.y);
            int64_t x1 = snap(v1.x), y1 = snap(v1.y);
            int64_t x2 = snap(v2.x), y2 = snap(v2.y);

            int64_t area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
            if (area == 0) continue;
            if (area < 0) {
                std::swap(v1, v2);
                std::swap(x1, x2);
                std::swap(y1, y2);
                area = -area;
            }
            const float invArea = 1.0f / static_cast<float>(area);

            const int minX = std::max(0, static_cast<int>((std::min({ x0, x1, x2 }) - 1) >> 4));
            const int maxX = std::min(iw - 1, static_cast<int>((std::max({ x0, x1, x2 }) + 15) >> 4));
            const int minY = std::max(0, static_cast<int>((std::min({ y0, y1, y2 }) - 1) >> 4));
            const int maxY = std::min(ih - 1, static_cast<int>((std::max({ y0, y1, y2 }) + 15) >> 4));
            if (minX > maxX || minY > maxY) continue;

            // Fast path: uniform-color triangle (common for bars, discs, rects).
            const bool flat = (v0.r == v1.r && v1.r == v2.r)
                           && (v0.g == v1.g && v1.g == v2.g)
                           && (v0.b == v1.b && v1.b == v2.b)
                           && (v0.a == v1.a && v1.a == v2.a);
            const uint32_t flatPacked = (uint32_t(v0.a) << 24) | (uint32_t(v0.r) << 16)
                                      | (uint32_t(v0.g) << 8) | uint32_t(v0.b);

            const int64_t stepX0 = (y1 - y2) * 16, stepY0 = (x2 - x1) * 16;
            const int64_t stepX1 = (y2 - y0) * 16, stepY1 = (x0 - x2) * 16;
            const int64_t stepX2 = (y0 - y1) * 16, stepY2 = (x1 - x0) * 16;

            // Exact top-left fill rule via -1 bias on non-top-left edges.
            const int64_t bias0 = ((stepX0 > 0) || (stepX0 == 0 && stepY0 < 0)) ? 0 : -1;
            const int64_t bias1 = ((stepX1 > 0) || (stepX1 == 0 && stepY1 < 0)) ? 0 : -1;
            const int64_t bias2 = ((stepX2 > 0) || (stepX2 == 0 && stepY2 < 0)) ? 0 : -1;

            const int64_t pxStart = static_cast<int64_t>(minX) * 16 + 8;
            const int64_t pyStart = static_cast<int64_t>(minY) * 16 + 8;

            int64_t e0Row = (x1 - pxStart) * (y2 - pyStart) - (x2 - pxStart) * (y1 - pyStart);
            int64_t e1Row = (x2 - pxStart) * (y0 - pyStart) - (x0 - pxStart) * (y2 - pyStart);
            int64_t e2Row = (x0 - pxStart) * (y1 - pyStart) - (x1 - pxStart) * (y0 - pyStart);

            if (flat) {
                const uint32_t sa = v0.a;
                const uint32_t sr = v0.r, sg = v0.g, sb = v0.b;
                const uint32_t invA = 255u - sa;
                for (int y = minY; y <= maxY; ++y) {
                    uint32_t *row = pixels + y * stride;
                    int64_t e0 = e0Row, e1 = e1Row, e2 = e2Row;
                    bool entered = false;
                    for (int x = minX; x <= maxX; ++x) {
                        if (((e0 + bias0) | (e1 + bias1) | (e2 + bias2)) >= 0) {
                            entered = true;
                            if (sa == 255u) {
                                row[x] = flatPacked;
                            } else {
                                const uint32_t dst = row[x];
                                if (dst == 0u) {
                                    row[x] = flatPacked;
                                } else {
                                    const uint32_t oa = std::min(255u, sa + div255(((dst >> 24) & 0xFFu) * invA));
                                    const uint32_t or_ = std::min(255u, sr + div255(((dst >> 16) & 0xFFu) * invA));
                                    const uint32_t og = std::min(255u, sg + div255(((dst >> 8) & 0xFFu) * invA));
                                    const uint32_t ob = std::min(255u, sb + div255((dst & 0xFFu) * invA));
                                    row[x] = (oa << 24) | (or_ << 16) | (og << 8) | ob;
                                }
                            }
                        } else if (entered) {
                            break; // Convex triangle: exited right edge.
                        }
                        e0 += stepX0;
                        e1 += stepX1;
                        e2 += stepX2;
                    }
                    e0Row += stepY0;
                    e1Row += stepY1;
                    e2Row += stepY2;
                }
            } else {
                for (int y = minY; y <= maxY; ++y) {
                    uint32_t *row = pixels + y * stride;
                    int64_t e0 = e0Row, e1 = e1Row, e2 = e2Row;
                    bool entered = false;
                    for (int x = minX; x <= maxX; ++x) {
                        if (((e0 + bias0) | (e1 + bias1) | (e2 + bias2)) >= 0) {
                            entered = true;
                            const float b0 = static_cast<float>(e0) * invArea;
                            const float b1 = static_cast<float>(e1) * invArea;
                            const float b2 = 1.0f - b0 - b1;
                            const uint32_t sa = static_cast<uint32_t>(std::clamp(static_cast<int>(b0 * v0.a + b1 * v1.a + b2 * v2.a + 0.5f), 0, 255));
                            if (sa != 0u) {
                                const uint32_t sr = static_cast<uint32_t>(std::clamp(static_cast<int>(b0 * v0.r + b1 * v1.r + b2 * v2.r + 0.5f), 0, 255));
                                const uint32_t sg = static_cast<uint32_t>(std::clamp(static_cast<int>(b0 * v0.g + b1 * v1.g + b2 * v2.g + 0.5f), 0, 255));
                                const uint32_t sb = static_cast<uint32_t>(std::clamp(static_cast<int>(b0 * v0.b + b1 * v1.b + b2 * v2.b + 0.5f), 0, 255));
                                const uint32_t srcPacked = (sa << 24) | (sr << 16) | (sg << 8) | sb;
                                const uint32_t dst = row[x];
                                if (sa == 255u || dst == 0u) {
                                    row[x] = srcPacked;
                                } else {
                                    const uint32_t invA = 255u - sa;
                                    const uint32_t oa = std::min(255u, sa + div255(((dst >> 24) & 0xFFu) * invA));
                                    const uint32_t or_ = std::min(255u, sr + div255(((dst >> 16) & 0xFFu) * invA));
                                    const uint32_t og = std::min(255u, sg + div255(((dst >> 8) & 0xFFu) * invA));
                                    const uint32_t ob = std::min(255u, sb + div255((dst & 0xFFu) * invA));
                                    row[x] = (oa << 24) | (or_ << 16) | (og << 8) | ob;
                                }
                            }
                        } else if (entered) {
                            break; // Convex triangle: exited right edge.
                        }
                        e0 += stepX0;
                        e1 += stepX1;
                        e2 += stepX2;
                    }
                    e0Row += stepY0;
                    e1Row += stepY1;
                    e2Row += stepY2;
                }
            }
        }

        const bool scaled = (std::fabs(srcW - destW) > 0.5f || std::fabs(srcH - destH) > 0.5f);
        auto *node = oldNode ? static_cast<QSGImageNode *>(oldNode) : window->createImageNode();
        node->setOwnsTexture(true);
        node->setFiltering(scaled ? QSGTexture::Linear : QSGTexture::Nearest);
        node->setRect(0.0, 0.0, destW, destH);
        node->setTexture(window->createTextureFromImage(scratch));
        node->markDirty(QSGNode::DirtyMaterial);
        return node;
    }

    QSGNode *uploadAutoTo(QSGNode *oldNode, QQuickWindow *window,
                          float w, float h, QImage &swScratch) const {
        return uploadAutoTo(oldNode, window, w, h, w, h, swScratch);
    }

    QSGNode *uploadAutoTo(QSGNode *oldNode, QQuickWindow *window,
                          float srcW, float srcH, float destW, float destH,
                          QImage &swScratch) const {
        if (window && window->rendererInterface()
            && window->rendererInterface()->graphicsApi() == QSGRendererInterface::Software) {
            return uploadSoftwareTo(oldNode, window, srcW, srcH, destW, destH, swScratch);
        }
        return uploadChunkedTo(oldNode);
    }

    void pushTri(const QSGGeometry::ColoredPoint2D &a,
                 const QSGGeometry::ColoredPoint2D &b,
                 const QSGGeometry::ColoredPoint2D &c) {
        m_verts.push_back(a);
        m_verts.push_back(b);
        m_verts.push_back(c);
    }

    void pushQuad(const QSGGeometry::ColoredPoint2D &tl,
                  const QSGGeometry::ColoredPoint2D &tr,
                  const QSGGeometry::ColoredPoint2D &br,
                  const QSGGeometry::ColoredPoint2D &bl) {
        pushTri(tl, tr, br);
        pushTri(tl, br, bl);
    }

    void pushRect(float x, float y, float w, float h, const QColor &c, float alpha) {
        if (w <= 0.0f || h <= 0.0f || alpha <= 0.001f) return;
        const auto tl = makeVertex(x, y, c, alpha);
        const auto tr = makeVertex(x + w, y, c, alpha);
        const auto br = makeVertex(x + w, y + h, c, alpha);
        const auto bl = makeVertex(x, y + h, c, alpha);
        pushQuad(tl, tr, br, bl);
    }

    // Softly feathered horizontal rectangle (for sharp horizontal slices/glows).
    void pushRectAA(float x, float y, float w, float h, const QColor &c, float alpha, float aa = 0.7f) {
        if (w <= 0.0f || h <= 0.0f || alpha <= 0.001f) return;
        const float f = std::min(aa, std::min(w, h) * 0.45f);
        const float ix = x + f, iy = y + f;
        const float iw = w - f * 2.0f, ih = h - f * 2.0f;
        pushRect(ix, iy, iw, ih, c, alpha);
        // 4 feathered edges
        pushQuad(makeVertex(x, y, c, 0.0f), makeVertex(x + w, y, c, 0.0f),
                 makeVertex(ix + iw, iy, c, alpha), makeVertex(ix, iy, c, alpha));
        pushQuad(makeVertex(ix, iy + ih, c, alpha), makeVertex(ix + iw, iy + ih, c, alpha),
                 makeVertex(x + w, y + h, c, 0.0f), makeVertex(x, y + h, c, 0.0f));
        pushQuad(makeVertex(x, y, c, 0.0f), makeVertex(ix, iy, c, alpha),
                 makeVertex(ix, iy + ih, c, alpha), makeVertex(x, y + h, c, 0.0f));
        pushQuad(makeVertex(ix + iw, iy, c, alpha), makeVertex(x + w, y, c, 0.0f),
                 makeVertex(x + w, y + h, c, 0.0f), makeVertex(ix + iw, iy + ih, c, alpha));
    }

    void pushVGradRect(float x, float y, float w, float h,
                       const QColor &topCol, float topA,
                       const QColor &botCol, float botA) {
        if (w <= 0.0f || h <= 0.0f) return;
        const auto tl = makeVertex(x, y, topCol, topA);
        const auto tr = makeVertex(x + w, y, topCol, topA);
        const auto br = makeVertex(x + w, y + h, botCol, botA);
        const auto bl = makeVertex(x, y + h, botCol, botA);
        pushQuad(tl, tr, br, bl);
    }

    void pushHGradRect(float x, float y, float w, float h,
                       const QColor &leftCol, float leftA,
                       const QColor &rightCol, float rightA) {
        if (w <= 0.0f || h <= 0.0f) return;
        const auto tl = makeVertex(x, y, leftCol, leftA);
        const auto tr = makeVertex(x + w, y, rightCol, rightA);
        const auto br = makeVertex(x + w, y + h, rightCol, rightA);
        const auto bl = makeVertex(x, y + h, leftCol, leftA);
        pushQuad(tl, tr, br, bl);
    }

    // Analytic anti-aliased line segment with optional rounded end caps.
    void pushLine(float x0, float y0, float x1, float y1, float width,
                  const QColor &c0, float a0, const QColor &c1, float a1,
                  bool roundCap = true) {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.001f || width <= 0.0f) return;

        const float ux = dx / len;
        const float uy = dy / len;
        const float px = -uy;
        const float py = ux;

        // Sub-pixel strokes smoothly attenuate alpha while preserving AA width.
        float coreHalf = std::max(0.0f, (width - kAaWidth) * 0.5f);
        float outerHalf = coreHalf + kAaWidth;
        float effA0 = a0, effA1 = a1;
        if (width < kAaWidth) {
            const float scale = width / kAaWidth;
            effA0 *= scale;
            effA1 *= scale;
            coreHalf = 0.0f;
            outerHalf = kAaWidth * 0.75f;
        }

        if (coreHalf > 0.01f) {
            pushQuad(makeVertex(x0 + px * coreHalf, y0 + py * coreHalf, c0, effA0),
                     makeVertex(x1 + px * coreHalf, y1 + py * coreHalf, c1, effA1),
                     makeVertex(x1 - px * coreHalf, y1 - py * coreHalf, c1, effA1),
                     makeVertex(x0 - px * coreHalf, y0 - py * coreHalf, c0, effA0));
        }

        // Left & right feathered AA fringes
        pushQuad(makeVertex(x0 + px * outerHalf, y0 + py * outerHalf, c0, 0.0f),
                 makeVertex(x1 + px * outerHalf, y1 + py * outerHalf, c1, 0.0f),
                 makeVertex(x1 + px * coreHalf, y1 + py * coreHalf, c1, effA1),
                 makeVertex(x0 + px * coreHalf, y0 + py * coreHalf, c0, effA0));
        pushQuad(makeVertex(x0 - px * coreHalf, y0 - py * coreHalf, c0, effA0),
                 makeVertex(x1 - px * coreHalf, y1 - py * coreHalf, c1, effA1),
                 makeVertex(x1 - px * outerHalf, y1 - py * outerHalf, c1, 0.0f),
                 makeVertex(x0 - px * outerHalf, y0 - py * outerHalf, c0, 0.0f));

        // Feathered semicircular endcaps so lines never have harsh square ends.
        if (roundCap && width >= 1.2f) {
            const int capSegs = (width >= 4.0f) ? 6 : 4;
            const auto pushCap = [&](float cx, float cy, float dirX, float dirY,
                                     const QColor &cc, float aa) {
                const auto center = makeVertex(cx, cy, cc, aa);
                float pAng = -kHalfPi;
                for (int i = 1; i <= capSegs; ++i) {
                    const float cAng = -kHalfPi + kPi * static_cast<float>(i) / static_cast<float>(capSegs);
                    const float pLx = std::cos(pAng), pLy = std::sin(pAng);
                    const float cLx = std::cos(cAng), cLy = std::sin(cAng);
                    const float wx0 = dirX * pLx + px * pLy;
                    const float wy0 = dirY * pLx + py * pLy;
                    const float wx1 = dirX * cLx + px * cLy;
                    const float wy1 = dirY * cLx + py * cLy;
                    if (coreHalf > 0.01f) {
                        pushTri(center,
                                makeVertex(cx + wx0 * coreHalf, cy + wy0 * coreHalf, cc, aa),
                                makeVertex(cx + wx1 * coreHalf, cy + wy1 * coreHalf, cc, aa));
                    }
                    pushQuad(makeVertex(cx + wx0 * coreHalf, cy + wy0 * coreHalf, cc, aa),
                             makeVertex(cx + wx1 * coreHalf, cy + wy1 * coreHalf, cc, aa),
                             makeVertex(cx + wx1 * outerHalf, cy + wy1 * outerHalf, cc, 0.0f),
                             makeVertex(cx + wx0 * outerHalf, cy + wy0 * outerHalf, cc, 0.0f));
                    pAng = cAng;
                }
            };
            pushCap(x0, y0, -ux, -uy, c0, effA0);
            pushCap(x1, y1, ux, uy, c1, effA1);
        }
    }

    void pushLine(float x0, float y0, float x1, float y1, float width,
                  const QColor &c, float alpha, bool roundCap = true) {
        pushLine(x0, y0, x1, y1, width, c, alpha, c, alpha, roundCap);
    }

    // Feathered triangle/edge anti-aliasing (e.g., mountain silhouettes).
    void pushTriAA(float x0, float y0, float x1, float y1, float x2, float y2,
                   const QColor &c, float alpha) {
        pushTri(makeVertex(x0, y0, c, alpha),
                makeVertex(x1, y1, c, alpha),
                makeVertex(x2, y2, c, alpha));
        pushLine(x0, y0, x1, y1, 1.2f, c, alpha * 0.85f, false);
        pushLine(x1, y1, x2, y2, 1.2f, c, alpha * 0.85f, false);
    }

    // Smooth anti-aliased disc with 1.1px outer alpha-fade rim.
    void pushDisc(float cx, float cy, float r, const QColor &c, float alpha, int segments = 24) {
        if (r <= 0.0f || alpha <= 0.001f || segments < 8) return;
        const float aaHalf = 0.6f;
        const float innerR = std::max(0.0f, r - aaHalf);
        const float outerR = r + aaHalf;
        const auto center = makeVertex(cx, cy, c, alpha);
        float pCos = 1.0f, pSin = 0.0f;
        for (int i = 1; i <= segments; ++i) {
            const float ang = kTwoPi * static_cast<float>(i) / static_cast<float>(segments);
            const float cc = (i == segments) ? 1.0f : std::cos(ang);
            const float cs = (i == segments) ? 0.0f : std::sin(ang);
            if (innerR > 0.05f) {
                pushTri(center,
                        makeVertex(cx + pCos * innerR, cy + pSin * innerR, c, alpha),
                        makeVertex(cx + cc * innerR, cy + cs * innerR, c, alpha));
            }
            pushQuad(makeVertex(cx + pCos * innerR, cy + pSin * innerR, c, alpha),
                     makeVertex(cx + cc * innerR, cy + cs * innerR, c, alpha),
                     makeVertex(cx + cc * outerR, cy + cs * outerR, c, 0.0f),
                     makeVertex(cx + pCos * outerR, cy + pSin * outerR, c, 0.0f));
            pCos = cc;
            pSin = cs;
        }
    }

    void pushRadialGlow(float cx, float cy, float innerR, float outerR,
                        const QColor &innerCol, float innerA,
                        const QColor &outerCol, float outerA, int segments = 36) {
        if (outerR <= innerR || segments < 8) return;
        if (innerR <= 0.5f) {
            const auto center = makeVertex(cx, cy, innerCol, innerA);
            float prevX = cx + outerR;
            float prevY = cy;
            for (int i = 1; i <= segments; ++i) {
                const float ang = kTwoPi * static_cast<float>(i) / static_cast<float>(segments);
                const float curX = (i == segments) ? (cx + outerR) : (cx + std::cos(ang) * outerR);
                const float curY = (i == segments) ? cy : (cy + std::sin(ang) * outerR);
                pushTri(center, makeVertex(prevX, prevY, outerCol, outerA),
                        makeVertex(curX, curY, outerCol, outerA));
                prevX = curX;
                prevY = curY;
            }
            return;
        }
        float prevCos = 1.0f, prevSin = 0.0f;
        for (int i = 1; i <= segments; ++i) {
            const float ang = kTwoPi * static_cast<float>(i) / static_cast<float>(segments);
            const float c = (i == segments) ? 1.0f : std::cos(ang);
            const float s = (i == segments) ? 0.0f : std::sin(ang);
            pushQuad(makeVertex(cx + prevCos * innerR, cy + prevSin * innerR, innerCol, innerA),
                     makeVertex(cx + c * innerR, cy + s * innerR, innerCol, innerA),
                     makeVertex(cx + c * outerR, cy + s * outerR, outerCol, outerA),
                     makeVertex(cx + prevCos * outerR, cy + prevSin * outerR, outerCol, outerA));
            prevCos = c;
            prevSin = s;
        }
    }

    // Smooth 3-band feathered arc/ring stroke (zero stair-stepping on curves).
    void pushArcStroke(float cx, float cy, float r, float startAng, float endAng,
                       float width, const QColor &c, float alpha, int segments = 48) {
        if (r <= 0.0f || width <= 0.0f || alpha <= 0.001f || segments < 1) return;
        const float coreHalf = std::max(0.0f, (width - kAaWidth) * 0.5f);
        const float outerHalf = coreHalf + kAaWidth;
        const float effA = (width < kAaWidth) ? (alpha * width / kAaWidth) : alpha;
        const float rOuter = r + outerHalf;
        const float rMidOut = r + coreHalf;
        const float rMidIn = std::max(0.0f, r - coreHalf);
        const float rInner = std::max(0.0f, r - outerHalf);

        float pc = std::cos(startAng), ps = std::sin(startAng);
        for (int i = 1; i <= segments; ++i) {
            const float ang = startAng + (endAng - startAng) * static_cast<float>(i) / static_cast<float>(segments);
            const float cc = std::cos(ang), cs = std::sin(ang);
            // Outer AA fringe
            pushQuad(makeVertex(cx + pc * rMidOut, cy + ps * rMidOut, c, effA),
                     makeVertex(cx + cc * rMidOut, cy + cs * rMidOut, c, effA),
                     makeVertex(cx + cc * rOuter, cy + cs * rOuter, c, 0.0f),
                     makeVertex(cx + pc * rOuter, cy + ps * rOuter, c, 0.0f));
            // Solid core
            if (coreHalf > 0.01f) {
                pushQuad(makeVertex(cx + pc * rMidIn, cy + ps * rMidIn, c, effA),
                         makeVertex(cx + cc * rMidIn, cy + cs * rMidIn, c, effA),
                         makeVertex(cx + cc * rMidOut, cy + cs * rMidOut, c, effA),
                         makeVertex(cx + pc * rMidOut, cy + ps * rMidOut, c, effA));
            }
            // Inner AA fringe
            pushQuad(makeVertex(cx + pc * rInner, cy + ps * rInner, c, 0.0f),
                     makeVertex(cx + cc * rInner, cy + cs * rInner, c, 0.0f),
                     makeVertex(cx + cc * rMidIn, cy + cs * rMidIn, c, effA),
                     makeVertex(cx + pc * rMidIn, cy + ps * rMidIn, c, effA));
            pc = cc;
            ps = cs;
        }
    }

    // True rounded rectangle with smooth curved corners and a ~1px analytic
    // alpha-feathered AA skirt around the full perimeter.
    void pushRoundedRect(float x, float y, float w, float h, float radius,
                         const QColor &topCol, float topA,
                         const QColor &botCol, float botA,
                         int cornerSegs = 6) {
        if (w <= 0.0f || h <= 0.0f || (topA <= 0.001f && botA <= 0.001f)) return;
        const float r = std::clamp(radius, 0.0f, std::min(w, h) * 0.5f);
        if (r < 0.6f) {
            // Sharp rect with gentle vertical/horizontal AA edges.
            const float f = std::min(0.6f, std::min(w, h) * 0.4f);
            pushVGradRect(x + f, y + f, w - f * 2.0f, h - f * 2.0f, topCol, topA, botCol, botA);
            pushQuad(makeVertex(x, y, topCol, 0.0f), makeVertex(x + w, y, topCol, 0.0f),
                     makeVertex(x + w - f, y + f, topCol, topA), makeVertex(x + f, y + f, topCol, topA));
            pushQuad(makeVertex(x + f, y + h - f, botCol, botA), makeVertex(x + w - f, y + h - f, botCol, botA),
                     makeVertex(x + w, y + h, botCol, 0.0f), makeVertex(x, y + h, botCol, 0.0f));
            pushQuad(makeVertex(x, y, topCol, 0.0f), makeVertex(x + f, y + f, topCol, topA),
                     makeVertex(x + f, y + h - f, botCol, botA), makeVertex(x, y + h, botCol, 0.0f));
            pushQuad(makeVertex(x + w - f, y + f, topCol, topA), makeVertex(x + w, y, topCol, 0.0f),
                     makeVertex(x + w, y + h, botCol, 0.0f), makeVertex(x + w - f, y + h - f, botCol, botA));
            return;
        }

        const float cx = x + w * 0.5f;
        const float cy = y + h * 0.5f;
        const float tMid = (cy - y) / h;
        const QColor midCol = mixColor(topCol, botCol, tMid);
        const float midA = topA + (botA - topA) * tMid;
        const auto centerV = makeVertex(cx, cy, midCol, midA);

        const float aa = 0.7f;
        const int segs = std::max(3, cornerSegs);
        const float cornerCenters[4][2] = {
            { x + w - r, y + r },       // top-right
            { x + w - r, y + h - r },   // bottom-right
            { x + r,     y + h - r },   // bottom-left
            { x + r,     y + r }        // top-left
        };
        const float startAngles[4] = { -kHalfPi, 0.0f, kHalfPi, kPi };

        auto sampleColor = [&](float py, QColor &oc, float &oa) {
            const float u = std::clamp((py - y) / h, 0.0f, 1.0f);
            oc = mixColor(topCol, botCol, u);
            oa = topA + (botA - topA) * u;
        };

        const float innerR = std::max(0.0f, r - aa * 0.45f);
        const float outerR = r + aa * 0.55f;

        bool hasPrev = false;
        float prevInX = 0.0f, prevInY = 0.0f, prevOutX = 0.0f, prevOutY = 0.0f;
        QColor prevCol;
        float prevA = 0.0f;
        float firstInX = 0.0f, firstInY = 0.0f, firstOutX = 0.0f, firstOutY = 0.0f;
        QColor firstCol;
        float firstA = 0.0f;

        for (int c = 0; c < 4; ++c) {
            const float ccx = cornerCenters[c][0];
            const float ccy = cornerCenters[c][1];
            const float sa = startAngles[c];
            for (int s = 0; s <= segs; ++s) {
                const float ang = sa + kHalfPi * static_cast<float>(s) / static_cast<float>(segs);
                const float dx = std::cos(ang);
                const float dy = std::sin(ang);
                const float inX = ccx + dx * innerR;
                const float inY = ccy + dy * innerR;
                const float outX = ccx + dx * outerR;
                const float outY = ccy + dy * outerR;
                QColor col;
                float a = 0.0f;
                sampleColor(inY, col, a);

                if (hasPrev) {
                    const auto vIn0 = makeVertex(prevInX, prevInY, prevCol, prevA);
                    const auto vIn1 = makeVertex(inX, inY, col, a);
                    pushTri(centerV, vIn0, vIn1);
                    pushQuad(vIn0, vIn1,
                             makeVertex(outX, outY, col, 0.0f),
                             makeVertex(prevOutX, prevOutY, prevCol, 0.0f));
                } else {
                    firstInX = inX; firstInY = inY;
                    firstOutX = outX; firstOutY = outY;
                    firstCol = col; firstA = a;
                    hasPrev = true;
                }
                prevInX = inX; prevInY = inY;
                prevOutX = outX; prevOutY = outY;
                prevCol = col; prevA = a;
            }
        }
        // Close loop
        const auto vIn0 = makeVertex(prevInX, prevInY, prevCol, prevA);
        const auto vIn1 = makeVertex(firstInX, firstInY, firstCol, firstA);
        pushTri(centerV, vIn0, vIn1);
        pushQuad(vIn0, vIn1,
                 makeVertex(firstOutX, firstOutY, firstCol, 0.0f),
                 makeVertex(prevOutX, prevOutY, prevCol, 0.0f));
    }

    void pushPillBar(float x, float y, float w, float h,
                     const QColor &topCol, float topA,
                     const QColor &botCol, float botA) {
        pushRoundedRect(x, y, w, h, std::min(w, h) * 0.5f, topCol, topA, botCol, botA, 5);
    }

private:
    std::vector<QSGGeometry::ColoredPoint2D> m_verts;
};

} // namespace sgdraw
