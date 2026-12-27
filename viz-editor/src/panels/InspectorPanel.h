#pragma once

#include <QWidget>

class MaskPainter;
class QScrollArea;
class QVBoxLayout;
class ShaderBuilder;

// Context-sensitive Right Dock Inspector:
// - Layer selected: Layer props, Scene/Preset meta, Modulation matrix, Auto-generated Shader
//   Parameter widgets (with Exposed star, Audio Bind pill, double-click reset), 2D Masking, 3D Model
// - Asset selected in Content Browser: Thumbnail, dims/size/refCount, Wrap/Filter/Mipmaps, Slot
class InspectorPanel : public QWidget {
    Q_OBJECT

public:
    explicit InspectorPanel(ShaderBuilder *builder, MaskPainter *mask, QWidget *parent = nullptr);
    void refresh();

signals:
    void editShaderRequested();
    void addParamRequested();

private:
    void clearContent();
    void buildAssetInspector();
    void buildLayerInspector();
    void addMaskSection(QVBoxLayout *parent);
    void addModelSection(QVBoxLayout *parent);

    ShaderBuilder *m_builder = nullptr;
    MaskPainter *m_mask = nullptr;
    QScrollArea *m_scroll = nullptr;
    QWidget *m_inner = nullptr;
    QVBoxLayout *m_layout = nullptr;
    bool m_refreshQueued = false;
};
