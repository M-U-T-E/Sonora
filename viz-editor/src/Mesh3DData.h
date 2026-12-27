#pragma once

#include <QString>
#include <QVector3D>

#include <cstdint>
#include <vector>

// Pure C++ cross-platform 3D mesh loader (Wavefront .obj, uncompressed glTF 2.0 .glb,
// ASCII/binary .stl) outputting GPU-ready buffers for QRhiWidget (zero Assimp/QtQuick3D).
struct Mesh3DData {
    struct Vertex {
        float px = 0.0f;
        float py = 0.0f;
        float pz = 0.0f;
        float nx = 0.0f;
        float ny = 1.0f;
        float nz = 0.0f;
    };

    static constexpr size_t kMaxTriangles = 24000;
    static constexpr size_t kMaxEdges = 36000;

    std::vector<Vertex> vertices;       // unit-sphere normalized positions + smooth vertex normals
    std::vector<uint32_t> triIndices;   // 3 per triangle
    std::vector<uint32_t> lineIndices;  // 2 per deduplicated edge
    int rawVertexCount = 0;
    int triangleCount = 0;
    QString error;

    bool isValid() const { return !vertices.empty() && !triIndices.empty(); }
    void clear();
    bool loadFromFile(const QString &filePath);

private:
    bool loadObj(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris);
    bool loadGlb(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris);
    bool loadStl(const QString &path, std::vector<QVector3D> &pos, std::vector<uint32_t> &tris);
    void finalize(std::vector<QVector3D> &pos, std::vector<uint32_t> &tris);
};
