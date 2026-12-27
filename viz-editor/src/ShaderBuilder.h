#pragma once

#include "ProjectModel.h"

#include <QColor>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVector>
#include <QVector4D>

#include <array>

class HistoryManager;
class LiveBridge;
class MaskPainter;
class QProcess;
class QTimer;

// Wallpaper Engine-grade shader studio backend targeting portable Qt 6 .qsb:
// - 32 live float/bool/choice/xy slots (uP0..uP7) + 4 color pickers (uColor0..uColor3)
// - Per-parameter `exposed` flag so Sonora's player dock stays clean & curated
// - Modulation matrix (LFO sine/tri/saw/square + BASS/MID/HIGH audio links)
// - 6 procedural 3D/shader scenes, 5 factory presets, instant MUTATE randomizer
// - Self-contained .sonoraviz ZIP projects (schemaVersion: 1), Undo/Redo, autosave, auto-parse @param
class ShaderBuilder : public QObject {
    Q_OBJECT
    Q_PROPERTY(int baseScene READ baseScene WRITE setBaseScene NOTIFY recipeChanged)
    Q_PROPERTY(QString presetName READ presetName WRITE setPresetName NOTIFY metaChanged)
    Q_PROPERTY(QString presetAuthor READ presetAuthor WRITE setPresetAuthor NOTIFY metaChanged)
    Q_PROPERTY(QString presetDesc READ presetDesc WRITE setPresetDesc NOTIFY metaChanged)

    Q_PROPERTY(double lfoRate READ lfoRate WRITE setLfoRate NOTIFY modConfigChanged)
    Q_PROPERTY(QString lfoShape READ lfoShape WRITE setLfoShape NOTIFY modConfigChanged)
    Q_PROPERTY(double audioSens READ audioSens WRITE setAudioSens NOTIFY modConfigChanged)

    Q_PROPERTY(bool useCustomCode READ useCustomCode WRITE setUseCustomCode NOTIFY codeChanged)
    Q_PROPERTY(QString glslCode READ glslCode WRITE setGlslCode NOTIFY codeChanged)
    Q_PROPERTY(bool autoCompile READ autoCompile WRITE setAutoCompile NOTIFY autoCompileChanged)

    Q_PROPERTY(QVariantList params READ params NOTIFY paramsChanged)
    Q_PROPERTY(int exposedCount READ exposedCount NOTIFY paramsChanged)
    Q_PROPERTY(QVariantList layers READ layers NOTIFY layersChanged)
    Q_PROPERTY(QString selectedLayerId READ selectedLayerId NOTIFY selectionChanged)
    Q_PROPERTY(QString selectedAssetId READ selectedAssetId NOTIFY selectionChanged)
    Q_PROPERTY(QVariantMap selectedAsset READ selectedAsset NOTIFY selectionChanged)
    Q_PROPERTY(QVariantList consoleLogs READ consoleLogs NOTIFY consoleChanged)
    Q_PROPERTY(QVariantList assets READ assets NOTIFY assetsChanged)
    Q_PROPERTY(int unusedAssetCount READ unusedAssetCount NOTIFY assetsChanged)
    Q_PROPERTY(QUrl activeModelUrl READ activeModelUrl NOTIFY assetsChanged)
    Q_PROPERTY(QVariantMap modelConfig READ modelConfig NOTIFY modelConfigChanged)
    Q_PROPERTY(QVariantList savedPresets READ savedPresets NOTIFY savedPresetsChanged)
    Q_PROPERTY(QVariantList factoryPresets READ factoryPresets CONSTANT)
    Q_PROPERTY(QVariantList projectTemplates READ projectTemplates CONSTANT)
    Q_PROPERTY(QVariantList uniformChips READ uniformChips NOTIFY paramsChanged)

    Q_PROPERTY(QString projectPath READ projectPath NOTIFY projectChanged)
    Q_PROPERTY(bool isDirty READ isDirty NOTIFY historyChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString undoLabel READ undoLabel NOTIFY historyChanged)
    Q_PROPERTY(QString redoLabel READ redoLabel NOTIFY historyChanged)
    Q_PROPERTY(bool hasRecovery READ hasRecovery NOTIFY recoveryChanged)
    Q_PROPERTY(QString recoveryTime READ recoveryTime NOTIFY recoveryChanged)

    Q_PROPERTY(QUrl previewQsbUrl READ previewQsbUrl NOTIFY previewReady)
    Q_PROPERTY(bool compiling READ compiling NOTIFY statusChanged)
    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY statusChanged)
    Q_PROPERTY(QVariantList errorItems READ errorItems NOTIFY statusChanged)
    Q_PROPERTY(int firstErrorLine READ firstErrorLine NOTIFY statusChanged)
    Q_PROPERTY(QVariantList autocompleteItems READ autocompleteItems CONSTANT)
    Q_PROPERTY(QString qsbPath READ qsbPath CONSTANT)

public:
    static constexpr int kFloatBanks = 8;
    static constexpr int kMaxFloatSlots = kFloatBanks * 4;
    static constexpr int kColorSlots = 4;

    struct ParamDef {
        QString id;
        QString type = QStringLiteral("float"); // float | bool | choice | color | xy | file
        QString label;
        QString group = QStringLiteral("Controls");
        int slot = 0;
        bool exposed = false;
        QString mod = QStringLiteral("none"); // none | lfo | bass | mid | high
        double modAmount = 0.5;
        double minVal = 0.0;
        double maxVal = 2.0;
        double defaultVal = 1.0;
        double valueY = 0.0; // second channel for `xy`
        double value = 1.0;
        double step = 0.05;
        QStringList options;
        QString defaultColor = QStringLiteral("#8B5CF6");
        QString color = QStringLiteral("#8B5CF6");
        QString fileKind = QStringLiteral("any"); // image | model | any
        QString filePath; // relative "assets/..." inside project
    };

    struct AssetDef {
        QString id;
        QString name;
        QString file; // relative "assets/<filename>" or "assets/masks/<filename>"
        QString kind = QStringLiteral("data"); // image | model | mask | font | data
        int slot = -1; // 0..1 for image textures (uTex0/uTex1), 0 for active model
        qint64 size = 0;
        bool exposed = false;
        QString wrapMode = QStringLiteral("clamp");    // clamp | repeat
        QString filterMode = QStringLiteral("linear"); // linear | nearest
        bool mipmaps = false;
        int refCount = 0;
    };

    struct ModelConfig {
        QString renderMode = QStringLiteral("hologram");
        double scale = 1.0;
        double spinSpeed = 0.55;
        double audioPulse = 0.35;
        double posX = 0.0;
        double posY = 0.0;
        double tiltX = 0.25;
        double opacity = 0.92;
        QString primaryColor = QStringLiteral("#00F0FF");
        QString secondaryColor = QStringLiteral("#FF2A85");
    };

    explicit ShaderBuilder(LiveBridge *bridge, QObject *parent = nullptr);
    ~ShaderBuilder() override;

    int baseScene() const { return m_baseScene; }
    QString presetName() const { return m_presetName; }
    QString presetAuthor() const { return m_presetAuthor; }
    QString presetDesc() const { return m_presetDesc; }

    double lfoRate() const { return m_lfoRate; }
    QString lfoShape() const { return m_lfoShape; }
    double audioSens() const { return m_audioSens; }

    bool useCustomCode() const { return m_useCustomCode; }
    QString glslCode() const { return m_glslCode; }
    bool autoCompile() const { return m_autoCompile; }

    QVariantList params() const;
    int exposedCount() const;
    QVariantList layers() const;
    QString selectedLayerId() const { return m_selectedLayerId; }
    QString selectedAssetId() const { return m_selectedAssetId; }
    QVariantMap selectedAsset() const;
    QVariantList consoleLogs() const { return m_consoleLogs; }
    QVariantList assets() const;
    int unusedAssetCount() const;
    QUrl activeModelUrl() const;
    QVariantMap modelConfig() const;
    QVariantList savedPresets() const;
    QVariantList factoryPresets() const;
    QVariantList uniformChips() const;

    QString projectPath() const { return m_projectPath; }
    bool isDirty() const;
    bool canUndo() const;
    bool canRedo() const;
    QString undoLabel() const;
    QString redoLabel() const;
    bool hasRecovery() const { return m_hasRecovery; }
    QString recoveryTime() const { return m_recoveryTime; }

    QUrl previewQsbUrl() const { return m_previewQsbUrl; }
    bool compiling() const { return m_compiling; }
    QString statusText() const { return m_statusText; }
    QString errorText() const { return m_errorText; }
    QVariantList errorItems() const { return m_errorItems; }
    int firstErrorLine() const { return m_firstErrorLine; }
    QVariantList autocompleteItems() const;
    QString qsbPath() const { return m_qsbBin; }

    void setBaseScene(int v);
    void setPresetName(const QString &v);
    void setPresetAuthor(const QString &v);
    void setPresetDesc(const QString &v);
    void setLfoRate(double v);
    void setLfoShape(const QString &shape);
    void setAudioSens(double v);
    void setUseCustomCode(bool v);
    void setGlslCode(const QString &code);
    void setAutoCompile(bool v);

    Q_INVOKABLE QVector4D paramBank(int bankIndex) const;
    Q_INVOKABLE QVector4D modulatedParamBank(int bankIndex, double timeSec,
                                             double bass, double mid, double high) const;
    Q_INVOKABLE QColor colorSlot(int slotIndex) const;
    Q_INVOKABLE QUrl textureSlotUrl(int slotIndex) const;
    Q_INVOKABLE double evalLfo(double timeSec) const;

    Q_INVOKABLE void setParamValue(const QString &paramId, double value);
    Q_INVOKABLE void setParamXY(const QString &paramId, double x, double y);
    Q_INVOKABLE void setColorValue(const QString &paramId, const QString &hex);
    Q_INVOKABLE void setParamFileDialog(const QString &paramId);
    Q_INVOKABLE void clearParamFile(const QString &paramId);
    Q_INVOKABLE void setParamExposed(const QString &paramId, bool exposed);
    Q_INVOKABLE void cycleParamMod(const QString &paramId);
    Q_INVOKABLE void setParamModAmount(const QString &paramId, double amount);

    Q_INVOKABLE bool addAssetDialog(const QString &kindFilter = QStringLiteral("any"));
    Q_INVOKABLE int addAssetFromUrls(const QVariantList &urls);
    Q_INVOKABLE void removeAsset(const QString &assetId);
    Q_INVOKABLE void setAssetSlot(const QString &assetId, int slot);
    Q_INVOKABLE void setAssetExposed(const QString &assetId, bool exposed);
    Q_INVOKABLE void setAssetMeta(const QString &assetId, const QString &key, const QVariant &value);
    Q_INVOKABLE bool renameAsset(const QString &assetId, const QString &newName);
    Q_INVOKABLE int purgeUnusedAssets();

    // Phase 2: Layer Stack, Context Selection, Effects Library & Console Log.
    Q_INVOKABLE void selectLayer(const QString &layerId);
    Q_INVOKABLE void selectAsset(const QString &assetId);
    Q_INVOKABLE QString addLayer(const QString &type, const QString &name, const QString &assetOrShaderRef = QString());
    Q_INVOKABLE void removeLayer(const QString &layerId);
    Q_INVOKABLE void reorderLayer(int fromIndex, int toIndex);
    Q_INVOKABLE void setLayerProp(const QString &layerId, const QString &key, const QVariant &value);
    Q_INVOKABLE void addEffectPreset(const QString &effectId);
    Q_INVOKABLE void clearConsole();
    Q_INVOKABLE void logMessage(const QString &level, const QString &text);
    Q_INVOKABLE QString maskOutputPath(const QString &layerId = QString()) const;
    Q_INVOKABLE void registerSavedMask(const QString &layerId, const QString &fullPath);
    Q_INVOKABLE void setModelProp(const QString &key, const QVariant &value);
    Q_INVOKABLE void pickModelColor(const QString &key);
    Q_INVOKABLE bool copyAssetSnippet(const QString &assetId) const;

    Q_INVOKABLE void addParam(const QString &type, const QString &label, const QString &group,
                              double minVal = 0.0, double maxVal = 2.0, double defaultVal = 1.0,
                              double step = 0.05, const QString &optionsPipe = QString(),
                              const QString &defaultHex = QStringLiteral("#8B5CF6"),
                              bool exposed = false);
    Q_INVOKABLE void removeParam(const QString &paramId);
    Q_INVOKABLE void resetParam(const QString &paramId);
    Q_INVOKABLE void resetParams();
    Q_INVOKABLE int parseAnnotationsFromCode();
    Q_INVOKABLE void resetShaderCode();

    // Pure C++ fast accessors & state sync for the Qt Widgets + QRhiWidget studio UI.
    void setMaskPainter(MaskPainter *mask);
    void syncActiveMaskBufferToLayer();
    QString cameraMode() const { return m_cameraMode; }
    QString cameraRig() const { return m_cameraRig; }
    bool cameraOrbit() const { return m_cameraOrbit; }
    void setCameraMode(const QString &mode);
    void setCameraRig(const QString &rig);
    void setCameraOrbit(bool orbit);

    const QVector<ParamDef> &paramDefs() const { return m_params; }
    const QVector<AssetDef> &assetDefs() const { return m_assets; }
    const QVector<ProjectModel::Layer> &layerDefs() const { return m_layers; }
    const ModelConfig &modelCfg() const { return m_modelConfig; }
    QString workingDirPath() const { return m_liveDir; }
    QString lastCompiledQsbPath() const { return m_lastCompiledQsb; }
    QString activeTexturePath(int slotIndex) const;
    const AssetDef *activeTextureAsset(int slotIndex) const;
    QString activeModelPath() const;
    void setParamFileDirect(const QString &paramId, const QString &assetRelativePath);
    QString resolveAssetPath(const QString &relativeOrLocal) const;

    // Pure helpers exposed for CTest verification of line-offset error mapping.
    static QString injectMathHelpers(const QString &userGlsl, int *insertAfterLineOut, int *addedLinesOut);
    static QVariantList parseCompilerErrors(const QString &rawLog, int insertAfterLine, int addedLines);

    Q_INVOKABLE void loadFactoryPreset(int index);
    Q_INVOKABLE QVariantList projectTemplates() const;
    Q_INVOKABLE void createFromTemplate(const QString &templateId);
    Q_INVOKABLE void mutate();

    Q_INVOKABLE void refreshSavedPresets();
    Q_INVOKABLE bool loadPresetById(const QString &presetId);
    Q_INVOKABLE bool deleteSavedPreset(const QString &presetId);
    Q_INVOKABLE QString pickColorNative(const QString &currentHex) const;

    // Phase 1: .sonoraviz ZIP project archive, Undo/Redo, coalescing & crash recovery.
    Q_INVOKABLE void newProject(bool compile = true);
    Q_INVOKABLE void flushPendingGlslHistory();
    Q_INVOKABLE QString pickSaveProjectPath() const;
    Q_INVOKABLE bool saveProjectToFile(const QString &zipPath, const QString &thumbnailPngPath = QString());
    Q_INVOKABLE bool openProjectDialog();
    Q_INVOKABLE bool loadProjectFile(const QString &zipPath);
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void beginEditGesture(const QString &label);
    Q_INVOKABLE void endEditGesture();
    Q_INVOKABLE void restoreRecovery();
    Q_INVOKABLE void discardRecovery();
    Q_INVOKABLE void endCleanSession();
    Q_INVOKABLE QString thumbnailTempPath() const;

    Q_INVOKABLE void compileNow();
    Q_INVOKABLE void pushCurrentToSonora();
    Q_INVOKABLE QString saveToSonora();
    Q_INVOKABLE bool copyAiSpec() const;
    Q_INVOKABLE bool copyText(const QString &text) const;
    Q_INVOKABLE void openPresetsFolder() const;

signals:
    void recipeChanged();
    void metaChanged();
    void modConfigChanged();
    void codeChanged();
    void autoCompileChanged();
    void paramsChanged();
    void layersChanged();
    void selectionChanged();
    void consoleChanged();
    void assetsChanged();
    void modelConfigChanged();
    void savedPresetsChanged();
    void projectChanged();
    void cameraChanged();
    void historyChanged();
    void recoveryChanged();
    void templateApplied(bool openShaderEditor, const QString &cameraMode, bool enableCircleMask);
    void previewReady();
    void statusChanged();

private:
    static QString findQsbExecutable();
    void buildDefaultParamsForScene(int scene);
    QString generateGlslFromRecipe() const;
    QByteArray serializeProjectJson(const QString &id, const QString &qsbFileName,
                                    const QString &fragFileName = QString()) const;
    void writePresetJson(const QString &path, const QString &id, const QString &qsbFileName,
                         const QString &fragFileName = QString()) const;
    bool applyProjectObject(const QJsonObject &obj, const QString &fallbackName, const QString &sourceDir);
    ProjectModel toProjectModel() const;
    void applyProjectModel(const ProjectModel &m, bool recompile = true);
    QByteArray captureSnapshot() const;
    void applySnapshot(const QByteArray &bytes);
    void commitHistory(const QString &label);
    void resetHistoryBaseline();
    QVariantList packFloatSlots() const;
    QVariantList packColorSlots() const;
    void pushStateOnly();
    void scheduleCompile();
    void finishCompile(int exitCode);
    int nextFreeFloatSlot(int needed = 1) const;
    int nextFreeColorSlot() const;
    QString importAssetFile(const QString &localPath, const QString &forcedKind = QString(), int preferredSlot = -1);
    QString liveAssetsDir() const;
    void copyAssetsToDir(const QString &destDir) const;

    LiveBridge *m_bridge = nullptr;
    MaskPainter *m_mask = nullptr;
    HistoryManager *m_history = nullptr;
    QTimer *m_compileTimer = nullptr;
    QTimer *m_glslHistoryTimer = nullptr;
    QProcess *m_proc = nullptr;
    bool m_glslHistoryPending = false;
    QHash<QString, QByteArray> m_layerMaskPngs;
    QString m_cameraMode = QStringLiteral("2d");
    QString m_cameraRig = QStringLiteral("static");
    bool m_cameraOrbit = false;
    void saveMaskPngForLayer(const QString &layerId);
    void loadMaskIntoPainterForLayer(const QString &layerId);

    QString m_qsbBin;
    QString m_visualizersDir;
    QString m_liveDir;
    QString m_autosaveDir;
    QString m_projectPath;
    QString m_lastCompiledQsb;
    QString m_lastCompiledJson;
    int m_previewSeq = 0;
    bool m_restoringState = false;
    bool m_hasRecovery = false;
    QString m_recoveryTime;

    int m_baseScene = 0;
    QString m_presetName = QStringLiteral("Neon Singularity");
    QString m_presetAuthor = QStringLiteral("You");
    QString m_presetDesc = QStringLiteral("Built in Sonora FX Studio");

    double m_lfoRate = 1.2;
    QString m_lfoShape = QStringLiteral("sine");
    double m_audioSens = 1.0;

    bool m_useCustomCode = false;
    bool m_autoCompile = true;
    QString m_glslCode;
    void ensureDefaultLayers();
    QString m_selectedLayerId = QStringLiteral("layer_shader_main");
    QString m_selectedAssetId;
    QVector<ProjectModel::Layer> m_layers;
    QVariantList m_consoleLogs;
    ModelConfig m_modelConfig;
    QVector<AssetDef> m_assets;
    QVector<ParamDef> m_params;

    QUrl m_previewQsbUrl;
    bool m_compiling = false;
    bool m_pendingRecompile = false;
    QString m_statusText = QStringLiteral("Ready");
    QString m_errorText;
    QVariantList m_errorItems;
    int m_firstErrorLine = -1;
    int m_injectAfterLine = 0;
    int m_prependedLineCount = 0;
};
