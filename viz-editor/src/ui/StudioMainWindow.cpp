#include "StudioMainWindow.h"
#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "MaskPainter.h"
#include "ShaderBuilder.h"
#include "dialogs/StudioDialogs.h"
#include "dialogs/TemplatePickerDialog.h"
#include "panels/AudioPanel.h"
#include "panels/ConsolePanel.h"
#include "panels/ContentBrowserPanel.h"
#include "panels/EffectsLibraryPanel.h"
#include "panels/InspectorPanel.h"
#include "panels/LayerStackPanel.h"
#include "panels/ShaderEditorPanel.h"
#include "panels/TransportBar.h"
#include "ui/RhiViewportWidget.h"
#include "ui/StudioIcons.h"
#include "ui/StudioTheme.h"
#include "ui/ViewportPanel.h"

#include "DockAreaWidget.h"
#include "DockManager.h"
#include "DockWidget.h"
#include "FloatingDockContainer.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QScreen>
#include <QSettings>
#include <QShortcut>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr const char *kDockStateKey = "studio/adsDockStateV1";
constexpr const char *kGeomKey = "studio/mainWindowGeomV1";
constexpr const char *kPresetKey = "studio/workspacePresetV1";
} // namespace

StudioMainWindow::StudioMainWindow(ShaderBuilder *builder, LiveBridge *bridge,
                                   AudioPipeline *audio, MaskPainter *mask,
                                   QWidget *parent)
    : QMainWindow(parent),
      m_builder(builder),
      m_bridge(bridge),
      m_audio(audio),
      m_mask(mask) {
    setWindowIcon(StudioIcons::appLogo(32));
    resize(1520, 920);
    setMinimumSize(1024, 640);

    // Build top-level vertical frame: HeaderBar + RecoveryBanner + ADS DockManager + TransportBar
    auto *central = new QWidget(this);
    auto *vl = new QVBoxLayout(central);
    vl->setContentsMargins(0, 0, 0, 0);
    vl->setSpacing(0);
    setCentralWidget(central);

    buildHeaderBar();
    buildRecoveryBanner();

    // Configure Qt-Advanced-Docking-System
    ads::CDockManager::setConfigFlag(ads::CDockManager::DisableStylesheet, true);
    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    ads::CDockManager::setConfigFlag(ads::CDockManager::OpaqueSplitterResize, true);
    ads::CDockManager::setConfigFlag(ads::CDockManager::AlwaysShowTabs, true);
    ads::CDockManager::setConfigFlag(ads::CDockManager::ActiveTabHasCloseButton, false);
    ads::CDockManager::setAutoHideConfigFlags(ads::CDockManager::DefaultAutoHideConfig);

    m_dockManager = new ads::CDockManager(central);
    m_dockManager->setStyleSheet(StudioTheme::adsDockStyleSheet());

    buildDockWorkspace();
    m_defaultDockState = m_dockManager->saveState();
    m_transportBar = new TransportBar(m_audio, m_bridge, central);

    vl->addWidget(m_headerBar);
    vl->addWidget(m_recoveryBanner);
    vl->addWidget(m_dockManager, 1);
    vl->addWidget(m_transportBar);

    buildMenus();
    connectSignals();

    // Restore geometry & saved ADS layout (or Standard preset on first launch)
    QSettings s;
    const QByteArray geom = s.value(QString::fromLatin1(kGeomKey)).toByteArray();
    if (!geom.isEmpty()) restoreGeometry(geom);
    m_activePreset = s.value(QString::fromLatin1(kPresetKey), QStringLiteral("Standard")).toString();
    syncWorkspaceCombo();
    restoreDockLayout();

    // Initial shader & telemetry
    updateTitleAndDirty();
    updateUndoActions();

    // Start 60 FPS studio frame driver
    m_clock.start();
    m_frameTimer = new QTimer(this);
    m_frameTimer->setTimerType(Qt::PreciseTimer);
    m_frameTimer->setInterval(16);
    connect(m_frameTimer, &QTimer::timeout, this, &StudioMainWindow::onFrameTick);
    m_frameTimer->start();

    // Initial compile if preview isn't ready yet
    if (m_builder && m_builder->lastCompiledQsbPath().isEmpty()) {
        QTimer::singleShot(120, m_builder, &ShaderBuilder::compileNow);
    } else if (m_builder && m_viewportPanel) {
        m_viewportPanel->rhiViewport()->reloadMainShader(m_builder->lastCompiledQsbPath());
    }
}

StudioMainWindow::~StudioMainWindow() {
    if (m_frameTimer) m_frameTimer->stop();
}

void StudioMainWindow::buildHeaderBar() {
    m_headerBar = new QFrame(this);
    auto *bar = m_headerBar;
    bar->setObjectName(QStringLiteral("StudioHeaderBar"));
    bar->setFixedHeight(40);
    auto *hl = new QHBoxLayout(bar);
    hl->setContentsMargins(10, 4, 10, 4);
    hl->setSpacing(6);

    auto *logo = new QLabel(bar);
    logo->setPixmap(StudioIcons::appLogo(22).pixmap(22, 22));
    hl->addWidget(logo);

    auto *brand = new QLabel(QStringLiteral("SONORA STUDIO"), bar);
    brand->setStyleSheet(QStringLiteral("font-weight: 800; font-size: 12px; letter-spacing: 1px; color: #e6eaf2;"));
    hl->addWidget(brand);

    m_projectBadge = new QLabel(QStringLiteral("Untitled.sonoraviz"), bar);
    m_projectBadge->setObjectName(QStringLiteral("BadgeViolet"));
    hl->addWidget(m_projectBadge);

    hl->addSpacing(8);
    auto *btnNew = new QPushButton(StudioIcons::get(QStringLiteral("new"), QColor("#cbd5e1"), 13), QStringLiteral("New"), bar);
    auto *btnOpen = new QPushButton(StudioIcons::get(QStringLiteral("folder"), QColor("#cbd5e1"), 13), QStringLiteral("Open"), bar);
    auto *btnSave = new QPushButton(StudioIcons::get(QStringLiteral("save"), QColor("#cbd5e1"), 13), QStringLiteral("Save"), bar);
    m_btnUndo = new QPushButton(StudioIcons::get(QStringLiteral("undo"), QColor("#cbd5e1"), 13), QString(), bar);
    m_btnRedo = new QPushButton(StudioIcons::get(QStringLiteral("redo"), QColor("#cbd5e1"), 13), QString(), bar);
    m_btnUndo->setFixedSize(26, 24);
    m_btnRedo->setFixedSize(26, 24);
    m_btnUndo->setToolTip(QStringLiteral("Undo (Ctrl+Z)"));
    m_btnRedo->setToolTip(QStringLiteral("Redo (Ctrl+Y / Ctrl+Shift+Z)"));
    hl->addWidget(btnNew);
    hl->addWidget(btnOpen);
    hl->addWidget(btnSave);
    hl->addWidget(m_btnUndo);
    hl->addWidget(m_btnRedo);

    hl->addStretch();

    // Workspace preset switcher
    m_wsCombo = new QComboBox(bar);
    m_wsCombo->addItems({ QStringLiteral("Standard"), QStringLiteral("Shader Coding"),
                          QStringLiteral("Dual-Monitor"), QStringLiteral("Live Output") });
    m_wsCombo->setFixedWidth(124);
    m_wsCombo->setToolTip(QStringLiteral("Switch Workspace Layout Preset"));
    connect(m_wsCombo, &QComboBox::currentTextChanged, this, &StudioMainWindow::applyWorkspacePreset);
    hl->addWidget(m_wsCombo);

    auto *btnResetWs = new QPushButton(StudioIcons::get(QStringLiteral("reset"), QColor("#cbd5e1"), 12),
                                       QStringLiteral("Reset"), bar);
    btnResetWs->setToolTip(QStringLiteral("Reset Docking Layout"));
    connect(btnResetWs, &QPushButton::clicked, this, &StudioMainWindow::resetWorkspaceLayout);
    hl->addWidget(btnResetWs);

    // Telemetry strip
    auto *telPill = new QFrame(bar);
    telPill->setObjectName(QStringLiteral("TelemetryPill"));
    auto *tl = new QHBoxLayout(telPill);
    tl->setContentsMargins(8, 2, 8, 2);
    m_telemetryLbl = new QLabel(QStringLiteral("60 FPS | 16.6 ms | RHI"), telPill);
    m_telemetryLbl->setStyleSheet(QStringLiteral("font-family: Consolas; font-size: 10px; color: #7fe6f8;"));
    tl->addWidget(m_telemetryLbl);
    hl->addWidget(telPill);

    auto *btnPush = new QPushButton(StudioIcons::get(QStringLiteral("bolt"), QColor("#061018"), 13),
                                    QStringLiteral("Save to Sonora"), bar);
    btnPush->setObjectName(QStringLiteral("PrimaryButton"));
    btnPush->setToolTip(QStringLiteral("Bake & push visualizer into SonoraApp library"));
    hl->addWidget(btnPush);

    connect(btnNew, &QPushButton::clicked, this, &StudioMainWindow::newProjectFromTemplate);
    connect(btnOpen, &QPushButton::clicked, this, &StudioMainWindow::openProject);
    connect(btnSave, &QPushButton::clicked, this, [this]() { saveProject(false); });
    connect(m_btnUndo, &QPushButton::clicked, this, [this]() { if (m_builder) m_builder->undo(); });
    connect(m_btnRedo, &QPushButton::clicked, this, [this]() { if (m_builder) m_builder->redo(); });
    connect(btnPush, &QPushButton::clicked, this, &StudioMainWindow::pushToSonora);
}

void StudioMainWindow::buildRecoveryBanner() {
    m_recoveryBanner = new QFrame(this);
    m_recoveryBanner->setObjectName(QStringLiteral("RecoveryBanner"));
    auto *hl = new QHBoxLayout(m_recoveryBanner);
    hl->setContentsMargins(12, 5, 12, 5);
    m_recoveryLbl = new QLabel(QStringLiteral("Unsaved session recovery snapshot found."), m_recoveryBanner);
    m_recoveryLbl->setStyleSheet(QStringLiteral("color: #fde68a; font-weight: 600;"));
    hl->addWidget(m_recoveryLbl, 1);
    auto *btnRestore = new QPushButton(QStringLiteral("Restore Session"), m_recoveryBanner);
    btnRestore->setObjectName(QStringLiteral("PrimaryButton"));
    auto *btnDiscard = new QPushButton(QStringLiteral("Discard"), m_recoveryBanner);
    hl->addWidget(btnRestore);
    hl->addWidget(btnDiscard);
    m_recoveryBanner->setVisible(m_builder && m_builder->hasRecovery());

    connect(btnRestore, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->restoreRecovery();
        m_recoveryBanner->hide();
    });
    connect(btnDiscard, &QPushButton::clicked, this, [this]() {
        if (m_builder) m_builder->discardRecovery();
        m_recoveryBanner->hide();
    });
}

void StudioMainWindow::buildDockWorkspace() {
    m_viewportPanel = new ViewportPanel(m_builder, m_audio, m_mask, m_bridge, m_dockManager);
    m_layersPanel = new LayerStackPanel(m_builder, m_dockManager);
    m_effectsPanel = new EffectsLibraryPanel(m_builder, m_dockManager);
    m_inspectorPanel = new InspectorPanel(m_builder, m_mask, m_dockManager);
    m_shaderPanel = new ShaderEditorPanel(m_builder, m_dockManager);
    m_contentPanel = new ContentBrowserPanel(m_builder, m_dockManager);
    m_consolePanel = new ConsolePanel(m_builder, m_dockManager);
    m_audioPanel = new AudioPanel(m_audio, m_bridge, m_dockManager);

    m_vpDock = m_dockManager->createDockWidget(QStringLiteral("Viewport"), m_dockManager);
    m_vpDock->setObjectName(QStringLiteral("DockViewport"));
    m_vpDock->setWidget(m_viewportPanel, ads::CDockWidget::ForceNoScrollArea);
    m_vpDock->setIcon(StudioIcons::get(QStringLiteral("camera"), QColor("#00e5ff"), 14));
    m_vpDock->setFeature(ads::CDockWidget::CustomCloseHandling, true);
    m_vpDock->setFeature(ads::CDockWidget::DockWidgetFloatable, true);
    m_vpDock->setFeature(ads::CDockWidget::DockWidgetMovable, true);

    m_layersDock = m_dockManager->createDockWidget(QStringLiteral("Layer Stack"), m_dockManager);
    m_layersDock->setObjectName(QStringLiteral("DockLayers"));
    m_layersDock->setWidget(m_layersPanel, ads::CDockWidget::ForceNoScrollArea);
    m_layersDock->setIcon(StudioIcons::get(QStringLiteral("layers"), QColor("#8b5cf6"), 14));

    m_effectsDock = m_dockManager->createDockWidget(QStringLiteral("Effects & Generators"), m_dockManager);
    m_effectsDock->setObjectName(QStringLiteral("DockEffects"));
    m_effectsDock->setWidget(m_effectsPanel, ads::CDockWidget::ForceNoScrollArea);
    m_effectsDock->setIcon(StudioIcons::get(QStringLiteral("sparkle"), QColor("#22d391"), 14));

    m_inspectorDock = m_dockManager->createDockWidget(QStringLiteral("Inspector"), m_dockManager);
    m_inspectorDock->setObjectName(QStringLiteral("DockInspector"));
    m_inspectorDock->setWidget(m_inspectorPanel, ads::CDockWidget::ForceNoScrollArea);
    m_inspectorDock->setIcon(StudioIcons::get(QStringLiteral("sliders"), QColor("#00e5ff"), 14));

    m_shaderDock = m_dockManager->createDockWidget(QStringLiteral("GLSL Shader Editor"), m_dockManager);
    m_shaderDock->setObjectName(QStringLiteral("DockShader"));
    m_shaderDock->setWidget(m_shaderPanel, ads::CDockWidget::ForceNoScrollArea);
    m_shaderDock->setIcon(StudioIcons::get(QStringLiteral("code"), QColor("#c084fc"), 14));

    m_contentDock = m_dockManager->createDockWidget(QStringLiteral("Content Browser"), m_dockManager);
    m_contentDock->setObjectName(QStringLiteral("DockContent"));
    m_contentDock->setWidget(m_contentPanel, ads::CDockWidget::ForceNoScrollArea);
    m_contentDock->setIcon(StudioIcons::get(QStringLiteral("folder"), QColor("#f59e0b"), 14));

    m_consoleDock = m_dockManager->createDockWidget(QStringLiteral("Console / Errors"), m_dockManager);
    m_consoleDock->setObjectName(QStringLiteral("DockConsole"));
    m_consoleDock->setWidget(m_consolePanel, ads::CDockWidget::ForceNoScrollArea);
    m_consoleDock->setIcon(StudioIcons::get(QStringLiteral("warn"), QColor("#fb7185"), 14));

    m_audioDock = m_dockManager->createDockWidget(QStringLiteral("Audio Spectrum FFT"), m_dockManager);
    m_audioDock->setObjectName(QStringLiteral("DockAudio"));
    m_audioDock->setWidget(m_audioPanel, ads::CDockWidget::ForceNoScrollArea);
    m_audioDock->setIcon(StudioIcons::get(QStringLiteral("audio"), QColor("#00e5ff"), 14));

    // Standard 6-zone studio arrangement
    auto *centerArea = m_dockManager->setCentralWidget(m_vpDock);
    auto *leftArea = m_dockManager->addDockWidget(ads::LeftDockWidgetArea, m_layersDock, centerArea);
    m_dockManager->addDockWidget(ads::BottomDockWidgetArea, m_effectsDock, leftArea);
    m_dockManager->addDockWidget(ads::RightDockWidgetArea, m_inspectorDock, centerArea);

    m_bottomArea = m_dockManager->addDockWidget(ads::BottomDockWidgetArea, m_shaderDock, centerArea);
    m_dockManager->addDockWidgetTabToArea(m_contentDock, m_bottomArea);
    m_dockManager->addDockWidgetTabToArea(m_consoleDock, m_bottomArea);
    m_dockManager->addDockWidgetTabToArea(m_audioDock, m_bottomArea);
    m_contentDock->raise();
}

void StudioMainWindow::buildMenus() {
    QMenuBar *mb = menuBar();

    auto *mFile = mb->addMenu(QStringLiteral("&File"));
    mFile->addAction(QStringLiteral("&New Project…"), QKeySequence::New, this, &StudioMainWindow::newProjectFromTemplate);
    mFile->addAction(QStringLiteral("&Open .sonoraviz…"), QKeySequence::Open, this, &StudioMainWindow::openProject);
    mFile->addAction(QStringLiteral("&Save .sonoraviz"), QKeySequence::Save, this, [this]() { saveProject(false); });
    mFile->addAction(QStringLiteral("Save &As…"), QKeySequence::SaveAs, this, [this]() { saveProject(true); });
    mFile->addSeparator();
    mFile->addAction(QStringLiteral("Import Assets…"), this, [this]() { if (m_builder) m_builder->addAssetDialog(); });
    mFile->addAction(QStringLiteral("Save & Push to Sonora"), this, &StudioMainWindow::pushToSonora);
    mFile->addAction(QStringLiteral("Open Presets Folder"), this, [this]() { if (m_builder) m_builder->openPresetsFolder(); });
    mFile->addSeparator();
    mFile->addAction(QStringLiteral("E&xit"), QKeySequence::Quit, this, &QWidget::close);

    auto *mEdit = mb->addMenu(QStringLiteral("&Edit"));
    m_actUndo = mEdit->addAction(QStringLiteral("&Undo"), QKeySequence::Undo, this, [this]() { if (m_builder) m_builder->undo(); });
    m_actRedo = mEdit->addAction(QStringLiteral("&Redo"), QKeySequence(QStringLiteral("Ctrl+Y")), this, [this]() { if (m_builder) m_builder->redo(); });
    auto *scRedo2 = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+Z")), this);
    connect(scRedo2, &QShortcut::activated, this, [this]() { if (m_builder) m_builder->redo(); });
    mEdit->addSeparator();
    mEdit->addAction(QStringLiteral("Purge Unused Assets"), this, [this]() { if (m_builder) m_builder->purgeUnusedAssets(); });
    mEdit->addAction(QStringLiteral("MUTATE Parameters"), this, [this]() { if (m_builder) m_builder->mutate(); });

    auto *mView = mb->addMenu(QStringLiteral("&View"));
    mView->addAction(m_layersDock->toggleViewAction());
    mView->addAction(m_effectsDock->toggleViewAction());
    mView->addAction(m_inspectorDock->toggleViewAction());
    mView->addAction(m_shaderDock->toggleViewAction());
    mView->addAction(m_contentDock->toggleViewAction());
    mView->addAction(m_consoleDock->toggleViewAction());
    mView->addAction(m_audioDock->toggleViewAction());
    mView->addSeparator();
    m_actCleanOutput = mView->addAction(QStringLiteral("Clean Output Mode"), QKeySequence(Qt::Key_F11), this, &StudioMainWindow::toggleCleanOutput);
    m_actCleanOutput->setCheckable(true);
    m_actAlwaysOnTop = mView->addAction(QStringLiteral("Always on Top"), this, [this](bool on) {
        setWindowFlag(Qt::WindowStaysOnTopHint, on);
        show();
    });
    m_actAlwaysOnTop->setCheckable(true);

    auto *mLayer = mb->addMenu(QStringLiteral("&Layer"));
    mLayer->addAction(QStringLiteral("Add Shader Layer"), this, [this]() {
        if (m_builder) m_builder->addLayer(QStringLiteral("shader"), QStringLiteral("Custom Shader Layer"));
    });
    mLayer->addAction(QStringLiteral("Add 3D Model Layer"), this, [this]() {
        if (m_builder) m_builder->addLayer(QStringLiteral("model3d"), QStringLiteral("3D Model Overlay"));
    });
    mLayer->addAction(QStringLiteral("Add Image Cutout Layer"), this, [this]() {
        if (m_builder) m_builder->addLayer(QStringLiteral("image"), QStringLiteral("Image Cutout"));
    });
    mLayer->addAction(QStringLiteral("Add Track Title HUD"), this, [this]() {
        if (m_builder) m_builder->addEffectPreset(QStringLiteral("layer_hud_title"));
    });

    auto *mShaders = mb->addMenu(QStringLiteral("&Shaders"));
    mShaders->addAction(QStringLiteral("Compile Now"), QKeySequence(QStringLiteral("Ctrl+Return")), this, [this]() {
        if (m_builder) m_builder->compileNow();
    });
    mShaders->addAction(QStringLiteral("Parse @param Annotations"), this, [this]() {
        if (m_builder) m_builder->parseAnnotationsFromCode();
    });
    mShaders->addAction(QStringLiteral("Reset GLSL Code"), this, [this]() {
        if (m_builder) m_builder->resetShaderCode();
    });
    mShaders->addAction(QStringLiteral("Copy AI Shader Spec"), this, [this]() {
        if (m_builder) m_builder->copyAiSpec();
    });

    auto *mAudio = mb->addMenu(QStringLiteral("&Audio"));
    mAudio->addAction(QStringLiteral("Show Audio Spectrum FFT"), this, [this]() {
        m_audioDock->toggleView(true);
        m_audioDock->raise();
    });
    mAudio->addAction(QStringLiteral("Reset AGC & Smoothing"), this, [this]() {
        if (m_audio) m_audio->reset();
    });

    auto *mWs = mb->addMenu(QStringLiteral("&Workspace"));
    for (const QString &p : { QStringLiteral("Standard"), QStringLiteral("Shader Coding"),
                              QStringLiteral("Dual-Monitor"), QStringLiteral("Live Output") }) {
        mWs->addAction(p, this, [this, p]() { applyWorkspacePreset(p); });
    }
    mWs->addSeparator();
    mWs->addAction(QStringLiteral("Reset Layout"), this, &StudioMainWindow::resetWorkspaceLayout);
    mWs->addAction(QStringLiteral("Redock Viewport"), this, &StudioMainWindow::redockViewport);

    auto *mHelp = mb->addMenu(QStringLiteral("&Help"));
    mHelp->addAction(QStringLiteral("Shader Contract Spec (SHADER_SPEC.md)"), this, [this]() {
        ShaderSpecDialog dlg(this);
        dlg.exec();
    });
    mHelp->addAction(QStringLiteral("About Sonora Studio"), this, [this]() {
        QMessageBox::about(this, QStringLiteral("Sonora Visualizer Studio"),
                           QStringLiteral("<b>Sonora Visualizer Studio</b><br>"
                                          "Qt Widgets + QRhiWidget + Qt-Advanced-Docking-System<br><br>"
                                          "Cross-platform .qsb shader authoring for D3D11, Vulkan, OpenGL & Metal."));
    });

    auto *scDrawer = new QShortcut(QKeySequence(QStringLiteral("Ctrl+Space")), this);
    connect(scDrawer, &QShortcut::activated, this, &StudioMainWindow::toggleBottomDrawer);
}

void StudioMainWindow::connectSignals() {
    connect(m_viewportPanel, &ViewportPanel::detachRequested, this, [this]() {
        if (m_vpDock->isFloating()) redockViewport();
        else m_vpDock->setFloating();
    });
    connect(m_viewportPanel, &ViewportPanel::fullscreenRequested, this, &StudioMainWindow::toggleFullscreenViewport);
    connect(m_viewportPanel, &ViewportPanel::cleanOutputToggled, this, &StudioMainWindow::setCleanOutputState);
    connect(m_vpDock, &ads::CDockWidget::closeRequested, this, &StudioMainWindow::redockViewport);

    connect(m_viewportPanel->rhiViewport(), &RhiViewportWidget::telemetryUpdated,
            this, &StudioMainWindow::updateTelemetryPill);
    connect(m_viewportPanel->rhiViewport(), &RhiViewportWidget::assetFilesDropped,
            this, [this](const QStringList &paths) {
                if (!m_builder) return;
                QVariantList urls;
                for (const QString &p : paths) urls.append(QUrl::fromLocalFile(p));
                m_builder->addAssetFromUrls(urls);
            });
    connect(m_viewportPanel->rhiViewport(), &RhiViewportWidget::maskAssetDropped,
            this, [this](const QString &relPath) {
                if (!m_builder || !m_mask) return;
                const QString full = m_builder->resolveAssetPath(relPath);
                if (relPath.contains(QLatin1String("mask"), Qt::CaseInsensitive) && m_mask->loadMaskImage(full)) {
                    m_builder->setLayerProp(m_builder->selectedLayerId(), QStringLiteral("maskType"), QStringLiteral("image"));
                    m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Applied mask: %1").arg(relPath));
                } else {
                    m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Dropped asset onto viewport: %1").arg(relPath));
                }
            });

    connect(m_layersPanel, &LayerStackPanel::editShaderRequested, this, &StudioMainWindow::showShaderTab);
    connect(m_inspectorPanel, &InspectorPanel::editShaderRequested, this, &StudioMainWindow::showShaderTab);
    connect(m_inspectorPanel, &InspectorPanel::addParamRequested, this, [this]() {
        AddParamDialog dlg(m_builder, this);
        dlg.exec();
    });
    connect(m_contentPanel, &ContentBrowserPanel::openShaderRequested, this, &StudioMainWindow::showShaderTab);
    connect(m_consolePanel, &ConsolePanel::jumpToShaderLine, this, [this](int ln) {
        showShaderTab();
        m_shaderPanel->jumpToLine(ln);
    });
    connect(m_transportBar, &TransportBar::playToggled, m_viewportPanel->rhiViewport(), &RhiViewportWidget::setPlaying);
    connect(m_transportBar, &TransportBar::seekRequested, m_viewportPanel->rhiViewport(), &RhiViewportWidget::setTrackProgress);

    if (m_builder) {
        connect(m_builder, &ShaderBuilder::historyChanged, this, &StudioMainWindow::updateUndoActions);
        connect(m_builder, &ShaderBuilder::historyChanged, this, &StudioMainWindow::updateTitleAndDirty);
        connect(m_builder, &ShaderBuilder::projectChanged, this, &StudioMainWindow::updateTitleAndDirty);
        connect(m_builder, &ShaderBuilder::metaChanged, this, &StudioMainWindow::updateTitleAndDirty);
        connect(m_builder, &ShaderBuilder::recoveryChanged, this, [this]() {
            m_recoveryBanner->setVisible(m_builder->hasRecovery());
            if (!m_builder->recoveryTime().isEmpty()) {
                m_recoveryLbl->setText(QStringLiteral("Unsaved session recovery snapshot from %1.").arg(m_builder->recoveryTime()));
            }
        });
        connect(m_builder, &ShaderBuilder::assetsChanged, this, [this]() {
            if (!m_audio || !m_bridge || (m_bridge->connected() && m_bridge->playing())) return;
            const QString tex0 = m_builder->activeTexturePath(0);
            if (!tex0.isEmpty()) {
                const QColor c = AudioPipeline::extractAccentFromImage(tex0);
                if (c.isValid()) m_viewportPanel->rhiViewport()->setAccentColor(c);
            }
        });
        connect(m_builder, &ShaderBuilder::templateApplied, this,
                [this](bool openShaderEditor, const QString &cameraMode, bool enableCircleMask) {
                    m_viewportPanel->setCameraMode(cameraMode);
                    if (m_mask) {
                        m_mask->setMaskMode(enableCircleMask ? QStringLiteral("circle") : QStringLiteral("none"));
                    }
                    if (openShaderEditor) showShaderTab();
                });
    }
}

void StudioMainWindow::onFrameTick() {
    const double dtSec = std::clamp(m_clock.restart() / 1000.0, 0.004, 0.08);
    m_idlePhase += dtSec;

    if (m_audio) {
        const double gain = m_transportBar ? m_transportBar->volumeFactor() : 1.0;
        const bool live = m_bridge && m_bridge->connected() && m_bridge->playing();
        std::array<float, AudioPipeline::kBandCount> raw {};
        if (live) {
            const std::array<QVector4D, 8> vecs = {
                m_bridge->bands0(), m_bridge->bands1(), m_bridge->bands2(), m_bridge->bands3(),
                m_bridge->bands4(), m_bridge->bands5(), m_bridge->bands6(), m_bridge->bands7()
            };
            for (int i = 0; i < 8; ++i) {
                raw[i * 4 + 0] = vecs[i].x() * static_cast<float>(gain);
                raw[i * 4 + 1] = vecs[i].y() * static_cast<float>(gain);
                raw[i * 4 + 2] = vecs[i].z() * static_cast<float>(gain);
                raw[i * 4 + 3] = vecs[i].w() * static_cast<float>(gain);
            }
            m_audio->processFrame(dtSec, raw, m_bridge->beatEnergy() * gain,
                                  m_bridge->bassEnergy() * gain, m_bridge->midEnergy() * gain,
                                  m_bridge->trebleEnergy() * gain, false, m_idlePhase);
            m_viewportPanel->rhiViewport()->setAccentColor(QColor(m_bridge->accentColor()));
        } else {
            m_audio->processFrame(dtSec, raw, 0.0, 0.0, 0.0, 0.0, true, m_idlePhase);
        }
    }

    if (m_transportBar) {
        m_transportBar->tick(dtSec);
        m_viewportPanel->rhiViewport()->setTrackProgress(m_transportBar->progress());
        if (m_bridge) {
            m_viewportPanel->setHudState(m_bridge->trackTitle(), m_bridge->trackArtist(), m_transportBar->progress());
        }
    }
    if (m_audioPanel && m_audioDock && m_audioDock->isVisible()) {
        m_audioPanel->tick(dtSec);
    }
    m_viewportPanel->rhiViewport()->tickFrame(dtSec);
}

void StudioMainWindow::syncWorkspaceCombo() {
    if (!m_wsCombo) return;
    const int idx = m_wsCombo->findText(m_activePreset);
    if (idx >= 0 && m_wsCombo->currentIndex() != idx) {
        m_wsCombo->blockSignals(true);
        m_wsCombo->setCurrentIndex(idx);
        m_wsCombo->blockSignals(false);
    }
}

void StudioMainWindow::applyWorkspacePreset(const QString &presetName) {
    m_activePreset = presetName;
    syncWorkspaceCombo();
    if (presetName == QLatin1String("Live Output")) {
        m_layersDock->toggleView(false);
        m_effectsDock->toggleView(false);
        m_inspectorDock->toggleView(false);
        m_shaderDock->toggleView(false);
        m_contentDock->toggleView(false);
        m_consoleDock->toggleView(false);
        m_audioDock->toggleView(false);
        setCleanOutputState(true);
        saveDockLayout();
        return;
    }

    setCleanOutputState(false);
    if (presetName == QLatin1String("Shader Coding")) {
        redockViewport();
        m_layersDock->toggleView(false);
        m_effectsDock->toggleView(false);
        m_inspectorDock->toggleView(true);
        m_shaderDock->toggleView(true);
        m_consoleDock->toggleView(true);
        m_shaderDock->raise();
    } else if (presetName == QLatin1String("Dual-Monitor")) {
        m_layersDock->toggleView(true);
        m_effectsDock->toggleView(true);
        m_inspectorDock->toggleView(true);
        m_shaderDock->toggleView(true);
        m_contentDock->toggleView(true);
        m_vpDock->setFloating();
        if (auto *fc = m_vpDock->floatingDockContainer()) {
            const auto screens = QGuiApplication::screens();
            if (screens.size() >= 2) {
                fc->setGeometry(screens[1]->availableGeometry());
            } else {
                fc->resize(960, 560);
            }
            fc->raise();
        }
    } else {
        redockViewport();
        m_layersDock->toggleView(true);
        m_effectsDock->toggleView(true);
        m_inspectorDock->toggleView(true);
        m_shaderDock->toggleView(true);
        m_contentDock->toggleView(true);
        m_consoleDock->toggleView(true);
        m_audioDock->toggleView(true);
        m_contentDock->raise();
    }
    saveDockLayout();
}

void StudioMainWindow::resetWorkspaceLayout() {
    QSettings s;
    s.remove(QString::fromLatin1(kDockStateKey));
    m_activePreset = QStringLiteral("Standard");
    syncWorkspaceCombo();
    setCleanOutputState(false);
    if (!m_defaultDockState.isEmpty()) {
        m_dockManager->restoreState(m_defaultDockState);
    }
    redockViewport();
    m_contentDock->raise();
    saveDockLayout();
}

void StudioMainWindow::saveDockLayout() {
    QSettings s;
    s.setValue(QString::fromLatin1(kDockStateKey), m_dockManager->saveState());
    s.setValue(QString::fromLatin1(kGeomKey), saveGeometry());
    s.setValue(QString::fromLatin1(kPresetKey), m_activePreset);
}

void StudioMainWindow::restoreDockLayout() {
    QSettings s;
    const QByteArray state = s.value(QString::fromLatin1(kDockStateKey)).toByteArray();
    if (!state.isEmpty()) {
        m_dockManager->restoreState(state);
    }
}

void StudioMainWindow::toggleBottomDrawer() {
    if (!m_bottomArea) return;
    const bool anyOpen = m_shaderDock->isVisible() || m_contentDock->isVisible()
                         || m_consoleDock->isVisible() || m_audioDock->isVisible();
    const bool show = !anyOpen;
    m_shaderDock->toggleView(show);
    m_contentDock->toggleView(show);
    m_consoleDock->toggleView(show);
    m_audioDock->toggleView(show);
    if (show) m_contentDock->raise();
}

void StudioMainWindow::showShaderTab() {
    m_shaderDock->toggleView(true);
    m_shaderDock->raise();
    m_shaderPanel->focusEditor();
}

void StudioMainWindow::redockViewport() {
    if (!m_vpDock) return;
    if (m_vpDock->isFloating()) {
        m_dockManager->setCentralWidget(m_vpDock);
    }
    m_vpDock->toggleView(true);
    m_vpDock->raise();
}

void StudioMainWindow::toggleFullscreenViewport() {
    m_vpFullscreen = !m_vpFullscreen;
    if (m_vpFullscreen) {
        m_vpWasFloatingBeforeFs = m_vpDock->isFloating();
        if (!m_vpWasFloatingBeforeFs) m_vpDock->setFloating();
        setCleanOutputState(true);
        if (auto *fc = m_vpDock->floatingDockContainer()) {
            fc->setWindowFlags(fc->windowFlags() | Qt::FramelessWindowHint);
            fc->showFullScreen();
        }
    } else {
        if (auto *fc = m_vpDock->floatingDockContainer()) {
            fc->setWindowFlags(fc->windowFlags() & ~Qt::FramelessWindowHint);
            fc->showNormal();
        }
        setCleanOutputState(false);
        if (!m_vpWasFloatingBeforeFs) redockViewport();
    }
}

void StudioMainWindow::setCleanOutputState(bool clean) {
    m_cleanOutput = clean;
    if (m_viewportPanel) m_viewportPanel->setCleanOutput(clean);
    if (m_actCleanOutput) {
        m_actCleanOutput->blockSignals(true);
        m_actCleanOutput->setChecked(clean);
        m_actCleanOutput->blockSignals(false);
    }
}

void StudioMainWindow::toggleCleanOutput() {
    setCleanOutputState(!m_cleanOutput);
}

void StudioMainWindow::updateTitleAndDirty() {
    if (!m_builder) return;
    const QString file = m_builder->projectPath().isEmpty()
                             ? (m_builder->presetName() + QStringLiteral(".sonoraviz"))
                             : QFileInfo(m_builder->projectPath()).fileName();
    const QString dot = m_builder->isDirty() ? QStringLiteral(" ●") : QString();
    m_projectBadge->setText(file + dot);
    setWindowTitle(QStringLiteral("%1%2 — Sonora Visualizer Studio").arg(file, dot));
}

void StudioMainWindow::updateUndoActions() {
    if (!m_builder) return;
    const bool cu = m_builder->canUndo();
    const bool cr = m_builder->canRedo();
    m_btnUndo->setEnabled(cu);
    m_btnRedo->setEnabled(cr);
    m_btnUndo->setToolTip(cu ? QStringLiteral("Undo: %1 (Ctrl+Z)").arg(m_builder->undoLabel()) : QStringLiteral("Nothing to undo"));
    m_btnRedo->setToolTip(cr ? QStringLiteral("Redo: %1 (Ctrl+Y)").arg(m_builder->redoLabel()) : QStringLiteral("Nothing to redo"));
    if (m_actUndo) m_actUndo->setEnabled(cu);
    if (m_actRedo) m_actRedo->setEnabled(cr);
}

void StudioMainWindow::updateTelemetryPill(double fps, double frameMs) {
    const QString link = (m_bridge && m_bridge->connected()) ? QStringLiteral("LIVE") : QStringLiteral("IDLE");
    m_telemetryLbl->setText(QStringLiteral("%1 FPS | %2 ms | %3").arg(qRound(fps)).arg(frameMs, 0, 'f', 1).arg(link));
}

bool StudioMainWindow::confirmUnsavedChanges(const QString &actionDesc) {
    if (!m_builder || !m_builder->isDirty()) return true;
    const auto ret = QMessageBox::warning(
        this, QStringLiteral("Unsaved Changes"),
        QStringLiteral("Save changes to \"%1\" before %2?").arg(m_builder->presetName(), actionDesc),
        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, QMessageBox::Save);
    if (ret == QMessageBox::Cancel) return false;
    if (ret == QMessageBox::Save) return saveProject(false);
    return true;
}

void StudioMainWindow::newProjectFromTemplate() {
    if (!confirmUnsavedChanges(QStringLiteral("creating a new project"))) return;
    TemplatePickerDialog dlg(m_builder, this);
    if (dlg.exec() == QDialog::Accepted && !dlg.selectedTemplateId().isEmpty()) {
        m_builder->createFromTemplate(dlg.selectedTemplateId());
    }
}

void StudioMainWindow::openProject() {
    if (!confirmUnsavedChanges(QStringLiteral("opening another project"))) return;
    if (m_builder) m_builder->openProjectDialog();
}

bool StudioMainWindow::saveProject(bool saveAs) {
    if (!m_builder) return false;
    QString path = saveAs ? QString() : m_builder->projectPath();
    if (path.isEmpty()) path = m_builder->pickSaveProjectPath();
    if (path.isEmpty()) return false;

    const QString thumb = m_builder->thumbnailTempPath();
    if (m_viewportPanel) m_viewportPanel->rhiViewport()->saveThumbnailPng(thumb);
    return m_builder->saveProjectToFile(path, thumb);
}

void StudioMainWindow::pushToSonora() {
    if (!m_builder) return;
    const QString id = m_builder->saveToSonora();
    if (!id.isEmpty()) {
        m_builder->logMessage(QStringLiteral("info"), QStringLiteral("Saved & pushed preset '%1' to Sonora.").arg(id));
    }
}

void StudioMainWindow::closeEvent(QCloseEvent *e) {
    if (!confirmUnsavedChanges(QStringLiteral("closing Sonora Studio"))) {
        e->ignore();
        return;
    }
    saveDockLayout();
    if (m_builder) m_builder->endCleanSession();
    e->accept();
}
