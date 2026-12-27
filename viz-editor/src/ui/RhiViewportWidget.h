#pragma once

#include "Mesh3DData.h"

#include <QColor>
#include <QHash>
#include <QImage>
#include <QRhiWidget>
#include <QString>
#include <rhi/qshader.h>

#include <array>
#include <map>
#include <memory>

class AudioPipeline;
class LiveBridge;
class MaskPainter;
class QRhiBuffer;
class QRhiGraphicsPipeline;
class QRhiResourceUpdateBatch;
class QRhiSampler;
class QRhiShaderResourceBindings;
class QRhiTexture;
class ShaderBuilder;

// Cross-platform Qt RHI GPU viewport iterating ShaderBuilder::layerDefs() in order:
//  - "shader": main .qsb fragment shader (std140 464 B UBO, forgiving fallback, blendMode + opacity)
//  - "image" : textured image cutout quad (blendMode + opacity + mask)
//  - "model3d": hardware depth-tested .obj/.glb/.stl mesh overlay (respects layer visible + opacity)
//  - "fx"    : GPU postfx_overlay.qsb pass (VHS/CRT, scanlines, vignette, glow, glitch, rgb, embers)
//  - active layer 2D mask stencil & rubylith paint overlay (mask_stencil.qsb)
//  - subtle studio 2D pixel grid / 3D horizon overlay (grid_overlay.qsb, hidden in Clean Output)
class RhiViewportWidget : public QRhiWidget {
    Q_OBJECT

public:
    explicit RhiViewportWidget(ShaderBuilder *builder, AudioPipeline *audio,
                               MaskPainter *mask, LiveBridge *bridge,
                               QWidget *parent = nullptr);
    ~RhiViewportWidget() override;

    void setPlaying(bool playing);
    void setCameraMode(const QString &mode);
    void setCameraRig(const QString &rig);
    void setOrbitEnabled(bool enabled);
    void setShowGrid(bool show);
    void setCleanOutput(bool clean);
    void setAccentColor(const QColor &c);
    void resetCamera();
    void setTrackProgress(double norm);

    void tickFrame(double dtSec);
    void reloadMainShader(const QString &qsbFilePath);
    void markAssetsDirty();
    void markMaskDirty();

    bool isPlaying() const { return m_playing; }
    QString cameraMode() const { return m_cameraMode; }
    QString cameraRig() const { return m_cameraRig; }
    bool showGrid() const { return m_showGrid; }
    double currentFps() const { return m_fps; }
    double lastFrameMs() const { return m_frameMs; }
    double timeSec() const { return m_timeSec; }
    QPointF cursorNorm() const { return m_cursorNorm; }
    bool cursorInside() const { return m_cursorInside; }
    bool hasMeshLoaded() const { return m_meshData.isValid(); }
    QString meshError() const { return m_meshData.error; }

    bool saveThumbnailPng(const QString &destPath) const;

signals:
    void telemetryUpdated(double fps, double frameMs);
    void cursorMoved();
    void doubleClicked();
    void assetFilesDropped(const QStringList &localPaths);
    void maskAssetDropped(const QString &relativeAssetPath);

protected:
    void initialize(QRhiCommandBuffer *cb) override;
    void render(QRhiCommandBuffer *cb) override;
    void releaseResources() override;

    void mousePressEvent(QMouseEvent *e) override;
    void mouseMoveEvent(QMouseEvent *e) override;
    void mouseReleaseEvent(QMouseEvent *e) override;
    void mouseDoubleClickEvent(QMouseEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;
    void leaveEvent(QEvent *e) override;
    void dragEnterEvent(QDragEnterEvent *e) override;
    void dropEvent(QDropEvent *e) override;

private:
    struct alignas(16) ShaderUniformBlock {
        float qt_Matrix[16];
        float qt_Opacity;
        float uTime;
        float uBeat;
        float uBass;
        float uMid;
        float uTreble;
        float uResolution[2];
        float uAccent[4];
        float uSecondary[4];
        float uBgColor[4];
        float uP[8][4];
        float uColor[4][4];
        float uBands[8][4];
    };
    static_assert(sizeof(ShaderUniformBlock) == 464, "ShaderUniformBlock must match SHADER_SPEC v2 std140 (464 bytes)");

    struct alignas(16) MeshUniformBlock {
        float uMvp[16];
        float uModel[16];
        float uPrimary[4];
        float uSecondary[4];
        float uParams[4];
    };
    static_assert(sizeof(MeshUniformBlock) == 176, "MeshUniformBlock size check");

    struct alignas(16) MaskUniformBlock {
        float qt_Matrix[16];
        float qt_Opacity;
        float uInvert;
        float uRubylith;
        float uPad;
    };
    static_assert(sizeof(MaskUniformBlock) == 80, "MaskUniformBlock size check");

    struct alignas(16) GridUniformBlock {
        float qt_Matrix[16];
        float uResolution[2];
        float uIs3D;
        float uAlpha;
        float uPitch;
        float uYaw;
        float uPad0;
        float uPad1;
    };
    static_assert(sizeof(GridUniformBlock) == 96, "GridUniformBlock size check");

    struct alignas(16) ImageLayerUniformBlock {
        float qt_Matrix[16];
        float uOpacity;
        float uPad0;
        float uPad1;
        float uPad2;
    };
    static_assert(sizeof(ImageLayerUniformBlock) == 80, "ImageLayerUniformBlock size check");

    struct alignas(16) PostFxUniformBlock {
        float qt_Matrix[16];
        float uResolution[2];
        float uTime;
        float uBeat;
        float uOpacity;
        float uMode;
        float uBass;
        float uPad;
    };
    static_assert(sizeof(PostFxUniformBlock) == 96, "PostFxUniformBlock size check");

    struct ImageLayerGpu {
        QString path;
        QImage cpuImg;
        bool uploadPending = false;
        std::unique_ptr<QRhiTexture> tex;
        std::unique_ptr<QRhiBuffer> ubo;
        std::unique_ptr<QRhiShaderResourceBindings> srb;
    };

    static QShader loadQsbFile(const QString &path);
    static void applyBlendMode(QRhiGraphicsPipeline *pipe, const QString &blendMode);
    void ensureCommonResources();
    void rebuildMainPipelineForBlend(const QString &blendMode);
    void rebuildMeshPipeline();
    void rebuildOverlayPipelines();
    void ensureImagePipelineForBlend(const QString &blendMode);
    void ensurePostFxPipelineForBlend(const QString &blendMode);
    void refreshTextureSlots(QRhiResourceUpdateBatch *rub);
    void refreshLayerImages(QRhiResourceUpdateBatch *rub);
    void refreshMeshBuffers(QRhiResourceUpdateBatch *rub);
    void refreshMaskTexture(QRhiResourceUpdateBatch *rub);

    ShaderBuilder *m_builder = nullptr;
    AudioPipeline *m_audio = nullptr;
    MaskPainter *m_mask = nullptr;
    LiveBridge *m_bridge = nullptr;

    QRhi *m_rhi = nullptr;
    QShader m_fullscreenVert;
    QShader m_maskFrag;
    QShader m_gridFrag;
    QShader m_imageFrag;
    QShader m_postFxFrag;
    QShader m_meshVert;
    QShader m_meshFrag;
    QShader m_mainFrag;
    QByteArray m_pendingMainQsb;
    QByteArray m_activeMainQsb;
    bool m_mainPipelineDirty = true;

    std::unique_ptr<QRhiBuffer> m_quadVbo;
    std::unique_ptr<QRhiBuffer> m_mainUbo;
    std::unique_ptr<QRhiBuffer> m_maskUbo;
    std::unique_ptr<QRhiBuffer> m_gridUbo;
    std::unique_ptr<QRhiBuffer> m_postFxUbo;
    std::unique_ptr<QRhiBuffer> m_meshUbo;
    std::unique_ptr<QRhiBuffer> m_meshVbo;
    std::unique_ptr<QRhiBuffer> m_meshTriIbo;
    std::unique_ptr<QRhiBuffer> m_meshLineIbo;

    std::unique_ptr<QRhiTexture> m_fallbackTex;
    std::array<std::unique_ptr<QRhiTexture>, 2> m_tex;
    std::array<std::unique_ptr<QRhiSampler>, 2> m_sampler;
    std::unique_ptr<QRhiTexture> m_maskTex;
    std::unique_ptr<QRhiSampler> m_linearClampSampler;

    std::unique_ptr<QRhiShaderResourceBindings> m_mainSrb;
    std::map<QString, std::unique_ptr<QRhiGraphicsPipeline>> m_mainPipes;
    std::map<QString, std::unique_ptr<QRhiGraphicsPipeline>> m_imagePipes;
    std::map<QString, std::unique_ptr<QRhiGraphicsPipeline>> m_postFxPipes;
    std::map<QString, std::unique_ptr<ImageLayerGpu>> m_layerImages;
    std::unique_ptr<QRhiShaderResourceBindings> m_postFxSrb;
    std::unique_ptr<QRhiShaderResourceBindings> m_maskSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_maskPipeline;
    std::unique_ptr<QRhiShaderResourceBindings> m_gridSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_gridPipeline;
    std::unique_ptr<QRhiShaderResourceBindings> m_meshSrb;
    std::unique_ptr<QRhiGraphicsPipeline> m_meshPipeline;
    QString m_builtMeshMode;

    // CPU-side caches so detach/float/re-init never loses content.
    bool m_assetsDirty = true;
    bool m_maskDirty = true;
    bool m_meshGpuDirty = false;
    bool m_quadUploaded = false;
    bool m_fallbackUploaded = false;
    std::array<QString, 2> m_texPaths;
    std::array<QString, 2> m_texMetaKey;
    std::array<QImage, 2> m_texImages;
    std::array<bool, 2> m_texUploadPending { false, false };
    QString m_loadedModelPath;
    Mesh3DData m_meshData;

    // Simulation / camera state.
    bool m_playing = true;
    double m_timeSec = 0.0;
    double m_trackProgress = 0.0;
    QString m_cameraMode = QStringLiteral("2d");
    QString m_cameraRig = QStringLiteral("static");
    bool m_orbitEnabled = false;
    bool m_showGrid = true;
    bool m_cleanOutput = false;
    QColor m_accent = QColor(QStringLiteral("#8B5CF6"));

    double m_camYaw = 0.0;
    double m_camPitch = 0.18;
    double m_camZoom = 1.0;
    QPointF m_cursorNorm { 0.5, 0.5 };
    bool m_cursorInside = false;
    bool m_paintingStroke = false;
    bool m_orbitDragging = false;
    QPointF m_lastMousePos;

    // Telemetry.
    double m_fpsAccum = 0.0;
    int m_fpsFrames = 0;
    double m_fps = 60.0;
    double m_frameMs = 16.6;
};
