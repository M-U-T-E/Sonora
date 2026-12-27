#include "RhiViewportWidget.h"
#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "MaskPainter.h"
#include "ShaderBuilder.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMatrix4x4>
#include <QMimeData>
#include <QMouseEvent>
#include <QWheelEvent>
#include <rhi/qrhi.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

void packColor(float out[4], const QColor &c) {
    out[0] = static_cast<float>(c.redF());
    out[1] = static_cast<float>(c.greenF());
    out[2] = static_cast<float>(c.blueF());
    out[3] = static_cast<float>(c.alphaF());
}

void packVec4(float out[4], const QVector4D &v) {
    out[0] = v.x();
    out[1] = v.y();
    out[2] = v.z();
    out[3] = v.w();
}

const float kFullscreenQuad[] = {
    -1.0f, -1.0f, 0.0f, 1.0f,
     1.0f, -1.0f, 1.0f, 1.0f,
    -1.0f,  1.0f, 0.0f, 0.0f,
     1.0f,  1.0f, 1.0f, 0.0f,
};

QString normBlend(const QString &b) {
    const QString l = b.toLower();
    if (l == QLatin1String("additive") || l == QLatin1String("screen")
        || l == QLatin1String("multiply") || l == QLatin1String("difference")) {
        return l;
    }
    return QStringLiteral("normal");
}

} // namespace

RhiViewportWidget::RhiViewportWidget(ShaderBuilder *builder, AudioPipeline *audio,
                                     MaskPainter *mask, LiveBridge *bridge,
                                     QWidget *parent)
    : QRhiWidget(parent),
      m_builder(builder),
      m_audio(audio),
      m_mask(mask),
      m_bridge(bridge) {
    setAcceptDrops(true);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setSampleCount(1);

    m_fullscreenVert = loadQsbFile(QStringLiteral(":/editor_shaders/fullscreen.qsb"));
    m_maskFrag = loadQsbFile(QStringLiteral(":/editor_shaders/mask_stencil.qsb"));
    m_gridFrag = loadQsbFile(QStringLiteral(":/editor_shaders/grid_overlay.qsb"));
    m_imageFrag = loadQsbFile(QStringLiteral(":/editor_shaders/image_layer.qsb"));
    m_postFxFrag = loadQsbFile(QStringLiteral(":/editor_shaders/postfx_overlay.qsb"));
    m_meshVert = loadQsbFile(QStringLiteral(":/editor_shaders/mesh3d.vert.qsb"));
    m_meshFrag = loadQsbFile(QStringLiteral(":/editor_shaders/mesh3d.frag.qsb"));

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::previewReady, this, [this]() {
            reloadMainShader(m_builder->lastCompiledQsbPath());
        });
        connect(m_builder, &ShaderBuilder::assetsChanged, this, &RhiViewportWidget::markAssetsDirty);
        connect(m_builder, &ShaderBuilder::layersChanged, this, [this]() { markAssetsDirty(); });
        connect(m_builder, &ShaderBuilder::modelConfigChanged, this, [this]() { update(); });
        connect(m_builder, &ShaderBuilder::cameraChanged, this, [this]() {
            m_cameraMode = m_builder->cameraMode();
            m_cameraRig = m_builder->cameraRig();
            m_orbitEnabled = m_builder->cameraOrbit();
            update();
        });
        m_cameraMode = m_builder->cameraMode();
        m_cameraRig = m_builder->cameraRig();
        m_orbitEnabled = m_builder->cameraOrbit();
    }
    if (m_mask) {
        connect(m_mask, &MaskPainter::maskChanged, this, &RhiViewportWidget::markMaskDirty);
        connect(m_mask, &MaskPainter::toolChanged, this, [this]() {
            setCursor(m_mask->paintMode() ? Qt::BlankCursor : Qt::ArrowCursor);
            emit cursorMoved();
            update();
        });
    }
}

RhiViewportWidget::~RhiViewportWidget() = default;

QShader RhiViewportWidget::loadQsbFile(const QString &path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return QShader::fromSerialized(f.readAll());
}

void RhiViewportWidget::applyBlendMode(QRhiGraphicsPipeline *pipe, const QString &blendMode) {
    QRhiGraphicsPipeline::TargetBlend blend;
    blend.enable = true;
    const QString m = normBlend(blendMode);
    if (m == QLatin1String("additive")) {
        blend.srcColor = QRhiGraphicsPipeline::One;
        blend.dstColor = QRhiGraphicsPipeline::One;
        blend.opColor = QRhiGraphicsPipeline::Add;
    } else if (m == QLatin1String("screen")) {
        blend.srcColor = QRhiGraphicsPipeline::One;
        blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcColor;
        blend.opColor = QRhiGraphicsPipeline::Add;
    } else if (m == QLatin1String("multiply")) {
        blend.srcColor = QRhiGraphicsPipeline::DstColor;
        blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        blend.opColor = QRhiGraphicsPipeline::Add;
    } else if (m == QLatin1String("difference")) {
        blend.srcColor = QRhiGraphicsPipeline::One;
        blend.dstColor = QRhiGraphicsPipeline::One;
        blend.opColor = QRhiGraphicsPipeline::ReverseSubtract;
    } else {
        blend.srcColor = QRhiGraphicsPipeline::One;
        blend.dstColor = QRhiGraphicsPipeline::OneMinusSrcAlpha;
        blend.opColor = QRhiGraphicsPipeline::Add;
    }
    blend.srcAlpha = QRhiGraphicsPipeline::One;
    blend.dstAlpha = QRhiGraphicsPipeline::OneMinusSrcAlpha;
    blend.opAlpha = QRhiGraphicsPipeline::Add;
    pipe->setTargetBlends({ blend });
}

void RhiViewportWidget::setPlaying(bool playing) { m_playing = playing; }

void RhiViewportWidget::setCameraMode(const QString &mode) {
    m_cameraMode = mode.toLower() == QLatin1String("3d") ? QStringLiteral("3d") : QStringLiteral("2d");
    update();
}

void RhiViewportWidget::setCameraRig(const QString &rig) { m_cameraRig = rig; update(); }
void RhiViewportWidget::setOrbitEnabled(bool enabled) { m_orbitEnabled = enabled; }
void RhiViewportWidget::setShowGrid(bool show) { m_showGrid = show; update(); }
void RhiViewportWidget::setCleanOutput(bool clean) { m_cleanOutput = clean; update(); }
void RhiViewportWidget::setAccentColor(const QColor &c) { if (c.isValid()) m_accent = c; }
void RhiViewportWidget::resetCamera() { m_camYaw = 0.0; m_camPitch = 0.18; m_camZoom = 1.0; update(); }
void RhiViewportWidget::setTrackProgress(double norm) { m_trackProgress = std::clamp(norm, 0.0, 1.0); }

void RhiViewportWidget::tickFrame(double dtSec) {
    const double clampedDt = std::clamp(dtSec, 0.001, 0.1);
    m_timeSec += m_playing ? clampedDt : (clampedDt * 0.22);
    if (m_orbitEnabled && m_cameraMode == QLatin1String("3d") && !m_orbitDragging) {
        m_camYaw += clampedDt * 0.35;
    }
    m_fpsAccum += clampedDt;
    ++m_fpsFrames;
    if (m_fpsAccum >= 0.35) {
        m_fps = static_cast<double>(m_fpsFrames) / m_fpsAccum;
        m_frameMs = (m_fpsAccum / std::max(1, m_fpsFrames)) * 1000.0;
        m_fpsAccum = 0.0;
        m_fpsFrames = 0;
        emit telemetryUpdated(m_fps, m_frameMs);
    }
    update();
}

void RhiViewportWidget::reloadMainShader(const QString &qsbFilePath) {
    if (qsbFilePath.isEmpty()) return;
    QFile f(qsbFilePath);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QByteArray bytes = f.readAll();
    if (!QShader::fromSerialized(bytes).isValid()) {
        if (m_builder) m_builder->logMessage(QStringLiteral("error"), QStringLiteral("Invalid .qsb — keeping last valid shader."));
        return;
    }
    m_pendingMainQsb = bytes;
    m_mainPipelineDirty = true;
    update();
}

void RhiViewportWidget::markAssetsDirty() { m_assetsDirty = true; update(); }
void RhiViewportWidget::markMaskDirty() { m_maskDirty = true; update(); }

bool RhiViewportWidget::saveThumbnailPng(const QString &destPath) const {
    if (destPath.isEmpty()) return false;
    QImage img = grabFramebuffer();
    if (img.isNull()) return false;
    return img.scaled(480, 270, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation).save(destPath, "PNG");
}

void RhiViewportWidget::releaseResources() {
    m_mainPipes.clear();
    m_imagePipes.clear();
    m_postFxPipes.clear();
    m_layerImages.clear();
    m_mainSrb.reset();
    m_postFxSrb.reset();
    m_maskPipeline.reset();
    m_maskSrb.reset();
    m_gridPipeline.reset();
    m_gridSrb.reset();
    m_meshPipeline.reset();
    m_meshSrb.reset();
    m_quadVbo.reset();
    m_mainUbo.reset();
    m_maskUbo.reset();
    m_gridUbo.reset();
    m_postFxUbo.reset();
    m_meshUbo.reset();
    m_meshVbo.reset();
    m_meshTriIbo.reset();
    m_meshLineIbo.reset();
    m_fallbackTex.reset();
    m_tex[0].reset();
    m_tex[1].reset();
    m_sampler[0].reset();
    m_sampler[1].reset();
    m_maskTex.reset();
    m_linearClampSampler.reset();
    m_quadUploaded = false;
    m_fallbackUploaded = false;
    m_mainPipelineDirty = true;
    m_assetsDirty = true;
    m_maskDirty = true;
    m_builtMeshMode.clear();
    if (m_meshData.isValid()) m_meshGpuDirty = true;
    m_rhi = nullptr;
}

void RhiViewportWidget::initialize(QRhiCommandBuffer *) {
    if (m_rhi != rhi()) {
        releaseResources();
        m_rhi = rhi();
    }
    if (!m_rhi) return;
    ensureCommonResources();
    if (!m_activeMainQsb.isEmpty() && m_pendingMainQsb.isEmpty()) m_pendingMainQsb = m_activeMainQsb;
    m_mainPipelineDirty = true;
    rebuildOverlayPipelines();
}

void RhiViewportWidget::ensureCommonResources() {
    if (!m_quadVbo) {
        m_quadVbo.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, sizeof(kFullscreenQuad)));
        m_quadVbo->create();
    }
    if (!m_mainUbo) {
        m_mainUbo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(ShaderUniformBlock)));
        m_mainUbo->create();
    }
    if (!m_maskUbo) {
        m_maskUbo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(MaskUniformBlock)));
        m_maskUbo->create();
    }
    if (!m_gridUbo) {
        m_gridUbo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(GridUniformBlock)));
        m_gridUbo->create();
    }
    if (!m_postFxUbo) {
        m_postFxUbo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(PostFxUniformBlock)));
        m_postFxUbo->create();
    }
    if (!m_meshUbo) {
        m_meshUbo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(MeshUniformBlock)));
        m_meshUbo->create();
    }
    if (!m_linearClampSampler) {
        m_linearClampSampler.reset(m_rhi->newSampler(QRhiSampler::Linear, QRhiSampler::Linear, QRhiSampler::None,
                                                     QRhiSampler::ClampToEdge, QRhiSampler::ClampToEdge));
        m_linearClampSampler->create();
    }
    if (!m_fallbackTex) {
        m_fallbackTex.reset(m_rhi->newTexture(QRhiTexture::RGBA8, QSize(1, 1), 1));
        m_fallbackTex->create();
        m_fallbackUploaded = false;
    }
    if (!m_maskTex) {
        m_maskTex.reset(m_rhi->newTexture(QRhiTexture::RGBA8, QSize(MaskPainter::kMaskSize, MaskPainter::kMaskSize), 1));
        m_maskTex->create();
        m_maskDirty = true;
    }
}

void RhiViewportWidget::rebuildOverlayPipelines() {
    if (!m_rhi || !renderTarget() || !m_fullscreenVert.isValid()) return;
    QRhiVertexInputLayout quadLayout;
    quadLayout.setBindings({ { 4 * sizeof(float) } });
    quadLayout.setAttributes({
        { 0, 0, QRhiVertexInputAttribute::Float2, 0 },
        { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) },
    });

    if (!m_maskPipeline && m_maskFrag.isValid()) {
        m_maskSrb.reset(m_rhi->newShaderResourceBindings());
        m_maskSrb->setBindings({
            QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_maskUbo.get()),
            QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_maskTex.get(), m_linearClampSampler.get()),
        });
        m_maskSrb->create();
        m_maskPipeline.reset(m_rhi->newGraphicsPipeline());
        m_maskPipeline->setShaderStages({ { QRhiShaderStage::Vertex, m_fullscreenVert }, { QRhiShaderStage::Fragment, m_maskFrag } });
        m_maskPipeline->setVertexInputLayout(quadLayout);
        m_maskPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
        applyBlendMode(m_maskPipeline.get(), QStringLiteral("normal"));
        m_maskPipeline->setShaderResourceBindings(m_maskSrb.get());
        m_maskPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
        m_maskPipeline->setSampleCount(sampleCount());
        m_maskPipeline->create();
    }

    if (!m_gridPipeline && m_gridFrag.isValid()) {
        m_gridSrb.reset(m_rhi->newShaderResourceBindings());
        m_gridSrb->setBindings({
            QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_gridUbo.get()),
        });
        m_gridSrb->create();
        m_gridPipeline.reset(m_rhi->newGraphicsPipeline());
        m_gridPipeline->setShaderStages({ { QRhiShaderStage::Vertex, m_fullscreenVert }, { QRhiShaderStage::Fragment, m_gridFrag } });
        m_gridPipeline->setVertexInputLayout(quadLayout);
        m_gridPipeline->setTopology(QRhiGraphicsPipeline::TriangleStrip);
        applyBlendMode(m_gridPipeline.get(), QStringLiteral("normal"));
        m_gridPipeline->setShaderResourceBindings(m_gridSrb.get());
        m_gridPipeline->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
        m_gridPipeline->setSampleCount(sampleCount());
        m_gridPipeline->create();
    }

    if (!m_postFxSrb && m_postFxFrag.isValid()) {
        m_postFxSrb.reset(m_rhi->newShaderResourceBindings());
        m_postFxSrb->setBindings({
            QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_postFxUbo.get()),
        });
        m_postFxSrb->create();
    }
}

void RhiViewportWidget::ensureImagePipelineForBlend(const QString &blendMode) {
    const QString b = normBlend(blendMode);
    if (m_imagePipes.count(b) || !m_rhi || !renderTarget() || !m_imageFrag.isValid() || !m_fullscreenVert.isValid()) return;

    auto tmpSrb = std::unique_ptr<QRhiShaderResourceBindings>(m_rhi->newShaderResourceBindings());
    tmpSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_maskUbo.get()),
        QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, m_fallbackTex.get(), m_linearClampSampler.get()),
    });
    tmpSrb->create();

    QRhiVertexInputLayout quadLayout;
    quadLayout.setBindings({ { 4 * sizeof(float) } });
    quadLayout.setAttributes({ { 0, 0, QRhiVertexInputAttribute::Float2, 0 }, { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) } });

    auto pipe = std::unique_ptr<QRhiGraphicsPipeline>(m_rhi->newGraphicsPipeline());
    pipe->setShaderStages({ { QRhiShaderStage::Vertex, m_fullscreenVert }, { QRhiShaderStage::Fragment, m_imageFrag } });
    pipe->setVertexInputLayout(quadLayout);
    pipe->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    applyBlendMode(pipe.get(), b);
    pipe->setShaderResourceBindings(tmpSrb.get());
    pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    pipe->setSampleCount(sampleCount());
    if (pipe->create()) m_imagePipes.emplace(b, std::move(pipe));
}

void RhiViewportWidget::ensurePostFxPipelineForBlend(const QString &blendMode) {
    const QString b = normBlend(blendMode);
    if (m_postFxPipes.count(b) || !m_rhi || !renderTarget() || !m_postFxFrag.isValid() || !m_postFxSrb) return;

    QRhiVertexInputLayout quadLayout;
    quadLayout.setBindings({ { 4 * sizeof(float) } });
    quadLayout.setAttributes({ { 0, 0, QRhiVertexInputAttribute::Float2, 0 }, { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) } });

    auto pipe = std::unique_ptr<QRhiGraphicsPipeline>(m_rhi->newGraphicsPipeline());
    pipe->setShaderStages({ { QRhiShaderStage::Vertex, m_fullscreenVert }, { QRhiShaderStage::Fragment, m_postFxFrag } });
    pipe->setVertexInputLayout(quadLayout);
    pipe->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    applyBlendMode(pipe.get(), b);
    pipe->setShaderResourceBindings(m_postFxSrb.get());
    pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    pipe->setSampleCount(sampleCount());
    if (pipe->create()) m_postFxPipes.emplace(b, std::move(pipe));
}

void RhiViewportWidget::rebuildMainPipelineForBlend(const QString &blendMode) {
    if (!m_rhi || !renderTarget() || !m_fullscreenVert.isValid() || !m_mainFrag.isValid() || !m_mainSrb) return;
    const QString b = normBlend(blendMode);
    if (m_mainPipes.count(b)) return;

    QRhiVertexInputLayout quadLayout;
    quadLayout.setBindings({ { 4 * sizeof(float) } });
    quadLayout.setAttributes({
        { 0, 0, QRhiVertexInputAttribute::Float2, 0 },
        { 0, 1, QRhiVertexInputAttribute::Float2, 2 * sizeof(float) },
    });
    auto pipe = std::unique_ptr<QRhiGraphicsPipeline>(m_rhi->newGraphicsPipeline());
    pipe->setShaderStages({ { QRhiShaderStage::Vertex, m_fullscreenVert }, { QRhiShaderStage::Fragment, m_mainFrag } });
    pipe->setVertexInputLayout(quadLayout);
    pipe->setTopology(QRhiGraphicsPipeline::TriangleStrip);
    applyBlendMode(pipe.get(), b);
    pipe->setShaderResourceBindings(m_mainSrb.get());
    pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    pipe->setSampleCount(sampleCount());
    if (pipe->create()) {
        m_mainPipes.emplace(b, std::move(pipe));
    } else if (m_builder) {
        m_builder->logMessage(QStringLiteral("error"), QStringLiteral("GPU pipeline build failed for blend '%1' — keeping previous shader.").arg(b));
    }
}

void RhiViewportWidget::rebuildMeshPipeline() {
    if (!m_rhi || !renderTarget() || !m_meshVert.isValid() || !m_meshFrag.isValid() || !m_builder) return;
    const QString mode = m_builder->modelCfg().renderMode.toLower();
    if (m_meshPipeline && m_builtMeshMode == mode) return;

    m_meshSrb.reset(m_rhi->newShaderResourceBindings());
    m_meshSrb->setBindings({
        QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_meshUbo.get()),
    });
    if (!m_meshSrb->create()) return;

    QRhiVertexInputLayout layout;
    layout.setBindings({ { sizeof(Mesh3DData::Vertex) } });
    layout.setAttributes({
        { 0, 0, QRhiVertexInputAttribute::Float3, 0 },
        { 0, 1, QRhiVertexInputAttribute::Float3, 3 * sizeof(float) },
    });

    auto pipe = std::unique_ptr<QRhiGraphicsPipeline>(m_rhi->newGraphicsPipeline());
    pipe->setShaderStages({ { QRhiShaderStage::Vertex, m_meshVert }, { QRhiShaderStage::Fragment, m_meshFrag } });
    pipe->setVertexInputLayout(layout);
    pipe->setCullMode(QRhiGraphicsPipeline::None);
    pipe->setDepthTest(true);
    pipe->setDepthWrite(mode == QLatin1String("solid"));
    applyBlendMode(pipe.get(), QStringLiteral("normal"));
    if (mode == QLatin1String("wireframe")) pipe->setTopology(QRhiGraphicsPipeline::Lines);
    else if (mode == QLatin1String("points")) pipe->setTopology(QRhiGraphicsPipeline::Points);
    else pipe->setTopology(QRhiGraphicsPipeline::Triangles);

    pipe->setShaderResourceBindings(m_meshSrb.get());
    pipe->setRenderPassDescriptor(renderTarget()->renderPassDescriptor());
    pipe->setSampleCount(sampleCount());
    if (pipe->create()) {
        m_meshPipeline = std::move(pipe);
        m_builtMeshMode = mode;
    }
}

void RhiViewportWidget::refreshTextureSlots(QRhiResourceUpdateBatch *rub) {
    if (!m_builder || !m_rhi) return;
    bool bindingChanged = false;

    if (m_assetsDirty) {
        m_assetsDirty = false;
        for (int i = 0; i < 2; ++i) {
            const QString path = m_builder->activeTexturePath(i);
            const auto *asset = m_builder->activeTextureAsset(i);
            const QString wrap = asset ? asset->wrapMode : QStringLiteral("clamp");
            const QString filt = asset ? asset->filterMode : QStringLiteral("linear");
            const bool mip = asset ? asset->mipmaps : false;
            const QString metaKey = QStringLiteral("%1|%2|%3").arg(wrap, filt, mip ? "1" : "0");

            if (path != m_texPaths[i]) {
                m_texPaths[i] = path;
                if (!path.isEmpty() && QFileInfo::exists(path)) {
                    QImage img(path);
                    m_texImages[i] = img.isNull() ? QImage() : img.convertToFormat(QImage::Format_RGBA8888);
                } else {
                    m_texImages[i] = QImage();
                }
                m_texUploadPending[i] = true;
                m_texMetaKey[i].clear();
            }
            if (metaKey != m_texMetaKey[i]) {
                m_texMetaKey[i] = metaKey;
                const auto fMode = (filt == QLatin1String("nearest")) ? QRhiSampler::Nearest : QRhiSampler::Linear;
                const auto wMode = (wrap == QLatin1String("repeat")) ? QRhiSampler::Repeat : QRhiSampler::ClampToEdge;
                m_sampler[i].reset(m_rhi->newSampler(fMode, fMode, mip ? QRhiSampler::Linear : QRhiSampler::None, wMode, wMode));
                m_sampler[i]->create();
                bindingChanged = true;
            }
        }

        const QString modelPath = m_builder->activeModelPath();
        if (modelPath != m_loadedModelPath) {
            m_loadedModelPath = modelPath;
            if (modelPath.isEmpty()) {
                m_meshData.clear();
                m_meshVbo.reset();
                m_meshTriIbo.reset();
                m_meshLineIbo.reset();
                m_meshGpuDirty = false;
            } else if (m_meshData.loadFromFile(modelPath)) {
                m_meshGpuDirty = true;
            } else {
                m_builder->logMessage(QStringLiteral("error"), QStringLiteral("3D Model: %1").arg(m_meshData.error));
            }
        }
    }

    for (int i = 0; i < 2; ++i) {
        if (!m_texUploadPending[i]) continue;
        m_texUploadPending[i] = false;
        if (m_texImages[i].isNull()) {
            if (m_tex[i]) { m_tex[i].reset(); bindingChanged = true; }
            continue;
        }
        const auto *asset = m_builder->activeTextureAsset(i);
        const bool wantMip = asset && asset->mipmaps;
        const auto flags = wantMip ? QRhiTexture::MipMapped | QRhiTexture::UsedWithGenerateMips : QRhiTexture::Flags();
        m_tex[i].reset(m_rhi->newTexture(QRhiTexture::RGBA8, m_texImages[i].size(), 1, flags));
        if (m_tex[i]->create()) {
            rub->uploadTexture(m_tex[i].get(), QRhiTextureUploadDescription({ 0, 0, QRhiTextureSubresourceUploadDescription(m_texImages[i]) }));
            if (wantMip) rub->generateMips(m_tex[i].get());
            bindingChanged = true;
        }
    }

    if (bindingChanged && !m_activeMainQsb.isEmpty()) {
        m_pendingMainQsb = m_activeMainQsb;
        m_mainPipelineDirty = true;
    }
}

void RhiViewportWidget::refreshLayerImages(QRhiResourceUpdateBatch *rub) {
    if (!m_builder || !m_rhi) return;
    for (const auto &l : m_builder->layerDefs()) {
        if (l.type != QLatin1String("image")) continue;
        const QString path = !l.assetRef.isEmpty() ? m_builder->resolveAssetPath(l.assetRef) : m_builder->activeTexturePath(0);
        if (path.isEmpty()) continue;

        auto &entry = m_layerImages[l.id];
        if (!entry) entry = std::make_unique<ImageLayerGpu>();
        if (entry->path != path) {
            entry->path = path;
            QImage img(path);
            entry->cpuImg = img.isNull() ? QImage() : img.convertToFormat(QImage::Format_RGBA8888);
            entry->uploadPending = true;
        }
        if (!entry->ubo) {
            entry->ubo.reset(m_rhi->newBuffer(QRhiBuffer::Dynamic, QRhiBuffer::UniformBuffer, sizeof(ImageLayerUniformBlock)));
            entry->ubo->create();
        }
        if (entry->uploadPending && !entry->cpuImg.isNull()) {
            entry->uploadPending = false;
            entry->tex.reset(m_rhi->newTexture(QRhiTexture::RGBA8, entry->cpuImg.size(), 1));
            if (entry->tex->create()) {
                rub->uploadTexture(entry->tex.get(), QRhiTextureUploadDescription({ 0, 0, QRhiTextureSubresourceUploadDescription(entry->cpuImg) }));
                entry->srb.reset(m_rhi->newShaderResourceBindings());
                entry->srb->setBindings({
                    QRhiShaderResourceBinding::uniformBuffer(0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, entry->ubo.get()),
                    QRhiShaderResourceBinding::sampledTexture(1, QRhiShaderResourceBinding::FragmentStage, entry->tex.get(), m_linearClampSampler.get()),
                });
                entry->srb->create();
            }
        }
    }
}

void RhiViewportWidget::refreshMeshBuffers(QRhiResourceUpdateBatch *rub) {
    if (!m_meshGpuDirty || !m_meshData.isValid() || !m_rhi) return;
    m_meshGpuDirty = false;
    m_meshVbo.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::VertexBuffer, static_cast<quint32>(m_meshData.vertices.size() * sizeof(Mesh3DData::Vertex))));
    m_meshVbo->create();
    rub->uploadStaticBuffer(m_meshVbo.get(), m_meshData.vertices.data());
    m_meshTriIbo.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, static_cast<quint32>(m_meshData.triIndices.size() * sizeof(uint32_t))));
    m_meshTriIbo->create();
    rub->uploadStaticBuffer(m_meshTriIbo.get(), m_meshData.triIndices.data());
    if (!m_meshData.lineIndices.empty()) {
        m_meshLineIbo.reset(m_rhi->newBuffer(QRhiBuffer::Immutable, QRhiBuffer::IndexBuffer, static_cast<quint32>(m_meshData.lineIndices.size() * sizeof(uint32_t))));
        m_meshLineIbo->create();
        rub->uploadStaticBuffer(m_meshLineIbo.get(), m_meshData.lineIndices.data());
    }
}

void RhiViewportWidget::refreshMaskTexture(QRhiResourceUpdateBatch *rub) {
    if (!m_maskDirty || !m_mask || !m_maskTex) return;
    m_maskDirty = false;
    const QImage rgba = m_mask->imagePtr()->convertToFormat(QImage::Format_RGBA8888);
    if (!rgba.isNull()) {
        rub->uploadTexture(m_maskTex.get(), QRhiTextureUploadDescription({ 0, 0, QRhiTextureSubresourceUploadDescription(rgba) }));
    }
}

void RhiViewportWidget::render(QRhiCommandBuffer *cb) {
    if (!m_rhi || !renderTarget() || !m_builder || !m_audio) return;
    QRhiResourceUpdateBatch *rub = m_rhi->nextResourceUpdateBatch();

    if (!m_fallbackUploaded && m_fallbackTex) {
        QImage px(1, 1, QImage::Format_RGBA8888);
        px.fill(QColor(18, 22, 32, 255));
        rub->uploadTexture(m_fallbackTex.get(), QRhiTextureUploadDescription({ 0, 0, QRhiTextureSubresourceUploadDescription(px) }));
        m_fallbackUploaded = true;
    }
    if (!m_quadUploaded && m_quadVbo) {
        rub->uploadStaticBuffer(m_quadVbo.get(), kFullscreenQuad);
        m_quadUploaded = true;
    }

    refreshTextureSlots(rub);
    refreshLayerImages(rub);
    refreshMeshBuffers(rub);
    refreshMaskTexture(rub);

    if (m_mainPipelineDirty && !m_pendingMainQsb.isEmpty()) {
        m_mainPipelineDirty = false;
        const QShader candidate = QShader::fromSerialized(m_pendingMainQsb);
        if (candidate.isValid()) {
            QVector<QRhiShaderResourceBinding> bindings;
            bindings.append(QRhiShaderResourceBinding::uniformBuffer(
                0, QRhiShaderResourceBinding::VertexStage | QRhiShaderResourceBinding::FragmentStage, m_mainUbo.get()));
            for (const auto &sv : candidate.description().combinedImageSamplers()) {
                if (sv.binding == 1 || sv.binding == 2) {
                    const int slot = sv.binding - 1;
                    bindings.append(QRhiShaderResourceBinding::sampledTexture(
                        sv.binding, QRhiShaderResourceBinding::FragmentStage,
                        m_tex[slot] ? m_tex[slot].get() : m_fallbackTex.get(),
                        m_sampler[slot] ? m_sampler[slot].get() : m_linearClampSampler.get()));
                }
            }
            auto newSrb = std::unique_ptr<QRhiShaderResourceBindings>(m_rhi->newShaderResourceBindings());
            newSrb->setBindings(bindings.cbegin(), bindings.cend());
            if (newSrb->create()) {
                m_mainFrag = candidate;
                m_mainSrb = std::move(newSrb);
                m_mainPipes.clear();
                m_activeMainQsb = m_pendingMainQsb;
                m_pendingMainQsb.clear();
            }
        }
    }

    const QSize outSize = renderTarget()->pixelSize();
    const float w = std::max(1.0f, static_cast<float>(outSize.width()));
    const float h = std::max(1.0f, static_cast<float>(outSize.height()));
    QMatrix4x4 quadMat = m_rhi->clipSpaceCorrMatrix();

    const double bass = m_audio->bass();
    const double mid = m_audio->mid();
    const double high = m_audio->high();
    const double beat = m_audio->beat();
    double rigYaw = m_camYaw;
    double rigPitch = m_camPitch;
    double rigFov = 45.0 / std::clamp(m_camZoom, 0.35, 3.0);
    double shakeX = 0.0, shakeY = 0.0;

    if (m_cameraRig == QLatin1String("slow_orbit")) { rigYaw += m_timeSec * 0.25; rigPitch += std::sin(m_timeSec * 0.32) * 0.08; }
    else if (m_cameraRig == QLatin1String("audio_shake")) { shakeX = std::sin(m_timeSec * 37.0) * beat * 0.04; shakeY = std::cos(m_timeSec * 29.0) * beat * 0.04; }
    else if (m_cameraRig == QLatin1String("bass_fov_punch")) { rigFov = std::max(24.0, rigFov - bass * 9.0); }
    else if (m_cameraRig == QLatin1String("mouse_parallax")) { rigYaw += (m_cursorNorm.x() - 0.5) * 0.55; rigPitch += (m_cursorNorm.y() - 0.5) * 0.35; }

    // Determine visible shader opacity & prepare shared uniforms
    const auto &layers = m_builder->layerDefs();
    float shaderOpacity = 1.0f;
    for (const auto &l : layers) {
        if (l.type == QLatin1String("shader") && l.visible) {
            shaderOpacity = static_cast<float>(l.opacity);
            rebuildMainPipelineForBlend(l.blendMode);
        } else if (l.type == QLatin1String("image") && l.visible) {
            ensureImagePipelineForBlend(l.blendMode);
        } else if ((l.type == QLatin1String("fx") || l.type == QLatin1String("postfx")) && l.visible) {
            ensurePostFxPipelineForBlend(l.blendMode);
        }
    }

    ShaderUniformBlock u{};
    std::memcpy(u.qt_Matrix, quadMat.constData(), sizeof(u.qt_Matrix));
    u.qt_Opacity = shaderOpacity;
    u.uTime = static_cast<float>(m_timeSec);
    u.uBeat = static_cast<float>(beat);
    u.uBass = static_cast<float>(bass);
    u.uMid = static_cast<float>(mid);
    u.uTreble = static_cast<float>(high);
    u.uResolution[0] = w;
    u.uResolution[1] = h;
    const float hue = m_accent.hslHueF() >= 0.0f ? m_accent.hslHueF() : 0.72f;
    const QColor sec = QColor::fromHslF(std::fmod(hue + 0.14f, 1.0f),
                                        std::clamp(m_accent.hslSaturationF(), 0.4f, 1.0f),
                                        std::clamp(m_accent.lightnessF() + 0.05f, 0.35f, 0.72f));
    packColor(u.uAccent, m_accent);
    packColor(u.uSecondary, sec);
    packColor(u.uBgColor, QColor(11, 13, 18, 255));
    for (int i = 0; i < 8; ++i) packVec4(u.uP[i], m_builder->modulatedParamBank(i, m_timeSec, bass, mid, high));
    for (int i = 0; i < 4; ++i) packColor(u.uColor[i], m_builder->colorSlot(i));
    packVec4(u.uBands[0], m_audio->bands0()); packVec4(u.uBands[1], m_audio->bands1());
    packVec4(u.uBands[2], m_audio->bands2()); packVec4(u.uBands[3], m_audio->bands3());
    packVec4(u.uBands[4], m_audio->bands4()); packVec4(u.uBands[5], m_audio->bands5());
    packVec4(u.uBands[6], m_audio->bands6()); packVec4(u.uBands[7], m_audio->bands7());
    rub->updateDynamicBuffer(m_mainUbo.get(), 0, sizeof(u), &u);

    // Prepare image cutout layer UBOs
    for (const auto &l : layers) {
        if (l.type != QLatin1String("image") || !l.visible) continue;
        auto it = m_layerImages.find(l.id);
        if (it != m_layerImages.end() && it->second->ubo) {
            ImageLayerUniformBlock iu{};
            std::memcpy(iu.qt_Matrix, quadMat.constData(), sizeof(iu.qt_Matrix));
            iu.uOpacity = static_cast<float>(l.opacity);
            rub->updateDynamicBuffer(it->second->ubo.get(), 0, sizeof(iu), &iu);
        }
    }

    // Prepare mesh UBO if any visible model3d layer (or default model without explicit hidden model3d layer)
    bool hasExplicitModelLayer = false;
    bool visibleModelLayer = false;
    float modelLayerOpacity = 1.0f;
    for (const auto &l : layers) {
        if (l.type == QLatin1String("model3d")) {
            hasExplicitModelLayer = true;
            if (l.visible) { visibleModelLayer = true; modelLayerOpacity = static_cast<float>(l.opacity); }
        }
    }
    const bool drawMesh = m_meshData.isValid() && m_meshVbo && m_meshTriIbo && (!hasExplicitModelLayer || visibleModelLayer);
    if (drawMesh) {
        rebuildMeshPipeline();
        const auto &cfg = m_builder->modelCfg();
        QMatrix4x4 proj = m_rhi->clipSpaceCorrMatrix();
        proj.perspective(static_cast<float>(rigFov), w / h, 0.1f, 40.0f);
        QMatrix4x4 view;
        view.translate(static_cast<float>(cfg.posX * 1.4 + shakeX), static_cast<float>(cfg.posY * 1.0 + shakeY), -3.1f);
        QMatrix4x4 model;
        const float pulseScale = static_cast<float>(cfg.scale * (1.0 + (beat * 0.14 + bass * 0.12) * cfg.audioPulse));
        model.rotate(static_cast<float>((cfg.tiltX + rigPitch) * 57.2958), 1.0f, 0.0f, 0.0f);
        model.rotate(static_cast<float>(m_timeSec * cfg.spinSpeed * 57.2958 + rigYaw * 57.2958), 0.0f, 1.0f, 0.0f);
        model.scale(pulseScale);
        const QMatrix4x4 mvp = proj * view * model;
        MeshUniformBlock mb{};
        std::memcpy(mb.uMvp, mvp.constData(), sizeof(mb.uMvp));
        std::memcpy(mb.uModel, model.constData(), sizeof(mb.uModel));
        packColor(mb.uPrimary, QColor(cfg.primaryColor));
        packColor(mb.uSecondary, QColor(cfg.secondaryColor));
        const QString rm = cfg.renderMode.toLower();
        mb.uParams[0] = (rm == QLatin1String("solid")) ? 1.0f : ((rm == QLatin1String("wireframe")) ? 2.0f : ((rm == QLatin1String("points")) ? 3.0f : 0.0f));
        mb.uParams[1] = static_cast<float>(cfg.opacity) * modelLayerOpacity;
        mb.uParams[2] = static_cast<float>(m_timeSec);
        mb.uParams[3] = static_cast<float>(std::clamp(bass * 0.6 + beat * 0.5, 0.0, 1.0));
        rub->updateDynamicBuffer(m_meshUbo.get(), 0, sizeof(mb), &mb);
    }

    // Prepare post-FX overlay UBO (updates last active fx layer params before draw)
    int activeFxMode = -1;
    float activeFxOp = 0.0f;
    QString activeFxBlend = QStringLiteral("normal");
    for (const auto &l : layers) {
        if ((l.type == QLatin1String("fx") || l.type == QLatin1String("postfx")) && l.visible) {
            const int mode = l.properties.value(QStringLiteral("overlayMode")).toInt(-1);
            if (mode >= 0) {
                activeFxMode = mode;
                activeFxOp = static_cast<float>(l.opacity);
                activeFxBlend = normBlend(l.blendMode);
            }
        }
    }
    if (activeFxMode >= 0) {
        PostFxUniformBlock fu{};
        std::memcpy(fu.qt_Matrix, quadMat.constData(), sizeof(fu.qt_Matrix));
        fu.uResolution[0] = w;
        fu.uResolution[1] = h;
        fu.uTime = static_cast<float>(m_timeSec);
        fu.uBeat = static_cast<float>(beat);
        fu.uOpacity = activeFxOp;
        fu.uMode = static_cast<float>(activeFxMode);
        fu.uBass = static_cast<float>(bass);
        rub->updateDynamicBuffer(m_postFxUbo.get(), 0, sizeof(fu), &fu);
    }

    if (m_mask && m_maskPipeline) {
        MaskUniformBlock mu{};
        std::memcpy(mu.qt_Matrix, quadMat.constData(), sizeof(mu.qt_Matrix));
        mu.qt_Opacity = 1.0f;
        mu.uInvert = m_mask->invertMask() ? 1.0f : 0.0f;
        mu.uRubylith = (m_mask->paintMode() && !m_cleanOutput) ? 1.0f : 0.0f;
        rub->updateDynamicBuffer(m_maskUbo.get(), 0, sizeof(mu), &mu);
    }

    if (m_showGrid && !m_cleanOutput && m_gridPipeline) {
        GridUniformBlock gu{};
        std::memcpy(gu.qt_Matrix, quadMat.constData(), sizeof(gu.qt_Matrix));
        gu.uResolution[0] = w; gu.uResolution[1] = h;
        gu.uIs3D = (m_cameraMode == QLatin1String("3d")) ? 1.0f : 0.0f;
        gu.uAlpha = 1.0f; gu.uPitch = static_cast<float>(rigPitch); gu.uYaw = static_cast<float>(rigYaw);
        rub->updateDynamicBuffer(m_gridUbo.get(), 0, sizeof(gu), &gu);
    }

    // ---- RENDER PASS: Honor actual Layer Stack order, visibility, opacity & blendMode ----
    cb->beginPass(renderTarget(), QColor(11, 13, 18, 255), { 1.0f, 0 }, rub);
    cb->setViewport(QRhiViewport(0, 0, w, h));
    const QRhiCommandBuffer::VertexInput vbufBinding(m_quadVbo.get(), 0);

    bool drewImplicitMesh = false;
    for (const auto &l : layers) {
        if (!l.visible) continue;
        if (l.type == QLatin1String("shader") && m_mainSrb) {
            auto it = m_mainPipes.find(normBlend(l.blendMode));
            if (it != m_mainPipes.end() && it->second) {
                cb->setGraphicsPipeline(it->second.get());
                cb->setShaderResources(m_mainSrb.get());
                cb->setVertexInput(0, 1, &vbufBinding);
                cb->draw(4);
            }
        } else if (l.type == QLatin1String("image")) {
            auto imgIt = m_layerImages.find(l.id);
            auto pipeIt = m_imagePipes.find(normBlend(l.blendMode));
            if (imgIt != m_layerImages.end() && imgIt->second->srb && pipeIt != m_imagePipes.end() && pipeIt->second) {
                cb->setGraphicsPipeline(pipeIt->second.get());
                cb->setShaderResources(imgIt->second->srb.get());
                cb->setVertexInput(0, 1, &vbufBinding);
                cb->draw(4);
            }
        } else if (l.type == QLatin1String("model3d") && drawMesh && m_meshPipeline && m_meshSrb) {
            cb->setGraphicsPipeline(m_meshPipeline.get());
            cb->setShaderResources(m_meshSrb.get());
            const QRhiCommandBuffer::VertexInput mv(m_meshVbo.get(), 0);
            if (m_builtMeshMode == QLatin1String("wireframe") && m_meshLineIbo) {
                cb->setVertexInput(0, 1, &mv, m_meshLineIbo.get(), 0, QRhiCommandBuffer::IndexUInt32);
                cb->drawIndexed(static_cast<quint32>(m_meshData.lineIndices.size()));
            } else if (m_builtMeshMode == QLatin1String("points")) {
                cb->setVertexInput(0, 1, &mv);
                cb->draw(static_cast<quint32>(m_meshData.vertices.size()));
            } else {
                cb->setVertexInput(0, 1, &mv, m_meshTriIbo.get(), 0, QRhiCommandBuffer::IndexUInt32);
                cb->drawIndexed(static_cast<quint32>(m_meshData.triIndices.size()));
            }
            drewImplicitMesh = true;
        }
    }

    // Legacy active model fallback if no explicit model3d layer row exists yet
    if (!hasExplicitModelLayer && drawMesh && !drewImplicitMesh && m_meshPipeline && m_meshSrb) {
        cb->setGraphicsPipeline(m_meshPipeline.get());
        cb->setShaderResources(m_meshSrb.get());
        const QRhiCommandBuffer::VertexInput mv(m_meshVbo.get(), 0);
        if (m_builtMeshMode == QLatin1String("wireframe") && m_meshLineIbo) {
            cb->setVertexInput(0, 1, &mv, m_meshLineIbo.get(), 0, QRhiCommandBuffer::IndexUInt32);
            cb->drawIndexed(static_cast<quint32>(m_meshData.lineIndices.size()));
        } else if (m_builtMeshMode == QLatin1String("points")) {
            cb->setVertexInput(0, 1, &mv);
            cb->draw(static_cast<quint32>(m_meshData.vertices.size()));
        } else {
            cb->setVertexInput(0, 1, &mv, m_meshTriIbo.get(), 0, QRhiCommandBuffer::IndexUInt32);
            cb->drawIndexed(static_cast<quint32>(m_meshData.triIndices.size()));
        }
    }

    // Post-FX GPU overlay pass
    if (activeFxMode >= 0 && m_postFxSrb) {
        auto pipeIt = m_postFxPipes.find(activeFxBlend);
        if (pipeIt != m_postFxPipes.end() && pipeIt->second) {
            cb->setGraphicsPipeline(pipeIt->second.get());
            cb->setShaderResources(m_postFxSrb.get());
            cb->setVertexInput(0, 1, &vbufBinding);
            cb->draw(4);
        }
    }

    // Per-layer mask stencil / rubylith overlay pass
    if (m_mask && m_mask->hasActiveMask() && m_maskPipeline && m_maskSrb) {
        cb->setGraphicsPipeline(m_maskPipeline.get());
        cb->setShaderResources(m_maskSrb.get());
        cb->setVertexInput(0, 1, &vbufBinding);
        cb->draw(4);
    }

    // Subtle studio grid overlay (hidden in Clean Output)
    if (m_showGrid && !m_cleanOutput && m_gridPipeline && m_gridSrb) {
        cb->setGraphicsPipeline(m_gridPipeline.get());
        cb->setShaderResources(m_gridSrb.get());
        cb->setVertexInput(0, 1, &vbufBinding);
        cb->draw(4);
    }
    cb->endPass();
}

void RhiViewportWidget::mousePressEvent(QMouseEvent *e) {
    if (!m_builder) return;
    const double nx = std::clamp(e->position().x() / std::max(1.0, static_cast<double>(width())), 0.0, 1.0);
    const double ny = std::clamp(e->position().y() / std::max(1.0, static_cast<double>(height())), 0.0, 1.0);
    m_cursorNorm = QPointF(nx, ny);
    m_lastMousePos = e->position();

    if (e->button() == Qt::LeftButton && m_mask && m_mask->paintMode()) {
        m_paintingStroke = true;
        m_builder->beginEditGesture(m_mask->eraserMode() ? QStringLiteral("Erase Mask") : QStringLiteral("Paint Mask"));
        m_mask->paintAt(nx, ny);
        e->accept();
        return;
    }
    if ((e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton || e->button() == Qt::RightButton)
        && m_cameraMode == QLatin1String("3d")) {
        m_orbitDragging = true;
        e->accept();
        return;
    }
    QRhiWidget::mousePressEvent(e);
}

void RhiViewportWidget::mouseMoveEvent(QMouseEvent *e) {
    const double nx = std::clamp(e->position().x() / std::max(1.0, static_cast<double>(width())), 0.0, 1.0);
    const double ny = std::clamp(e->position().y() / std::max(1.0, static_cast<double>(height())), 0.0, 1.0);
    m_cursorNorm = QPointF(nx, ny);
    m_cursorInside = true;

    if (m_paintingStroke && m_mask) {
        m_mask->paintAt(nx, ny);
        emit cursorMoved();
        e->accept();
        return;
    }
    if (m_orbitDragging) {
        const QPointF delta = e->position() - m_lastMousePos;
        m_lastMousePos = e->position();
        m_camYaw += delta.x() * 0.008;
        m_camPitch = std::clamp(m_camPitch + delta.y() * 0.006, -1.2, 1.2);
        update();
        e->accept();
        return;
    }
    if (m_mask && m_mask->paintMode()) emit cursorMoved();
    QRhiWidget::mouseMoveEvent(e);
}

void RhiViewportWidget::mouseReleaseEvent(QMouseEvent *e) {
    if (m_paintingStroke && e->button() == Qt::LeftButton) {
        m_paintingStroke = false;
        if (m_mask && m_builder) {
            const QString outPath = m_builder->maskOutputPath(m_builder->selectedLayerId());
            if (!outPath.isEmpty() && m_mask->saveMaskPng(outPath)) {
                m_builder->registerSavedMask(m_builder->selectedLayerId(), outPath);
            }
            m_builder->syncActiveMaskBufferToLayer();
            m_builder->endEditGesture();
        }
        e->accept();
        return;
    }
    if (m_orbitDragging) { m_orbitDragging = false; e->accept(); return; }
    QRhiWidget::mouseReleaseEvent(e);
}

void RhiViewportWidget::mouseDoubleClickEvent(QMouseEvent *e) {
    if (e->button() == Qt::LeftButton && (!m_mask || !m_mask->paintMode())) {
        emit doubleClicked();
        e->accept();
        return;
    }
    QRhiWidget::mouseDoubleClickEvent(e);
}

void RhiViewportWidget::wheelEvent(QWheelEvent *e) {
    if (m_mask && m_mask->paintMode() && (e->modifiers() & Qt::ControlModifier)) {
        m_mask->setBrushSize(m_mask->brushSize() + (e->angleDelta().y() > 0 ? 0.015 : -0.015));
        emit cursorMoved();
        e->accept();
        return;
    }
    m_camZoom = std::clamp(m_camZoom * (e->angleDelta().y() > 0 ? 1.1 : 0.91), 0.35, 3.0);
    update();
    e->accept();
}

void RhiViewportWidget::leaveEvent(QEvent *e) {
    m_cursorInside = false;
    emit cursorMoved();
    QRhiWidget::leaveEvent(e);
}

void RhiViewportWidget::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasUrls() || e->mimeData()->hasFormat(QStringLiteral("application/x-sonora-asset"))) {
        e->acceptProposedAction();
    }
}

void RhiViewportWidget::dropEvent(QDropEvent *e) {
    if (e->mimeData()->hasFormat(QStringLiteral("application/x-sonora-asset"))) {
        emit maskAssetDropped(QString::fromUtf8(e->mimeData()->data(QStringLiteral("application/x-sonora-asset"))));
        e->acceptProposedAction();
        return;
    }
    if (e->mimeData()->hasUrls()) {
        QStringList paths;
        for (const QUrl &u : e->mimeData()->urls()) if (u.isLocalFile()) paths.append(u.toLocalFile());
        if (!paths.isEmpty()) emit assetFilesDropped(paths);
        e->acceptProposedAction();
    }
}
