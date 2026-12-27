#pragma once

#include <QElapsedTimer>
#include <QMainWindow>

namespace ads {
class CDockAreaWidget;
class CDockManager;
class CDockWidget;
} // namespace ads

class AudioPanel;
class AudioPipeline;
class ConsolePanel;
class ContentBrowserPanel;
class EffectsLibraryPanel;
class InspectorPanel;
class LayerStackPanel;
class LiveBridge;
class MaskPainter;
class QAction;
class QComboBox;
class QFrame;
class QLabel;
class QPushButton;
class QTimer;
class ShaderBuilder;
class ShaderEditorPanel;
class TransportBar;
class ViewportPanel;

// Top-level Unity/Photoshop/Unreal-grade Qt Widgets Studio Window powered by:
// - Qt-Advanced-Docking-System (ads::CDockManager) for real docking, auto-hide & floating windows
// - QRhiWidget cross-platform GPU Viewport (.qsb D3D11/Vulkan/OpenGL/Metal)
// - Native QPlainTextEdit GLSL editor + Content Browser + Console + Audio FFT + Transport Bar
class StudioMainWindow final : public QMainWindow {
    Q_OBJECT

public:
    StudioMainWindow(ShaderBuilder *builder, LiveBridge *bridge,
                     AudioPipeline *audio, MaskPainter *mask,
                     QWidget *parent = nullptr);
    ~StudioMainWindow() override;

protected:
    void closeEvent(QCloseEvent *e) override;

private:
    void buildMenus();
    void buildHeaderBar();
    void buildRecoveryBanner();
    void buildDockWorkspace();
    void connectSignals();

    void applyWorkspacePreset(const QString &presetName);
    void resetWorkspaceLayout();
    void saveDockLayout();
    void restoreDockLayout();
    void toggleBottomDrawer();
    void showShaderTab();
    void redockViewport();
    void toggleFullscreenViewport();
    void setCleanOutputState(bool clean);
    void toggleCleanOutput();
    void syncWorkspaceCombo();
    void updateTitleAndDirty();
    void updateUndoActions();
    void updateTelemetryPill(double fps, double frameMs);

    bool confirmUnsavedChanges(const QString &actionDesc);
    void newProjectFromTemplate();
    void openProject();
    bool saveProject(bool saveAs = false);
    void pushToSonora();

    void onFrameTick();

    ShaderBuilder *m_builder = nullptr;
    LiveBridge *m_bridge = nullptr;
    AudioPipeline *m_audio = nullptr;
    MaskPainter *m_mask = nullptr;

    ads::CDockManager *m_dockManager = nullptr;
    ads::CDockWidget *m_vpDock = nullptr;
    ads::CDockWidget *m_layersDock = nullptr;
    ads::CDockWidget *m_effectsDock = nullptr;
    ads::CDockWidget *m_inspectorDock = nullptr;
    ads::CDockWidget *m_shaderDock = nullptr;
    ads::CDockWidget *m_contentDock = nullptr;
    ads::CDockWidget *m_consoleDock = nullptr;
    ads::CDockWidget *m_audioDock = nullptr;
    ads::CDockAreaWidget *m_bottomArea = nullptr;

    ViewportPanel *m_viewportPanel = nullptr;
    LayerStackPanel *m_layersPanel = nullptr;
    EffectsLibraryPanel *m_effectsPanel = nullptr;
    InspectorPanel *m_inspectorPanel = nullptr;
    ShaderEditorPanel *m_shaderPanel = nullptr;
    ContentBrowserPanel *m_contentPanel = nullptr;
    ConsolePanel *m_consolePanel = nullptr;
    AudioPanel *m_audioPanel = nullptr;
    TransportBar *m_transportBar = nullptr;

    QFrame *m_headerBar = nullptr;
    QFrame *m_recoveryBanner = nullptr;
    QLabel *m_recoveryLbl = nullptr;
    QLabel *m_projectBadge = nullptr;
    QLabel *m_telemetryLbl = nullptr;
    QComboBox *m_wsCombo = nullptr;
    QPushButton *m_btnUndo = nullptr;
    QPushButton *m_btnRedo = nullptr;
    QAction *m_actUndo = nullptr;
    QAction *m_actRedo = nullptr;
    QAction *m_actAlwaysOnTop = nullptr;
    QAction *m_actCleanOutput = nullptr;

    QByteArray m_defaultDockState;
    QTimer *m_frameTimer = nullptr;
    QElapsedTimer m_clock;
    double m_idlePhase = 0.0;
    QString m_activePreset = QStringLiteral("Standard");
    bool m_cleanOutput = false;
    bool m_vpFullscreen = false;
    bool m_vpWasFloatingBeforeFs = false;
};
