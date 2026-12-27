#pragma once

#include <QColor>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QUrl>
#include <QVariantList>
#include <QVariantMap>
#include <QVector>
#include <QVector4D>

#include <array>

// Manages built-in and user-imported portable .qsb shader presets (Shader
// Contract v1 & v2) with unlimited typed UI controls (float sliders, bool
// toggles, choice dropdowns, color pickers) grouped cleanly in QML.
// Numeric/bool/choice map to uP0..uP7 (32 live zero-recompile slots, uP0 also
// aliases v1 uParams); colors map to uColor0..uColor3 (4 live color pickers).
class ShaderPresetManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList presets READ presets NOTIFY presetsChanged)
    Q_PROPERTY(QString presetsDir READ presetsDir CONSTANT)
    Q_PROPERTY(bool liveActive READ liveActive NOTIFY livePreviewChanged)
    Q_PROPERTY(QVariantMap livePreset READ livePreset NOTIFY livePreviewChanged)

public:
    static constexpr int kFloatBanks = 8;   // uP0..uP7 = 32 live slots
    static constexpr int kMaxFloatSlots = kFloatBanks * 4;
    static constexpr int kColorSlots = 4;   // uColor0..uColor3

    struct ParamDef {
        QString id;
        QString type = QStringLiteral("float"); // float | bool | choice | color | xy | file
        QString label;
        QString group = QStringLiteral("Controls");
        int slot = 0; // 0..31 for float/bool/choice/xy, 0..3 for color, 0..1 for texture file
        bool exposed = true;
        QString mod = QStringLiteral("none"); // none | lfo | bass | mid | high
        double modAmount = 0.5;
        double minVal = 0.0;
        double maxVal = 2.0;
        double defaultVal = 1.0;
        double defaultValY = 0.0;
        double step = 0.05;
        QStringList options;
        QString defaultColor = QStringLiteral("#8B5CF6");
        QString fileKind = QStringLiteral("any"); // image | model | any
        QString defaultFile; // relative path inside preset folder or absolute URL
    };

    struct AssetDef {
        QString id;
        QString name;
        QString file; // relative to preset sourceDir (e.g. "assets/logo.png")
        QString kind = QStringLiteral("data"); // image | model | data
        int slot = -1; // 0..1 for image textures, 0 for active model
        qint64 size = 0;
        bool exposed = false;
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

    struct ModConfig {
        double lfoRate = 1.2;
        QString lfoShape = QStringLiteral("sine");
        double audioSens = 1.0;
    };

    struct Preset {
        QString id;
        QString name;
        QString author;
        QString description;
        QString icon;
        QString qsbUrl;
        QString sourceDir;
        bool builtin = false;
        ModConfig modConfig;
        ModelConfig modelConfig;
        QVector<AssetDef> assets;
        QVector<ParamDef> params;
    };

    struct RemixState {
        QHash<QString, double> floats;
        QHash<QString, QString> colors;
        QHash<QString, QString> files;
    };

    explicit ShaderPresetManager(QObject *parent = nullptr);

    QVariantList presets() const;
    QString presetsDir() const { return m_userDir; }
    bool liveActive() const { return m_liveActive; }
    QVariantMap livePreset() const { return m_livePreset; }

    void applyLivePreview(const QString &qsbPath, const QString &jsonPath,
                          const QString &name,
                          const std::array<float, kMaxFloatSlots> &floatSlots,
                          const std::array<QColor, kColorSlots> &colorSlots);
    void setLiveState(const std::array<float, kMaxFloatSlots> &floatSlots,
                      const std::array<QColor, kColorSlots> &colorSlots);
    void clearLivePreview();
    void refreshPresets();

    Q_INVOKABLE QVariantMap presetById(const QString &presetId) const;
    Q_INVOKABLE QVector4D paramBank(const QString &presetId, int bankIndex) const;
    Q_INVOKABLE QVector4D modulatedParamBank(const QString &presetId, int bankIndex,
                                             double timeSec, double bass, double mid, double high) const;
    Q_INVOKABLE bool presetHasModulation(const QString &presetId) const;
    Q_INVOKABLE QColor colorSlot(const QString &presetId, int slotIndex) const;
    Q_INVOKABLE QUrl textureSlotUrl(const QString &presetId, int slotIndex) const;
    Q_INVOKABLE QUrl activeModelUrl(const QString &presetId) const;
    Q_INVOKABLE QVariantMap modelConfig(const QString &presetId) const;
    // Legacy convenience for v1 callers (bank 0).
    Q_INVOKABLE QVector4D paramVector(const QString &presetId) const { return paramBank(presetId, 0); }

    Q_INVOKABLE void setParamValue(const QString &presetId, const QString &paramId, double value);
    Q_INVOKABLE void setParamXY(const QString &presetId, const QString &paramId, double x, double y);
    Q_INVOKABLE void setColorValue(const QString &presetId, const QString &paramId, const QString &hex);
    Q_INVOKABLE void setFileParamValue(const QString &presetId, const QString &paramId, const QUrl &fileUrl);
    Q_INVOKABLE void resetPresetParams(const QString &presetId);
    Q_INVOKABLE QString importPresetFromUrl(const QUrl &url);
    Q_INVOKABLE bool deletePreset(const QString &presetId);
    Q_INVOKABLE void openPresetsFolder() const;
    Q_INVOKABLE bool copyShaderSpec() const;
    Q_INVOKABLE bool launchEditor(const QString &presetId = QString()) const;
    Q_INVOKABLE void stopLivePreview();

signals:
    void presetsChanged();
    void paramsChanged(const QString &presetId);
    void livePreviewChanged();

private:
    void reload();
    void loadPresetJson(const QString &jsonPath, const QString &baseUrl, bool builtin);
    void loadRemixes();
    void saveRemixes() const;
    QVariantMap toVariantMap(const Preset &p) const;
    const Preset *findPreset(const QString &id) const;

    QString m_userDir;
    QVector<Preset> m_presets;
    QHash<QString, RemixState> m_remixes;

    bool m_liveActive = false;
    QVariantMap m_livePreset;
    std::array<float, kMaxFloatSlots> m_liveFloats {};
    std::array<QColor, kColorSlots> m_liveColors {
        QColor(QStringLiteral("#8B5CF6")),
        QColor(QStringLiteral("#22D3EE")),
        QColor(QStringLiteral("#F472B6")),
        QColor(QStringLiteral("#070812"))
    };
};
