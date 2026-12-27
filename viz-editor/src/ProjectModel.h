#pragma once

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

// Canonical serializable project state (schemaVersion: 1) for .sonoraviz ZIP archives.
// Holds layers (with vector/image/painted mask definitions), parameters, audio bindings,
// camera settings, post-FX chain, and asset metadata (wrap/filter/mipmaps + refCount).
struct ProjectModel {
    static constexpr int kSchemaVersion = 1;

    struct VectorMaskPath {
        QString shape = QStringLiteral("circle"); // circle | rect | polygon | bezier
        QJsonArray points;                        // normalized control points [{x,y,cx1,cy1,cx2,cy2}]
        bool closed = true;
    };

    struct LayerMask {
        QString type = QStringLiteral("none"); // none | vector | image | paint
        bool invert = false;
        double feather = 0.08;
        double expansion = 0.0;
        QString assetRef;                      // e.g. "assets/masks/layer_mask.png" or image asset path
        QVector<VectorMaskPath> paths;
    };

    struct Layer {
        QString id;
        QString name;
        QString type = QStringLiteral("shader"); // shader | model3d | image
        bool visible = true;
        double opacity = 1.0;
        QString blendMode = QStringLiteral("normal"); // normal | additive | screen | multiply | difference
        QString shaderRef;                            // e.g. "shaders/main.frag"
        QString assetRef;                             // e.g. "assets/model.obj"
        LayerMask mask;
        QJsonObject properties;
    };

    struct Param {
        QString id;
        QString type = QStringLiteral("float"); // float | bool | choice | color | xy | file
        QString label;
        QString group = QStringLiteral("Controls");
        int slot = 0;
        bool exposed = false;
        double minVal = 0.0;
        double maxVal = 2.0;
        double defaultVal = 1.0;
        double value = 1.0;
        double valueY = 0.0;
        double step = 0.05;
        QStringList options;
        QString defaultColor = QStringLiteral("#8B5CF6");
        QString color = QStringLiteral("#8B5CF6");
        QString fileKind = QStringLiteral("any"); // image | model | mask | font | any
        QString filePath;
    };

    struct AudioBinding {
        QString paramId;
        QString source = QStringLiteral("none"); // none | lfo | bass | mid | high | volume | beat
        double amount = 0.5;
        double threshold = 0.0;
        double smoothing = 0.25;
    };

    struct ModConfig {
        double lfoRate = 1.2;
        QString lfoShape = QStringLiteral("sine");
        double audioSens = 1.0;
    };

    struct CameraConfig {
        QString mode = QStringLiteral("2d"); // 2d | 3d
        QString rig = QStringLiteral("static"); // static | slow_orbit | audio_shake | bass_fov_punch | mouse_parallax
        bool orbit = false;
        double fov = 45.0;
        double scale = 1.0;
        double spinSpeed = 0.55;
        double audioPulse = 0.35;
        double posX = 0.0;
        double posY = 0.0;
        double tiltX = 0.25;
        double opacity = 0.92;
        QString renderMode = QStringLiteral("hologram");
        QString primaryColor = QStringLiteral("#00F0FF");
        QString secondaryColor = QStringLiteral("#FF2A85");
    };

    struct PostFxNode {
        QString id;
        QString type;
        bool enabled = false;
        QJsonObject params;
    };

    struct AssetMeta {
        QString id;
        QString name;
        QString file; // relative: "assets/...", "assets/masks/...", "shaders/..."
        QString kind = QStringLiteral("data"); // image | model | mask | font | data
        int slot = -1;
        qint64 size = 0;
        bool exposed = false;
        QString wrapMode = QStringLiteral("clamp");    // clamp | repeat
        QString filterMode = QStringLiteral("linear"); // linear | nearest
        bool mipmaps = false;
        int refCount = 0; // recomputed dynamically
    };

    QString id = QStringLiteral("neon_singularity");
    QString name = QStringLiteral("Neon Singularity");
    QString author = QStringLiteral("You");
    QString description = QStringLiteral("Built in Sonora FX Studio");
    QString createdAt;
    QString updatedAt;

    int baseScene = 0;
    bool useCustomCode = false;
    QString glslFile = QStringLiteral("shaders/main.frag");
    QString qsbFile = QStringLiteral("shaders/main.qsb");

    ModConfig modConfig;
    CameraConfig camera;
    QVector<Layer> layers;
    QVector<Param> params;
    QVector<AudioBinding> audioBindings;
    QVector<PostFxNode> postFx;
    QVector<AssetMeta> assets;

    void recomputeAssetRefCounts();
    int unusedAssetCount() const;
    int purgeUnusedAssets(const QString &workingDir);

    QJsonObject toJson() const;
    QByteArray toCompactJson() const;
    bool fromJson(const QJsonObject &obj, QString *errorOut = nullptr);
    bool fromJsonBytes(const QByteArray &bytes, QString *errorOut = nullptr);

    // Self-contained .sonoraviz ZIP archive I/O.
    bool saveArchive(const QString &zipPath, const QString &workingDir,
                     const QString &glslCode, const QString &compiledQsbPath,
                     const QByteArray &thumbnailPng, QString *errorOut = nullptr) const;
    bool loadArchive(const QString &zipPath, const QString &workingDir,
                     QString *glslOut, QString *qsbExtractedPathOut,
                     QByteArray *thumbnailOut = nullptr, QString *errorOut = nullptr);
};
