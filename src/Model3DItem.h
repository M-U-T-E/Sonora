#pragma once

#include <QColor>
#include <QQuickItem>
#include <QString>
#include <QUrl>
#include <QVector3D>

#include <cstdint>
#include <utility>
#include <vector>

// Zero-dependency cross-platform 3D mesh overlay renderer (pure C++20 + Qt Scene Graph).
// Supports Wavefront .obj, uncompressed binary glTF 2.0 .glb, and .stl (ASCII/binary).
// Renders directly via QSGGeometryNode + QSGVertexColorMaterial — zero QtQuick3D/Assimp
// DLLs, works identically across D3D11, Vulkan, OpenGL, Metal, and Software rendering.
class Model3DItem : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QUrl source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString renderMode READ renderMode WRITE setRenderMode NOTIFY visualChanged)
    Q_PROPERTY(double modelScale READ modelScale WRITE setModelScale NOTIFY visualChanged)
    Q_PROPERTY(double spinSpeed READ spinSpeed WRITE setSpinSpeed NOTIFY visualChanged)
    Q_PROPERTY(double audioPulse READ audioPulse WRITE setAudioPulse NOTIFY visualChanged)
    Q_PROPERTY(double posX READ posX WRITE setPosX NOTIFY visualChanged)
    Q_PROPERTY(double posY READ posY WRITE setPosY NOTIFY visualChanged)
    Q_PROPERTY(double tiltX READ tiltX WRITE setTiltX NOTIFY visualChanged)
    Q_PROPERTY(double modelOpacity READ modelOpacity WRITE setModelOpacity NOTIFY visualChanged)
    Q_PROPERTY(QColor primaryColor READ primaryColor WRITE setPrimaryColor NOTIFY visualChanged)
    Q_PROPERTY(QColor secondaryColor READ secondaryColor WRITE setSecondaryColor NOTIFY visualChanged)
    Q_PROPERTY(double timeSec READ timeSec WRITE setTimeSec NOTIFY frameChanged)
    Q_PROPERTY(double beat READ beat WRITE setBeat NOTIFY frameChanged)
    Q_PROPERTY(double bass READ bass WRITE setBass NOTIFY frameChanged)
    Q_PROPERTY(double mid READ mid WRITE setMid NOTIFY frameChanged)
    Q_PROPERTY(double treble READ treble WRITE setTreble NOTIFY frameChanged)

    Q_PROPERTY(bool loaded READ loaded NOTIFY meshInfoChanged)
    Q_PROPERTY(int vertexCount READ vertexCount NOTIFY meshInfoChanged)
    Q_PROPERTY(int triangleCount READ triangleCount NOTIFY meshInfoChanged)
    Q_PROPERTY(QString loadError READ loadError NOTIFY meshInfoChanged)

public:
    explicit Model3DItem(QQuickItem *parent = nullptr);

    QUrl source() const { return m_source; }
    QString renderMode() const { return m_renderMode; }
    double modelScale() const { return m_scale; }
    double spinSpeed() const { return m_spinSpeed; }
    double audioPulse() const { return m_audioPulse; }
    double posX() const { return m_posX; }
    double posY() const { return m_posY; }
    double tiltX() const { return m_tiltX; }
    double modelOpacity() const { return m_modelOpacity; }
    QColor primaryColor() const { return m_primaryColor; }
    QColor secondaryColor() const { return m_secondaryColor; }
    double timeSec() const { return m_timeSec; }
    double beat() const { return m_beat; }
    double bass() const { return m_bass; }
    double mid() const { return m_mid; }
    double treble() const { return m_treble; }

    bool loaded() const { return !m_vertices.empty(); }
    int vertexCount() const { return static_cast<int>(m_vertices.size()); }
    int triangleCount() const { return static_cast<int>(m_tris.size()); }
    QString loadError() const { return m_loadError; }

    void setSource(const QUrl &url);
    void setRenderMode(const QString &mode);
    void setModelScale(double v);
    void setSpinSpeed(double v);
    void setAudioPulse(double v);
    void setPosX(double v);
    void setPosY(double v);
    void setTiltX(double v);
    void setModelOpacity(double v);
    void setPrimaryColor(const QColor &c);
    void setSecondaryColor(const QColor &c);
    void setTimeSec(double v);
    void setBeat(double v);
    void setBass(double v);
    void setMid(double v);
    void setTreble(double v);

signals:
    void sourceChanged();
    void visualChanged();
    void frameChanged();
    void meshInfoChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    struct Tri {
        uint32_t a = 0;
        uint32_t b = 0;
        uint32_t c = 0;
        QVector3D normal;
    };

    struct SortTri {
        uint32_t triIndex = 0;
        float avgZ = 0.0f;
    };

    struct ProjectedVert {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float wx = 0.0f;
        float wy = 0.0f;
        float wz = 0.0f;
    };

    void reloadMesh();
    bool loadObj(const QString &path);
    bool loadGlb(const QString &path);
    bool loadStl(const QString &path);
    void finalizeMesh();
    void clearMesh(const QString &err = QString());

    QUrl m_source;
    QString m_renderMode = QStringLiteral("hologram");
    double m_scale = 1.0;
    double m_spinSpeed = 0.55;
    double m_audioPulse = 0.35;
    double m_posX = 0.0;
    double m_posY = 0.0;
    double m_tiltX = 0.25;
    double m_modelOpacity = 0.92;
    QColor m_primaryColor = QColor(QStringLiteral("#00F0FF"));
    QColor m_secondaryColor = QColor(QStringLiteral("#FF2A85"));
    double m_timeSec = 0.0;
    double m_beat = 0.0;
    double m_bass = 0.0;
    double m_mid = 0.0;
    double m_treble = 0.0;

    std::vector<QVector3D> m_vertices;
    std::vector<Tri> m_tris;
    std::vector<std::pair<uint32_t, uint32_t>> m_edges;
    QString m_loadError;

    // Reused scratch buffers to keep per-frame allocations at zero.
    std::vector<ProjectedVert> m_proj;
    std::vector<SortTri> m_sortBuf;
};
