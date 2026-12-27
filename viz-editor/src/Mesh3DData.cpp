#include "Mesh3DData.h"

#include <QByteArray>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <unordered_set>

namespace {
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

uint16_t readU16LE(const uchar *p) {
    return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

float readF32LE(const uchar *p) {
    const uint32_t bits = readU32LE(p);
    float f = 0.0f;
    std::memcpy(&f, &bits, sizeof(float));
    return f;
}
} // namespace

void Mesh3DData::clear() {
    vertices.clear();
    triIndices.clear();
    lineIndices.clear();
    rawVertexCount = 0;
    triangleCount = 0;
    error.clear();
}

bool Mesh3DData::loadFromFile(const QString &filePath) {
    clear();
    const QFileInfo fi(filePath);
    if (!fi.exists() || !fi.isFile()) {
        error = QStringLiteral("Model file not found");
        return false;
    }

    std::vector<QVector3D> pos;
    std::vector<uint32_t> tris;
    const QString ext = fi.suffix().toLower();
    bool ok = false;
    if (ext == QLatin1String("obj")) ok = loadObj(filePath, pos, tris);
    else if (ext == QLatin1String("glb")) ok = loadGlb(filePath, pos, tris);
    else if (ext == QLatin1String("stl")) ok = loadStl(filePath, pos, tris);
    else {
        error = QStringLiteral("Unsupported 3D format .%1 (use .obj, uncompressed .glb, or .stl)").arg(ext);
        return false;
    }

    if (!ok || pos.empty()) {
        if (error.isEmpty()) error = QStringLiteral("No geometry found in %1").arg(fi.fileName());
        return false;
    }
    finalize(pos, tris);
    return isValid();
}

bool Mesh3DData::loadObj(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        error = QStringLiteral("Cannot open .obj file");
        return false;
    }
    pos.reserve(2048);
    tris.reserve(12288);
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
                if (okX && okY && okZ) pos.emplace_back(x, y, z);
            }
        } else if (raw[0] == 'f' && (raw[1] == ' ' || raw[1] == '\t')) {
            if (tris.size() / 3 >= kMaxTriangles) continue;
            const auto parts = raw.mid(2).simplified().split(' ');
            faceIdx.clear();
            const int vCount = static_cast<int>(pos.size());
            for (const QByteArray &tok : parts) {
                const int slash = tok.indexOf('/');
                const QByteArray numPart = slash >= 0 ? tok.left(slash) : tok;
                bool ok = false;
                int idx = numPart.toInt(&ok);
                if (!ok || idx == 0) continue;
                idx = idx < 0 ? (vCount + idx) : (idx - 1);
                if (idx >= 0 && idx < vCount) faceIdx.push_back(static_cast<uint32_t>(idx));
            }
            for (size_t i = 1; i + 1 < faceIdx.size() && tris.size() / 3 < kMaxTriangles; ++i) {
                tris.push_back(faceIdx[0]);
                tris.push_back(faceIdx[i]);
                tris.push_back(faceIdx[i + 1]);
            }
        }
    }
    return !pos.empty();
}

bool Mesh3DData::loadGlb(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot open .glb file");
        return false;
    }
    const QByteArray data = f.readAll();
    if (data.size() < 20) {
        error = QStringLiteral("Invalid .glb header");
        return false;
    }
    const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
    if (readU32LE(bytes) != 0x46546C67u || readU32LE(bytes + 4) != 2u) {
        error = QStringLiteral("Not a valid glTF 2.0 binary (.glb)");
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
        error = QStringLiteral(".glb missing JSON or BIN chunk");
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
            if (tris.size() / 3 >= kMaxTriangles) break;
            const QJsonObject po = pv.toObject();
            if (po.value(QStringLiteral("extensions")).toObject().contains(QStringLiteral("KHR_draco_mesh_compression"))) {
                sawDraco = true;
                continue;
            }
            if (po.value(QStringLiteral("mode")).toInt(4) != 4) continue;
            const int posAccIdx = po.value(QStringLiteral("attributes")).toObject().value(QStringLiteral("POSITION")).toInt(-1);
            if (posAccIdx < 0 || posAccIdx >= accessors.size()) continue;
            const QJsonObject posAcc = accessors[posAccIdx].toObject();
            const int posBvIdx = posAcc.value(QStringLiteral("bufferView")).toInt(-1);
            if (posBvIdx < 0 || posBvIdx >= bufferViews.size()) continue;
            if (posAcc.value(QStringLiteral("componentType")).toInt() != 5126
                || posAcc.value(QStringLiteral("type")).toString() != QLatin1String("VEC3")) continue;

            const QJsonObject posBv = bufferViews[posBvIdx].toObject();
            const qsizetype posBase = posBv.value(QStringLiteral("byteOffset")).toInt(0)
                                      + posAcc.value(QStringLiteral("byteOffset")).toInt(0);
            const qsizetype posStride = std::max(12, posBv.value(QStringLiteral("byteStride")).toInt(12));
            const int vCount = posAcc.value(QStringLiteral("count")).toInt(0);
            if (vCount <= 0 || posBase + static_cast<qsizetype>(vCount - 1) * posStride + 12 > binSize) continue;

            const uint32_t vertBase = static_cast<uint32_t>(pos.size());
            pos.reserve(pos.size() + static_cast<size_t>(vCount));
            for (int i = 0; i < vCount; ++i) {
                const uchar *vp = bin + posBase + static_cast<qsizetype>(i) * posStride;
                pos.emplace_back(readF32LE(vp), readF32LE(vp + 4), readF32LE(vp + 8));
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
                if (idxBase + static_cast<qsizetype>(iCount) * stride > binSize) continue;
                auto readIdx = [&](int k) -> uint32_t {
                    const uchar *ip = bin + idxBase + static_cast<qsizetype>(k) * stride;
                    if (comp == 5125) return readU32LE(ip);
                    if (comp == 5123) return readU16LE(ip);
                    return *ip;
                };
                for (int k = 0; k + 2 < iCount && tris.size() / 3 < kMaxTriangles; k += 3) {
                    const uint32_t a = readIdx(k), b = readIdx(k + 1), c = readIdx(k + 2);
                    if (a < static_cast<uint32_t>(vCount) && b < static_cast<uint32_t>(vCount) && c < static_cast<uint32_t>(vCount)) {
                        tris.push_back(vertBase + a);
                        tris.push_back(vertBase + b);
                        tris.push_back(vertBase + c);
                    }
                }
            } else {
                for (int k = 0; k + 2 < vCount && tris.size() / 3 < kMaxTriangles; k += 3) {
                    tris.push_back(vertBase + static_cast<uint32_t>(k));
                    tris.push_back(vertBase + static_cast<uint32_t>(k + 1));
                    tris.push_back(vertBase + static_cast<uint32_t>(k + 2));
                }
            }
        }
    }
    if (pos.empty() && sawDraco) {
        error = QStringLiteral("Draco-compressed .glb isn't supported yet — export uncompressed .glb or .obj");
        return false;
    }
    return !pos.empty();
}

bool Mesh3DData::loadStl(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        error = QStringLiteral("Cannot open .stl file");
        return false;
    }
    const QByteArray data = f.readAll();
    if (data.size() >= 84) {
        const auto *bytes = reinterpret_cast<const uchar *>(data.constData());
        const uint32_t triCount = readU32LE(bytes + 80);
        if (static_cast<qsizetype>(84) + static_cast<qsizetype>(triCount) * 50 == data.size()) {
            const size_t useCount = std::min<size_t>(triCount, kMaxTriangles);
            pos.reserve(useCount * 3);
            tris.reserve(useCount * 3);
            for (size_t i = 0; i < useCount; ++i) {
                const uchar *rec = bytes + 84 + i * 50 + 12;
                const uint32_t base = static_cast<uint32_t>(pos.size());
                pos.emplace_back(readF32LE(rec), readF32LE(rec + 8), readF32LE(rec + 4));
                pos.emplace_back(readF32LE(rec + 12), readF32LE(rec + 20), readF32LE(rec + 16));
                pos.emplace_back(readF32LE(rec + 24), readF32LE(rec + 32), readF32LE(rec + 28));
                tris.push_back(base);
                tris.push_back(base + 1);
                tris.push_back(base + 2);
            }
            return !pos.empty();
        }
    }

    const auto lines = data.split('\n');
    std::vector<QVector3D> triVerts;
    for (const QByteArray &raw : lines) {
        const QByteArray line = raw.trimmed();
        if (line.startsWith("vertex ")) {
            const auto parts = line.mid(7).simplified().split(' ');
            if (parts.size() >= 3) {
                triVerts.emplace_back(parts[0].toFloat(), parts[2].toFloat(), parts[1].toFloat());
                if (triVerts.size() == 3 && tris.size() / 3 < kMaxTriangles) {
                    const uint32_t base = static_cast<uint32_t>(pos.size());
                    pos.push_back(triVerts[0]);
                    pos.push_back(triVerts[1]);
                    pos.push_back(triVerts[2]);
                    tris.push_back(base);
                    tris.push_back(base + 1);
                    tris.push_back(base + 2);
                    triVerts.clear();
                }
            }
        }
    }
    return !pos.empty();
}

void Mesh3DData::finalize(std::vector<QVector3D> &pos, std::vector<uint32_t> &tris) {
    QVector3D minP = pos[0], maxP = pos[0];
    for (const QVector3D &v : pos) {
        minP.setX(std::min(minP.x(), v.x()));
        minP.setY(std::min(minP.y(), v.y()));
        minP.setZ(std::min(minP.z(), v.z()));
        maxP.setX(std::max(maxP.x(), v.x()));
        maxP.setY(std::max(maxP.y(), v.y()));
        maxP.setZ(std::max(maxP.z(), v.z()));
    }
    const QVector3D center = (minP + maxP) * 0.5f;
    float maxRadius = 0.0001f;
    for (QVector3D &v : pos) {
        v -= center;
        maxRadius = std::max(maxRadius, v.length());
    }
    const float invR = 1.0f / maxRadius;
    for (QVector3D &v : pos) v *= invR;

    std::vector<QVector3D> normals(pos.size(), QVector3D(0.0f, 0.0f, 0.0f));
    std::unordered_set<uint64_t, PackedEdgeHash> edgeSet;
    edgeSet.reserve(std::min(kMaxEdges, (tris.size() / 3) * 2));
    lineIndices.reserve(std::min(kMaxEdges, (tris.size() / 3) * 2) * 2);

    for (size_t i = 0; i + 2 < tris.size(); i += 3) {
        const uint32_t a = tris[i], b = tris[i + 1], c = tris[i + 2];
        const QVector3D fn = QVector3D::crossProduct(pos[b] - pos[a], pos[c] - pos[a]);
        normals[a] += fn;
        normals[b] += fn;
        normals[c] += fn;

        if (lineIndices.size() / 2 < kMaxEdges) {
            for (const auto [u, v] : { std::pair{a, b}, std::pair{b, c}, std::pair{c, a} }) {
                if (u == v) continue;
                if (edgeSet.insert(packEdge(u, v)).second && lineIndices.size() / 2 < kMaxEdges) {
                    lineIndices.push_back(u);
                    lineIndices.push_back(v);
                }
            }
        }
    }

    vertices.resize(pos.size());
    for (size_t i = 0; i < pos.size(); ++i) {
        const QVector3D n = normals[i].lengthSquared() > 1e-10f ? normals[i].normalized() : QVector3D(0.0f, 1.0f, 0.0f);
        vertices[i] = Vertex{ pos[i].x(), pos[i].y(), pos[i].z(), n.x(), n.y(), n.z() };
    }
    triIndices = std::move(tris);
    rawVertexCount = static_cast<int>(vertices.size());
    triangleCount = static_cast<int>(triIndices.size() / 3);
}
