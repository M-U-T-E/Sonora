#include "Model3DItem.h"

#include <QByteArray>
#include <QDataStream>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGNode>
#include <QSGVertexColorMaterial>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace {
constexpr size_t kMaxTriangles = 24000;
constexpr size_t kMaxEdges = 36000;

struct PackedEdgeHash {
    size_t operator()(uint64_t v) const noexcept {
        return std::hash<uint64_t>{}(v);
    }
};

uint64_t packEdge(uint32_t a, uint32_t b) {
    if (a > b) std::swap(a, b);
    return (static_cast<uint64_t>(a) << 32) | static_cast<uint64_t>(b);
}

uint32_t readU32LE(const uchar *p) {
    return static_cast<uint32_t>(p[0])
           | (static_cast<uint32_t>(p[1]) << 8)
           | (static_cast<uint32_t>(p[2]) << 16)
           | (static_cast<uint32_t>(p[3]) << 24);
}

float readF32LE(const uchar *p) {
    const uint32_t bits = readU32LE(p);
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(float));
    return f;
}

uint16_t readU16LE(const uchar *p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

QSGGeometry::ColoredPoint2D makeVert(float x, float y, float r, float g, float b, float a) {
    const float ca = std::clamp(a, 0.0f, 1.0f);
    QSGGeometry::ColoredPoint2D v;
    v.x = x;
    v.y = y;
    v.r = static_cast<unsigned char>(std::clamp(r * ca, 0.0f, 1.0f) * 255.0f);
    v.g = static_cast<unsigned char>(std::clamp(g * ca, 0.0f, 1.0f) * 255.0f);
    v.b = static_cast<unsigned char>(std::clamp(b * ca, 0.0f, 1.0f) * 255.0f);
    v.a = static_cast<unsigned char>(ca * 255.0f);
    return v;
}

class Model3DRootNode : public QSGNode {
public:
    QSGGeometryNode *triNode = nullptr;
    QSGGeometryNode *lineNode = nullptr;

    Model3DRootNode() {
        auto *triGeo = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        triGeo->setDrawingMode(QSGGeometry::DrawTriangles);
        triNode = new QSGGeometryNode();
        triNode->setGeometry(triGeo);
        triNode->setFlag(QSGNode::OwnsGeometry);
        triNode->setMaterial(new QSGVertexColorMaterial());
        triNode->setFlag(QSGNode::OwnsMaterial);
        appendChildNode(triNode);

        auto *lineGeo = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0);
        lineGeo->setDrawingMode(QSGGeometry::DrawLines);
        lineNode = new QSGGeometryNode();
        lineNode->setGeometry(lineGeo);
        lineNode->setFlag(QSGNode::OwnsGeometry);
        lineNode->setMaterial(new QSGVertexColorMaterial());
        lineNode->setFlag(QSGNode::OwnsMaterial);
        appendChildNode(lineNode);
    }
};
} // namespace

Model3DItem::Model3DItem(QQuickItem *parent)
    : QQuickItem(parent) {
    setFlag(ItemHasContents, true);
}

void Model3DItem::setSource(const QUrl &url) {
    if (m_source == url) return;
    m_source = url;
    emit sourceChanged();
    reloadMesh();
    update();
}

void Model3DItem::setRenderMode(const QString &mode) {
    const QString m = mode.toLower();
    if (m_renderMode == m) return;
    m_renderMode = m;
    emit visualChanged();
    update();
}

void Model3DItem::setModelScale(double v) {
    v = std::clamp(v, 0.1, 4.0);
    if (qFuzzyCompare(m_scale, v)) return;
    m_scale = v;
    emit visualChanged();
    update();
}

void Model3DItem::setSpinSpeed(double v) {
    v = std::clamp(v, -4.0, 4.0);
    if (qFuzzyCompare(m_spinSpeed, v)) return;
    m_spinSpeed = v;
    emit visualChanged();
    update();
}

void Model3DItem::setAudioPulse(double v) {
    v = std::clamp(v, 0.0, 2.0);
    if (qFuzzyCompare(m_audioPulse, v)) return;
    m_audioPulse = v;
    emit visualChanged();
    update();
}

void Model3DItem::setPosX(double v) {
    v = std::clamp(v, -1.0, 1.0);
    if (qFuzzyCompare(m_posX, v)) return;
    m_posX = v;
    emit visualChanged();
    update();
}

void Model3DItem::setPosY(double v) {
    v = std::clamp(v, -1.0, 1.0);
    if (qFuzzyCompare(m_posY, v)) return;
    m_posY = v;
    emit visualChanged();
    update();
}

void Model3DItem::setTiltX(double v) {
    v = std::clamp(v, -1.5, 1.5);
    if (qFuzzyCompare(m_tiltX, v)) return;
    m_tiltX = v;
    emit visualChanged();
    update();
}

void Model3DItem::setModelOpacity(double v) {
    v = std::clamp(v, 0.05, 1.0);
    if (qFuzzyCompare(m_modelOpacity, v)) return;
    m_modelOpacity = v;
    emit visualChanged();
    update();
}

void Model3DItem::setPrimaryColor(const QColor &c) {
    if (!c.isValid() || m_primaryColor == c) return;
    m_primaryColor = c;
    emit visualChanged();
    update();
}

void Model3DItem::setSecondaryColor(const QColor &c) {
    if (!c.isValid() || m_secondaryColor == c) return;
    m_secondaryColor = c;
    emit visualChanged();
    update();
}

void Model3DItem::setTimeSec(double v) {
    if (qFuzzyCompare(m_timeSec, v)) return;
    m_timeSec = v;
    emit frameChanged();
    update();
}

void Model3DItem::setBeat(double v) {
    if (qFuzzyCompare(m_beat, v)) return;
    m_beat = v;
    emit frameChanged();
    update();
}

void Model3DItem::setBass(double v) {
    if (qFuzzyCompare(m_bass, v)) return;
    m_bass = v;
    emit frameChanged();
    update();
}

void Model3DItem::setMid(double v) {
    if (qFuzzyCompare(m_mid, v)) return;
    m_mid = v;
    emit frameChanged();
    update();
}

void Model3DItem::setTreble(double v) {
    if (qFuzzyCompare(m_treble, v)) return;
    m_treble = v;
    emit frameChanged();
    update();
}

void Model3DItem::clearMesh(const QString &err) {
    m_vertices.clear();
    m_tris.clear();
    m_edges.clear();
    m_proj.clear();
    m_sortBuf.clear();
    m_loadError = err;
    emit meshInfoChanged();
}

void Model3DItem::reloadMesh() {
    if (m_source.isEmpty()) {
        clearMesh();
        return;
    }
    const QString path = m_source.isLocalFile() ? m_source.toLocalFile() : m_source.toString();
    const QFileInfo fi(path);
    if (!fi.exists() || !fi.isFile()) {
        clearMesh(QStringLiteral("Model file not found"));
        return;
    }

    const QString ext = fi.suffix().toLower();
    m_vertices.clear();
    m_tris.clear();
    m_edges.clear();
    m_loadError.clear();

    bool ok = false;
    if (ext == QLatin1String("obj")) ok = loadObj(path);
    else if (ext == QLatin1String("glb")) ok = loadGlb(path);
    else if (ext == QLatin1String("stl")) ok = loadStl(path);
    else {
        clearMesh(QStringLiteral("Unsupported 3D format .%1 (use .obj, uncompressed .glb, or .stl)").arg(ext));
        return;
    }

    if (!ok || m_vertices.empty()) {
        if (m_loadError.isEmpty()) m_loadError = QStringLiteral("No geometry found in %1").arg(fi.fileName());
        clearMesh(m_loadError);
        return;
    }
    finalizeMesh();
    emit meshInfoChanged();
}

bool Model3DItem::loadObj(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        m_loadError = QStringLiteral("Cannot open .obj file");
        return false;
    }

    m_vertices.reserve(2048);
    m_tris.reserve(4096);

    std::vector<uint32_t> faceIdx;
    faceIdx.reserve(8);

    while (!f.atEnd()) {
        const QByteArray raw = f.readLine().trimmed();
        if (raw.size() < 3 || raw[0] == '#') continue;

        if (raw[0] == 'v' && (raw[1] == ' ' || raw[1] == '\t')) {
            const auto parts = raw.mid(2).simplified().split(' ');
            if (parts.size() >= 3) {
                bool okX = false, okY = false, okZ = false;
                const float x = parts[0].toFloat(&okX);
                const float y = parts[1].toFloat(&okY);
                const float z = parts[2].toFloat(&okZ);
                if (okX && okY && okZ) m_vertices.emplace_back(x, y, z);
            }
        } else if (raw[0] == 'f' && (raw[1] == ' ' || raw[1] == '\t')) {
            if (m_tris.size() >= kMaxTriangles) continue;
            const auto parts = raw.mid(2).simplified().split(' ');
            faceIdx.clear();
            const int vCount = static_cast<int>(m_vertices.size());
            for (const QByteArray &tok : parts) {
                const int slash = tok.indexOf('/');
                const QByteArray numPart = slash >= 0 ? tok.left(slash) : tok;
                bool ok = false;
                int idx = numPart.toInt(&ok);
                if (!ok || idx == 0) continue;
                if (idx < 0) idx = vCount + idx;
                else idx -= 1;
                if (idx >= 0 && idx < vCount) faceIdx.push_back(static_cast<uint32_t>(idx));
            }
            for (size_t i = 1; i + 1 < faceIdx.size() && m_tris.size() < kMaxTriangles; ++i) {
                Tri t;
                t.a = faceIdx[0];
                t.b = faceIdx[i];
                t.c = faceIdx[i + 1];
                m_tris.push_back(t);
            }
        }
    }
    return !m_vertices.empty();
}

bool Model3DItem::loadGlb(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        m_loadError = QStringLiteral("Cannot open .glb file");
        return false;
    }
    const QByteArray data = f.readAll();
    if (data.size() < 20) {
        m_loadError = QStringLiteral("Invalid .glb header");
        return false;
    }
    const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
    if (readU32LE(bytes) != 0x46546C67u || readU32LE(bytes + 4) != 2u) {
        m_loadError = QStringLiteral("Not a valid glTF 2.0 binary (.glb)");
        return false;
    }

    QByteArray jsonBytes;
    QByteArray binBytes;
    qsizetype off = 12;
    while (off + 8 <= data.size()) {
        const uint32_t chunkLen = readU32LE(bytes + off);
        const uint32_t chunkType = readU32LE(bytes + off + 4);
        off += 8;
        if (off + static_cast<qsizetype>(chunkLen) > data.size()) break;
        if (chunkType == 0x4E4F534Au) jsonBytes = data.mid(off, static_cast<qsizetype>(chunkLen));
        else if (chunkType == 0x004E4942u) binBytes = data.mid(off, static_cast<qsizetype>(chunkLen));
        off += static_cast<qsizetype>(chunkLen);
    }

    if (jsonBytes.isEmpty() || binBytes.isEmpty()) {
        m_loadError = QStringLiteral(".glb missing JSON or BIN chunk");
        return false;
    }

    const QJsonObject root = QJsonDocument::fromJson(jsonBytes).object();
    const QJsonArray accessors = root.value(QStringLiteral("accessors")).toArray();
    const QJsonArray bufferViews = root.value(QStringLiteral("bufferViews")).toArray();
    const QJsonArray meshes = root.value(QStringLiteral("meshes")).toArray();
    const auto *bin = reinterpret_cast<const uchar *>(binBytes.constData());
    const qsizetype binSize = binBytes.size();

    bool sawDraco = false;
    for (const QJsonValue &mv : meshes) {
        const QJsonArray prims = mv.toObject().value(QStringLiteral("primitives")).toArray();
        for (const QJsonValue &pv : prims) {
            if (m_tris.size() >= kMaxTriangles) break;
            const QJsonObject po = pv.toObject();
            if (po.value(QStringLiteral("extensions")).toObject().contains(QStringLiteral("KHR_draco_mesh_compression"))) {
                sawDraco = true;
                continue;
            }
            const int mode = po.value(QStringLiteral("mode")).toInt(4);
            if (mode != 4) continue; // TRIANGLES

            const QJsonObject attrs = po.value(QStringLiteral("attributes")).toObject();
            const int posAccIdx = attrs.value(QStringLiteral("POSITION")).toInt(-1);
            if (posAccIdx < 0 || posAccIdx >= accessors.size()) continue;

            const QJsonObject posAcc = accessors[posAccIdx].toObject();
            const int posBvIdx = posAcc.value(QStringLiteral("bufferView")).toInt(-1);
            if (posBvIdx < 0 || posBvIdx >= bufferViews.size()) continue;
            if (posAcc.value(QStringLiteral("componentType")).toInt() != 5126
                || posAcc.value(QStringLiteral("type")).toString() != QLatin1String("VEC3")) {
                continue;
            }

            const QJsonObject posBv = bufferViews[posBvIdx].toObject();
            const qsizetype posBase = posBv.value(QStringLiteral("byteOffset")).toInt(0)
                                      + posAcc.value(QStringLiteral("byteOffset")).toInt(0);
            const qsizetype posStride = std::max(12, posBv.value(QStringLiteral("byteStride")).toInt(12));
            const int vCount = posAcc.value(QStringLiteral("count")).toInt(0);
            if (vCount <= 0 || posBase + static_cast<qsizetype>(vCount - 1) * posStride + 12 > binSize) continue;

            const uint32_t vertBase = static_cast<uint32_t>(m_vertices.size());
            m_vertices.reserve(m_vertices.size() + static_cast<size_t>(vCount));
            for (int i = 0; i < vCount; ++i) {
                const uchar *vp = bin + posBase + static_cast<qsizetype>(i) * posStride;
                m_vertices.emplace_back(readF32LE(vp), readF32LE(vp + 4), readF32LE(vp + 8));
            }

            const int idxAccIdx = po.value(QStringLiteral("indices")).toInt(-1);
            if (idxAccIdx >= 0 && idxAccIdx < accessors.size()) {
                const QJsonObject idxAcc = accessors[idxAccIdx].toObject();
                const int idxBvIdx = idxAcc.value(QStringLiteral("bufferView")).toInt(-1);
                if (idxBvIdx < 0 || idxBvIdx >= bufferViews.size()) continue;
                const QJsonObject idxBv = bufferViews[idxBvIdx].toObject();
                const qsizetype idxBase = idxBv.value(QStringLiteral("byteOffset")).toInt(0)
                                          + idxAcc.value(QStringLiteral("byteOffset")).toInt(0);
                const int comp = idxAcc.value(QStringLiteral("componentType")).toInt(5123);
                const int iCount = idxAcc.value(QStringLiteral("count")).toInt(0);
                const qsizetype elemSize = (comp == 5125) ? 4 : ((comp == 5123) ? 2 : 1);
                const qsizetype stride = std::max(elemSize, static_cast<qsizetype>(idxBv.value(QStringLiteral("byteStride")).toInt(0)));
                auto readIdx = [&](int k) -> uint32_t {
                    const uchar *ip = bin + idxBase + static_cast<qsizetype>(k) * stride;
                    if (comp == 5125) return readU32LE(ip);
                    if (comp == 5123) return readU16LE(ip);
                    return *ip;
                };
                if (idxBase + static_cast<qsizetype>(iCount) * stride > binSize) continue;
                for (int k = 0; k + 2 < iCount && m_tris.size() < kMaxTriangles; k += 3) {
                    const uint32_t a = readIdx(k);
                    const uint32_t b = readIdx(k + 1);
                    const uint32_t c = readIdx(k + 2);
                    if (a < static_cast<uint32_t>(vCount) && b < static_cast<uint32_t>(vCount)
                        && c < static_cast<uint32_t>(vCount)) {
                        Tri t;
                        t.a = vertBase + a;
                        t.b = vertBase + b;
                        t.c = vertBase + c;
                        m_tris.push_back(t);
                    }
                }
            } else {
                for (int k = 0; k + 2 < vCount && m_tris.size() < kMaxTriangles; k += 3) {
                    Tri t;
                    t.a = vertBase + static_cast<uint32_t>(k);
                    t.b = vertBase + static_cast<uint32_t>(k + 1);
                    t.c = vertBase + static_cast<uint32_t>(k + 2);
                    m_tris.push_back(t);
                }
            }
        }
    }

    if (m_vertices.empty() && sawDraco) {
        m_loadError = QStringLiteral("Draco-compressed .glb isn't supported yet — export uncompressed .glb or .obj");
        return false;
    }
    return !m_vertices.empty();
}

bool Model3DItem::loadStl(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        m_loadError = QStringLiteral("Cannot open .stl file");
        return false;
    }
    const QByteArray data = f.readAll();
    if (data.size() >= 84) {
        const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
        const uint32_t triCount = readU32LE(bytes + 80);
        if (static_cast<qsizetype>(84) + static_cast<qsizetype>(triCount) * 50 == data.size()) {
            const size_t useCount = std::min<size_t>(triCount, kMaxTriangles);
            m_vertices.reserve(useCount * 3);
            m_tris.reserve(useCount);
            for (size_t i = 0; i < useCount; ++i) {
                const uchar *rec = bytes + 84 + i * 50 + 12; // skip facet normal
                const uint32_t base = static_cast<uint32_t>(m_vertices.size());
                m_vertices.emplace_back(readF32LE(rec), readF32LE(rec + 8), readF32LE(rec + 4));
                m_vertices.emplace_back(readF32LE(rec + 12), readF32LE(rec + 20), readF32LE(rec + 16));
                m_vertices.emplace_back(readF32LE(rec + 24), readF32LE(rec + 32), readF32LE(rec + 28));
                Tri t; t.a = base; t.b = base + 1; t.c = base + 2;
                m_tris.push_back(t);
            }
            return !m_vertices.empty();
        }
    }

    // ASCII STL fallback
    const auto lines = data.split('\n');
    std::vector<QVector3D> triVerts;
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith("vertex ")) {
            const auto parts = line.mid(7).simplified().split(' ');
            if (parts.size() >= 3) {
                triVerts.emplace_back(parts[0].toFloat(), parts[2].toFloat(), parts[1].toFloat());
                if (triVerts.size() == 3 && m_tris.size() < kMaxTriangles) {
                    const uint32_t base = static_cast<uint32_t>(m_vertices.size());
                    m_vertices.push_back(triVerts[0]);
                    m_vertices.push_back(triVerts[1]);
                    m_vertices.push_back(triVerts[2]);
                    Tri t; t.a = base; t.b = base + 1; t.c = base + 2;
                    m_tris.push_back(t);
                    triVerts.clear();
                }
            }
        }
    }
    return !m_vertices.empty();
}

void Model3DItem::finalizeMesh() {
    if (m_vertices.empty()) return;

    QVector3D minP = m_vertices[0];
    QVector3D maxP = m_vertices[0];
    for (const QVector3D &v : m_vertices) {
        minP.setX(std::min(minP.x(), v.x()));
        minP.setY(std::min(minP.y(), v.y()));
        minP.setZ(std::min(minP.z(), v.z()));
        maxP.setX(std::max(maxP.x(), v.x()));
        maxP.setY(std::max(maxP.y(), v.y()));
        maxP.setZ(std::max(maxP.z(), v.z()));
    }
    const QVector3D center = (minP + maxP) * 0.5f;
    float maxRadius = 0.0001f;
    for (QVector3D &v : m_vertices) {
        v -= center;
        maxRadius = std::max(maxRadius, v.length());
    }
    const float invR = 1.0f / maxRadius;
    for (QVector3D &v : m_vertices) v *= invR;

    // Precompute face normals & deduplicated wireframe edges once at load time.
    std::unordered_set<uint64_t, PackedEdgeHash> edgeSet;
    edgeSet.reserve(std::min(kMaxEdges, m_tris.size() * 2));
    m_edges.clear();
    m_edges.reserve(std::min(kMaxEdges, m_tris.size() * 2));

    for (Tri &t : m_tris) {
        const QVector3D &a = m_vertices[t.a];
        const QVector3D &b = m_vertices[t.b];
        const QVector3D &c = m_vertices[t.c];
        t.normal = QVector3D::crossProduct(b - a, c - a).normalized();

        if (m_edges.size() < kMaxEdges) {
            for (const auto [u, v] : { std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a} }) {
                if (u == v) continue;
                const uint64_t key = packEdge(u, v);
                if (edgeSet.insert(key).second && m_edges.size() < kMaxEdges) {
                    m_edges.emplace_back(u, v);
                }
            }
        }
    }

    m_proj.resize(m_vertices.size());
    m_sortBuf.resize(m_tris.size());
}

QSGNode *Model3DItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) {
    auto *root = static_cast<Model3DRootNode *>(oldNode);
    if (!root) root = new Model3DRootNode();

    auto *triGeo = root->triNode->geometry();
    auto *lineGeo = root->lineNode->geometry();

    const float w = static_cast<float>(width());
    const float h = static_cast<float>(height());
    if (m_vertices.empty() || w < 2.0f || h < 2.0f) {
        triGeo->allocate(0);
        lineGeo->allocate(0);
        root->triNode->markDirty(QSGNode::DirtyGeometry);
        root->lineNode->markDirty(QSGNode::DirtyGeometry);
        return root;
    }

    const float angY = static_cast<float>(m_timeSec * m_spinSpeed);
    const float angX = static_cast<float>(m_tiltX + 0.14 * std::sin(m_timeSec * 0.7));
    const float cY = std::cos(angY), sY = std::sin(angY);
    const float cX = std::cos(angX), sX = std::sin(angX);

    const float beatBoost = static_cast<float>(1.0 + (m_beat * 0.16 + m_bass * 0.14) * m_audioPulse);
    const float radiusPx = std::min(w, h) * 0.36f * static_cast<float>(m_scale) * beatBoost;
    const float cx = w * 0.5f + static_cast<float>(m_posX) * w * 0.40f;
    const float cy = h * 0.5f - static_cast<float>(m_posY) * h * 0.40f;
    constexpr float kCamDist = 3.1f;

    const float vDisp = static_cast<float>((m_bass * 0.06 + m_treble * 0.04) * m_audioPulse);
    const float tPhase = static_cast<float>(m_timeSec * 4.0);

    // Transform & project all vertices in a single linear pass (zero allocations).
    if (m_proj.size() != m_vertices.size()) m_proj.resize(m_vertices.size());
    for (size_t i = 0; i < m_vertices.size(); ++i) {
        QVector3D v = m_vertices[i];
        if (vDisp > 0.002f) {
            const float wobble = 1.0f + vDisp * std::sin(v.y() * 5.0f + tPhase + v.x() * 3.0f);
            v *= wobble;
        }
        // Rotate Y then X
        const float x1 = v.x() * cY + v.z() * sY;
        const float z1 = -v.x() * sY + v.z() * cY;
        const float y2 = v.y() * cX - z1 * sX;
        const float z2 = v.y() * sX + z1 * cX;

        const float denom = std::max(0.45f, kCamDist - z2);
        const float persp = kCamDist / denom;
        m_proj[i] = {
            cx + x1 * radiusPx * persp,
            cy - y2 * radiusPx * persp,
            z2, x1, y2, z2
        };
    }

    const float pR = m_primaryColor.redF();
    const float pG = m_primaryColor.greenF();
    const float pB = m_primaryColor.blueF();
    const float sR = m_secondaryColor.redF();
    const float sG = m_secondaryColor.greenF();
    const float sB = m_secondaryColor.blueF();
    const float op = static_cast<float>(m_modelOpacity);

    const bool drawPoints = (m_renderMode == QLatin1String("points"));
    const bool drawSolid = (m_renderMode == QLatin1String("solid"));
    const bool drawHolo = (m_renderMode == QLatin1String("hologram"));
    const bool drawWire = (m_renderMode == QLatin1String("wireframe"));

    if (drawPoints) {
        lineGeo->allocate(0);
        const int vCount = static_cast<int>(m_vertices.size());
        triGeo->allocate(vCount * 6);
        auto *dst = triGeo->vertexDataAsColoredPoint2D();
        const float szBase = static_cast<float>(2.1 + m_beat * 2.2 * m_audioPulse);
        for (int i = 0; i < vCount; ++i) {
            const auto &pv = m_proj[i];
            const float depthT = std::clamp((pv.z + 1.1f) * 0.45f, 0.0f, 1.0f);
            const float mixT = std::clamp(0.5f + 0.5f * pv.wy, 0.0f, 1.0f);
            const float r = pR * (1.0f - mixT) + sR * mixT;
            const float g = pG * (1.0f - mixT) + sG * mixT;
            const float b = pB * (1.0f - mixT) + sB * mixT;
            const float a = op * (0.28f + 0.72f * depthT);
            const float s = szBase * (0.65f + 0.65f * depthT);
            const int o = i * 6;
            dst[o + 0] = makeVert(pv.x - s, pv.y - s, r, g, b, a);
            dst[o + 1] = makeVert(pv.x + s, pv.y - s, r, g, b, a);
            dst[o + 2] = makeVert(pv.x + s, pv.y + s, r, g, b, a);
            dst[o + 3] = makeVert(pv.x - s, pv.y - s, r, g, b, a);
            dst[o + 4] = makeVert(pv.x + s, pv.y + s, r, g, b, a);
            dst[o + 5] = makeVert(pv.x - s, pv.y + s, r, g, b, a);
        }
        root->triNode->markDirty(QSGNode::DirtyGeometry);
        root->lineNode->markDirty(QSGNode::DirtyGeometry);
        return root;
    }

    // Solid or Hologram triangles (painter-sorted back to front)
    if ((drawSolid || drawHolo) && !m_tris.empty()) {
        m_sortBuf.clear();
        if (m_sortBuf.capacity() < m_tris.size()) m_sortBuf.reserve(m_tris.size());
        for (size_t i = 0; i < m_tris.size(); ++i) {
            const auto &t = m_tris[i];
            if (drawSolid) {
                const float nz1 = -t.normal.x() * sY + t.normal.z() * cY;
                const float nz2 = t.normal.y() * sX + nz1 * cX;
                if (nz2 < -0.15f) continue; // back-face cull before sort & allocate
            }
            m_sortBuf.push_back({ static_cast<uint32_t>(i),
                                  (m_proj[t.a].z + m_proj[t.b].z + m_proj[t.c].z) * 0.333333f });
        }
        std::sort(m_sortBuf.begin(), m_sortBuf.end(),
                  [](const SortTri &l, const SortTri &r) { return l.avgZ < r.avgZ; });

        const QVector3D lightDir = QVector3D(0.45f, 0.72f, 0.55f).normalized();
        triGeo->allocate(static_cast<int>(m_sortBuf.size() * 3));
        auto *dst = triGeo->vertexDataAsColoredPoint2D();
        int outIdx = 0;
        for (const SortTri &st : m_sortBuf) {
            const Tri &t = m_tris[st.triIndex];
            const auto &pa = m_proj[t.a];
            const auto &pb = m_proj[t.b];
            const auto &pc = m_proj[t.c];

            const float nx1 = t.normal.x() * cY + t.normal.z() * sY;
            const float nz1 = -t.normal.x() * sY + t.normal.z() * cY;
            const float ny2 = t.normal.y() * cX - nz1 * sX;
            const float nz2 = t.normal.y() * sX + nz1 * cX;

            const QVector3D rn(nx1, ny2, nz2);
            const float diff = std::max(0.0f, QVector3D::dotProduct(rn, lightDir));
            const float rim = std::pow(1.0f - std::min(1.0f, std::abs(nz2)), 2.2f);
            const float beatGlow = static_cast<float>(m_beat * 0.35 * m_audioPulse);

            const float cr = std::min(1.0f, pR * (0.20f + 0.72f * diff) + sR * (rim * 0.85f + beatGlow));
            const float cg = std::min(1.0f, pG * (0.20f + 0.72f * diff) + sG * (rim * 0.85f + beatGlow));
            const float cb = std::min(1.0f, pB * (0.20f + 0.72f * diff) + sB * (rim * 0.85f + beatGlow));
            const float ca = drawSolid ? op : (op * (0.10f + 0.24f * rim));

            dst[outIdx++] = makeVert(pa.x, pa.y, cr, cg, cb, ca);
            dst[outIdx++] = makeVert(pb.x, pb.y, cr, cg, cb, ca);
            dst[outIdx++] = makeVert(pc.x, pc.y, cr, cg, cb, ca);
        }
    } else {
        triGeo->allocate(0);
    }

    // Wireframe / Hologram crisp glowing edges
    if ((drawWire || drawHolo) && !m_edges.empty()) {
        const int eCount = static_cast<int>(m_edges.size());
        lineGeo->allocate(eCount * 2);
        auto *dst = lineGeo->vertexDataAsColoredPoint2D();
        const float glowBoost = static_cast<float>(0.65 + m_treble * 0.45 * m_audioPulse);
        for (int i = 0; i < eCount; ++i) {
            const auto [ia, ib] = m_edges[i];
            const auto &pa = m_proj[ia];
            const auto &pb = m_proj[ib];
            const float zAvg = (pa.z + pb.z) * 0.5f;
            const float depthT = std::clamp((zAvg + 1.1f) * 0.48f, 0.0f, 1.0f);
            const float mixT = std::clamp(0.5f + 0.5f * ((pa.wy + pb.wy) * 0.5f), 0.0f, 1.0f);
            const float r = (pR * (1.0f - mixT) + sR * mixT) * glowBoost;
            const float g = (pG * (1.0f - mixT) + sG * mixT) * glowBoost;
            const float b = (pB * (1.0f - mixT) + sB * mixT) * glowBoost;
            const float a = op * (drawWire ? (0.30f + 0.70f * depthT) : (0.20f + 0.58f * depthT));
            dst[i * 2 + 0] = makeVert(pa.x, pa.y, r, g, b, a);
            dst[i * 2 + 1] = makeVert(pb.x, pb.y, r, g, b, a);
        }
    } else {
        lineGeo->allocate(0);
    }

    root->triNode->markDirty(QSGNode::DirtyGeometry);
    root->lineNode->markDirty(QSGNode::DirtyGeometry);
    return root;
}
