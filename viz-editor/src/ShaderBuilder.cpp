#include "ShaderBuilder.h"
#include "GlslHighlighter.h"
#include "HistoryManager.h"
#include "LiveBridge.h"
#include "MaskPainter.h"
#include "ProjectModel.h"
#include "ShaderCatalog.h"

#include <QBuffer>
#include <QClipboard>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTimer>
#include <QWindow>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;

QString sanitizeId(const QString &raw) {
    QString out;
    out.reserve(raw.size());
    for (QChar ch : raw.toLower()) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-')) out.append(ch);
        else if (ch == QLatin1Char(' ')) out.append(QLatin1Char('_'));
    }
    return out.isEmpty() ? QStringLiteral("custom_visual") : out;
}

const char *kV2Header = R"GLSL(#version 440

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    float qt_Opacity;
    float uTime;
    float uBeat;
    float uBass;
    float uMid;
    float uTreble;
    vec2  uResolution;
    vec4  uAccent;
    vec4  uSecondary;
    vec4  uBgColor;
    vec4  uP0;     // slots 0..3   (Scene)
    vec4  uP1;     // slots 4..7   (Audio + Kaleidoscope)
    vec4  uP2;     // slots 8..11  (RGB Split + Scanlines)
    vec4  uP3;     // slots 12..15 (Vignette + Glow + UseTheme + Glitch)
    vec4  uP4;     // slots 16..19 (XY Warp + Custom)
    vec4  uP5;     // slots 20..23 (Custom)
    vec4  uP6;     // slots 24..27 (Custom)
    vec4  uP7;     // slots 28..31 (Custom)
    vec4  uColor0; // Primary custom color
    vec4  uColor1; // Secondary custom color
    vec4  uColor2; // Highlight custom color
    vec4  uColor3; // Extra custom color
    vec4  uBands0;
    vec4  uBands1;
    vec4  uBands2;
    vec4  uBands3;
    vec4  uBands4;
    vec4  uBands5;
    vec4  uBands6;
    vec4  uBands7;
};

float bandVal(int i) {
    if (i < 4) {
        if (i == 0) return uBands0.x;
        if (i == 1) return uBands0.y;
        if (i == 2) return uBands0.z;
        return uBands0.w;
    } else if (i < 8) {
        if (i == 4) return uBands1.x;
        if (i == 5) return uBands1.y;
        if (i == 6) return uBands1.z;
        return uBands1.w;
    } else if (i < 12) {
        if (i == 8) return uBands2.x;
        if (i == 9) return uBands2.y;
        if (i == 10) return uBands2.z;
        return uBands2.w;
    } else if (i < 16) {
        if (i == 12) return uBands3.x;
        if (i == 13) return uBands3.y;
        if (i == 14) return uBands3.z;
        return uBands3.w;
    } else if (i < 20) {
        if (i == 16) return uBands4.x;
        if (i == 17) return uBands4.y;
        if (i == 18) return uBands4.z;
        return uBands4.w;
    } else if (i < 24) {
        if (i == 20) return uBands5.x;
        if (i == 21) return uBands5.y;
        if (i == 22) return uBands5.z;
        return uBands5.w;
    } else if (i < 28) {
        if (i == 24) return uBands6.x;
        if (i == 25) return uBands6.y;
        if (i == 26) return uBands6.z;
        return uBands6.w;
    }
    if (i == 28) return uBands7.x;
    if (i == 29) return uBands7.y;
    if (i == 30) return uBands7.z;
    return uBands7.w;
}

float specAt(float u) {
    float x = clamp(u, 0.0, 1.0) * 31.0;
    int i0 = int(floor(x));
    int i1 = min(31, i0 + 1);
    return mix(bandVal(i0), bandVal(i1), fract(x));
}

mat2 rot2(float a) {
    float c = cos(a);
    float s = sin(a);
    return mat2(c, -s, s, c);
}
)GLSL";

ShaderBuilder::ParamDef makeFloat(const QString &id, const QString &label, const QString &group,
                                  int slot, double minV, double maxV, double defV,
                                  double step = 0.05, bool exposed = false,
                                  const QString &mod = QStringLiteral("none")) {
    ShaderBuilder::ParamDef d;
    d.id = id; d.type = QStringLiteral("float"); d.label = label; d.group = group;
    d.slot = slot; d.exposed = exposed; d.mod = mod;
    d.minVal = minV; d.maxVal = maxV; d.defaultVal = defV; d.value = defV; d.step = step;
    return d;
}

ShaderBuilder::ParamDef makeBool(const QString &id, const QString &label, const QString &group,
                                 int slot, bool defV, bool exposed = false) {
    ShaderBuilder::ParamDef d;
    d.id = id; d.type = QStringLiteral("bool"); d.label = label; d.group = group;
    d.slot = slot; d.exposed = exposed;
    d.minVal = 0.0; d.maxVal = 1.0; d.defaultVal = defV ? 1.0 : 0.0;
    d.value = d.defaultVal; d.step = 1.0;
    return d;
}

ShaderBuilder::ParamDef makeChoice(const QString &id, const QString &label, const QString &group,
                                   int slot, const QStringList &opts, int defIdx, bool exposed = false) {
    ShaderBuilder::ParamDef d;
    d.id = id; d.type = QStringLiteral("choice"); d.label = label; d.group = group;
    d.slot = slot; d.exposed = exposed; d.options = opts;
    d.minVal = 0.0; d.maxVal = std::max(0, static_cast<int>(opts.size()) - 1);
    d.defaultVal = std::clamp(defIdx, 0, static_cast<int>(d.maxVal));
    d.value = d.defaultVal; d.step = 1.0;
    return d;
}

ShaderBuilder::ParamDef makeColor(const QString &id, const QString &label, const QString &group,
                                  int slot, const QString &hex, bool exposed = false) {
    ShaderBuilder::ParamDef d;
    d.id = id; d.type = QStringLiteral("color"); d.label = label; d.group = group;
    d.slot = slot; d.exposed = exposed; d.defaultColor = hex; d.color = hex;
    return d;
}

ShaderBuilder::ParamDef makeXY(const QString &id, const QString &label, const QString &group,
                               int slot, double defX = 0.0, double defY = 0.0, bool exposed = false) {
    ShaderBuilder::ParamDef d;
    d.id = id; d.type = QStringLiteral("xy"); d.label = label; d.group = group;
    d.slot = slot; d.exposed = exposed;
    d.minVal = -1.0; d.maxVal = 1.0; d.defaultVal = defX; d.value = defX; d.valueY = defY; d.step = 0.02;
    return d;
}

QString uniformNameFor(const ShaderBuilder::ParamDef &d) {
    static const char *kC[] = { "x", "y", "z", "w" };
    if (d.type == QLatin1String("color")) return QStringLiteral("uColor%1").arg(d.slot);
    if (d.type == QLatin1String("file")) {
        if (d.fileKind == QLatin1String("image")) return QStringLiteral("uTex%1").arg(d.slot);
        if (d.fileKind == QLatin1String("model")) return QStringLiteral("Model3D");
        return QStringLiteral("asset");
    }
    if (d.type == QLatin1String("xy")) {
        return QStringLiteral("vec2(uP%1.%2, uP%3.%4)")
            .arg(d.slot / 4).arg(QLatin1String(kC[d.slot % 4]))
            .arg((d.slot + 1) / 4).arg(QLatin1String(kC[(d.slot + 1) % 4]));
    }
    return QStringLiteral("uP%1.%2").arg(d.slot / 4).arg(QLatin1String(kC[d.slot % 4]));
}

QString classifyAssetKind(const QString &extLower) {
    if (extLower == QLatin1String("png") || extLower == QLatin1String("jpg")
        || extLower == QLatin1String("jpeg") || extLower == QLatin1String("bmp")
        || extLower == QLatin1String("webp")) {
        return QStringLiteral("image");
    }
    if (extLower == QLatin1String("obj") || extLower == QLatin1String("glb")
        || extLower == QLatin1String("gltf") || extLower == QLatin1String("stl")) {
        return QStringLiteral("model");
    }
    if (extLower == QLatin1String("ttf") || extLower == QLatin1String("otf")
        || extLower == QLatin1String("woff") || extLower == QLatin1String("woff2")) {
        return QStringLiteral("font");
    }
    return QStringLiteral("data");
}

QString formatFileSize(qint64 bytes) {
    if (bytes >= 1024 * 1024) return QStringLiteral("%1 MB").arg(QString::number(bytes / (1024.0 * 1024.0), 'f', 1));
    if (bytes >= 1024) return QStringLiteral("%1 KB").arg(QString::number(bytes / 1024.0, 'f', 1));
    return QStringLiteral("%1 B").arg(bytes);
}

QString safeAssetFileName(const QString &fileName) {
    const QFileInfo fi(fileName);
    const QString stem = sanitizeId(fi.completeBaseName());
    const QString ext = fi.suffix().toLower();
    return ext.isEmpty() ? stem : (stem + QLatin1Char('.') + ext);
}
} // namespace

ShaderBuilder::ShaderBuilder(LiveBridge *bridge, QObject *parent)
    : QObject(parent),
      m_bridge(bridge),
      m_compileTimer(new QTimer(this)),
      m_proc(new QProcess(this)) {
    m_qsbBin = findQsbExecutable();

    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_visualizersDir = QDir(dataDir).filePath(QStringLiteral("visualizers"));
    m_liveDir = QDir(m_visualizersDir).filePath(QStringLiteral("_live_preview"));
    m_autosaveDir = QDir(m_visualizersDir).filePath(QStringLiteral("_autosave"));
    QDir().mkpath(m_liveDir);
    QDir().mkpath(QDir(m_liveDir).filePath(QStringLiteral("assets/masks")));

    m_history = new HistoryManager(m_autosaveDir, this);
    connect(m_history, &HistoryManager::changed, this, &ShaderBuilder::historyChanged);
    if (m_history->hasRecoverySnapshot()) {
        m_hasRecovery = true;
        m_recoveryTime = m_history->recoveryTimestamp();
    }
    m_history->startSession();

    m_compileTimer->setSingleShot(true);
    m_compileTimer->setInterval(250); // Phase 4 debounced forgiving live-coding
    connect(m_compileTimer, &QTimer::timeout, this, &ShaderBuilder::compileNow);

    m_glslHistoryTimer = new QTimer(this);
    m_glslHistoryTimer->setSingleShot(true);
    m_glslHistoryTimer->setInterval(650); // Coalesce typing bursts into 1 Undo snapshot
    connect(m_glslHistoryTimer, &QTimer::timeout, this, &ShaderBuilder::flushPendingGlslHistory);

    connect(m_proc, qOverload<int, QProcess::ExitStatus>(&QProcess::finished),
            this, [this](int exitCode, QProcess::ExitStatus) { finishCompile(exitCode); });

    if (m_bridge) {
        connect(m_bridge, &LiveBridge::connectedChanged, this, [this]() {
            if (m_bridge->connected() && m_bridge->liveSyncEnabled()) pushCurrentToSonora();
        });
    }

    refreshSavedPresets();
    ensureDefaultLayers();
    buildDefaultParamsForScene(m_baseScene);
    m_glslCode = generateGlslFromRecipe();
    resetHistoryBaseline();
    logMessage(QStringLiteral("info"), QStringLiteral("Sonora FX Studio ready (schemaVersion: 1)"));
    compileNow();
}

ShaderBuilder::~ShaderBuilder() {
    if (m_proc && m_proc->state() != QProcess::NotRunning) {
        m_proc->kill();
        m_proc->waitForFinished(300);
    }
    if (!m_liveDir.isEmpty()) QDir(m_liveDir).removeRecursively();
}

QString ShaderBuilder::findQsbExecutable() {
    const QString env = qEnvironmentVariable("SONORA_QSB_PATH");
    if (!env.isEmpty() && QFileInfo::exists(env)) return env;
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    const QString beside = QDir(appDir).filePath(QStringLiteral("qsb.exe"));
#else
    const QString beside = QDir(appDir).filePath(QStringLiteral("qsb"));
#endif
    if (QFileInfo::exists(beside)) return beside;
    const QString onPath = QStandardPaths::findExecutable(QStringLiteral("qsb"));
    if (!onPath.isEmpty()) return onPath;
#ifdef SONORA_QSB_HINT
    const QString hint = QString::fromUtf8(SONORA_QSB_HINT);
    if (QFileInfo::exists(hint)) return hint;
#endif
    return {};
}

void ShaderBuilder::buildDefaultParamsForScene(int scene) {
    m_params.clear();
    // Only the 4 core Scene knobs default to exposed=true so Sonora's dock stays minimal & clean!
    switch (scene) {
    case 0:
        m_params << makeFloat("speed", "Speed", "Scene", 0, 0.2, 2.5, 1.0, 0.05, true)
                 << makeFloat("twist", "Twist", "Scene", 1, 0.0, 2.5, 0.9, 0.05, true, "lfo")
                 << makeFloat("density", "Ring Glow", "Scene", 2, 0.3, 2.4, 1.15, 0.05, true)
                 << makeFloat("shape", "Round ↔ Square", "Scene", 3, 0.0, 1.0, 0.15, 0.05, true);
        break;
    case 1:
        m_params << makeFloat("ripple", "Ripple", "Scene", 0, 0.0, 2.0, 1.0, 0.05, true, "bass")
                 << makeFloat("spin", "Spin", "Scene", 1, 0.0, 2.5, 0.9, 0.05, true)
                 << makeFloat("corona", "Corona Glow", "Scene", 2, 0.3, 2.4, 1.1, 0.05, true)
                 << makeFloat("zoom", "Camera Zoom", "Scene", 3, 1.9, 4.8, 3.0, 0.05, true);
        break;
    case 2:
        m_params << makeFloat("speed", "Flight Speed", "Scene", 0, 0.2, 2.5, 1.0, 0.05, true)
                 << makeFloat("height", "Mountains", "Scene", 1, 0.2, 2.2, 1.0, 0.05, true, "bass")
                 << makeFloat("grid", "Grid Glow", "Scene", 2, 0.3, 2.4, 1.15, 0.05, true)
                 << makeFloat("sun", "Sun Size", "Scene", 3, 0.12, 0.42, 0.24, 0.01, true);
        break;
    case 3:
        m_params << makeFloat("spin", "Spin", "Scene", 0, 0.1, 2.5, 1.0, 0.05, true)
                 << makeFloat("spread", "Spread", "Scene", 1, 0.4, 2.0, 1.0, 0.05, true)
                 << makeFloat("starGlow", "Star Glow", "Scene", 2, 0.3, 2.4, 1.2, 0.05, true, "high")
                 << makeFloat("warp", "Spiral Warp", "Scene", 3, 0.0, 2.0, 0.7, 0.05, true);
        break;
    case 4:
        m_params << makeFloat("speed", "Flow Speed", "Scene", 0, 0.2, 2.5, 1.0, 0.05, true)
                 << makeFloat("scale", "Wave Scale", "Scene", 1, 0.5, 3.0, 1.4, 0.05, true)
                 << makeFloat("energy", "Intensity", "Scene", 2, 0.3, 2.4, 1.15, 0.05, true)
                 << makeFloat("warp", "Warp", "Scene", 3, 0.2, 2.5, 1.0, 0.05, true, "lfo");
        break;
    default: // 5 = 3D Hyper Vortex
        m_params << makeFloat("speed", "Vortex Speed", "Scene", 0, 0.2, 2.5, 1.1, 0.05, true)
                 << makeFloat("rings", "Ring Count", "Scene", 1, 4.0, 20.0, 10.0, 0.5, true)
                 << makeFloat("depth", "Tunnel Pull", "Scene", 2, 0.3, 2.4, 1.15, 0.05, true)
                 << makeFloat("swirl", "Swirl", "Scene", 3, 0.0, 3.0, 1.2, 0.05, true, "lfo");
        break;
    }

    // Studio-only by default (user can click the eye pin to expose ANY of these inside Sonora!)
    m_params << makeBool("beatZoom", "Beat Zoom", "Audio", 4, true, false)
             << makeFloat("beatShake", "Beat Shake", "Audio", 5, 0.0, 2.0, 0.65, 0.05, false)
             << makeFloat("audioReact", "Audio Punch", "Audio", 6, 0.2, 2.5, 1.0, 0.05, false);

    m_params << makeChoice("kaleidoscope", "Kaleidoscope", "Effects", 7, { "Off", "2×", "4×", "6×", "8×" }, 0, false)
             << makeBool("rgbSplit", "RGB Split", "Effects", 8, false, false)
             << makeFloat("rgbAmount", "RGB Strength", "Effects", 9, 0.1, 2.5, 1.0, 0.05, false)
             << makeBool("scanlines", "CRT Scanlines", "Effects", 10, false, false)
             << makeFloat("scanAmount", "Scan Depth", "Effects", 11, 0.05, 0.5, 0.18, 0.01, false)
             << makeBool("vignette", "Vignette", "Effects", 12, true, false)
             << makeFloat("glowBoost", "Master Glow", "Effects", 13, 0.4, 2.2, 1.15, 0.05, false)
             << makeFloat("glitch", "Glitch Bands", "Effects", 15, 0.0, 1.5, 0.0, 0.05, false)
             << makeXY("xyOffset", "XY Camera Offset", "Effects", 16, 0.0, 0.0, false);

    m_params << makeBool("useTheme", "Follow Sonora Theme", "Colors", 14, true, false)
             << makeColor("primaryColor", "Primary", "Colors", 0, QStringLiteral("#00F0FF"), false)
             << makeColor("secondaryColor", "Secondary", "Colors", 1, QStringLiteral("#FF2A85"), false)
             << makeColor("highlightColor", "Highlight", "Colors", 2, QStringLiteral("#FFFFFF"), false);

    emit paramsChanged();
}

int ShaderBuilder::exposedCount() const {
    int n = 0;
    for (const ParamDef &d : m_params) if (d.exposed) ++n;
    return n;
}

QVariantList ShaderBuilder::params() const {
    QVariantList out;
    out.reserve(m_params.size());
    for (const ParamDef &d : m_params) {
        out.append(QVariantMap{
            { QStringLiteral("id"), d.id },
            { QStringLiteral("type"), d.type },
            { QStringLiteral("label"), d.label },
            { QStringLiteral("group"), d.group },
            { QStringLiteral("slot"), d.slot },
            { QStringLiteral("uniform"), uniformNameFor(d) },
            { QStringLiteral("exposed"), d.exposed },
            { QStringLiteral("mod"), d.mod },
            { QStringLiteral("modAmount"), d.modAmount },
            { QStringLiteral("min"), d.minVal },
            { QStringLiteral("max"), d.maxVal },
            { QStringLiteral("defaultValue"), d.defaultVal },
            { QStringLiteral("value"), d.value },
            { QStringLiteral("valueY"), d.valueY },
            { QStringLiteral("step"), d.step },
            { QStringLiteral("options"), d.options },
            { QStringLiteral("defaultColor"), d.defaultColor },
            { QStringLiteral("color"), d.color },
            { QStringLiteral("fileKind"), d.fileKind },
            { QStringLiteral("filePath"), d.filePath }
        });
    }
    return out;
}

QString ShaderBuilder::liveAssetsDir() const {
    return QDir(m_liveDir).filePath(QStringLiteral("assets"));
}

QVariantList ShaderBuilder::assets() const {
    ProjectModel pm = toProjectModel();
    pm.recomputeAssetRefCounts();
    QVariantList out;
    out.reserve(pm.assets.size());
    for (const auto &a : pm.assets) {
        const QString fullPath = QDir(m_liveDir).filePath(a.file);
        QString uni = QStringLiteral("asset");
        if (a.kind == QLatin1String("image") && a.slot >= 0) uni = QStringLiteral("uTex%1").arg(a.slot);
        else if (a.kind == QLatin1String("model")) uni = (a.slot == 0) ? QStringLiteral("Active 3D") : QStringLiteral("Model");
        else if (a.kind == QLatin1String("mask")) uni = QStringLiteral("Mask");
        else if (a.kind == QLatin1String("font")) uni = QStringLiteral("Font");
        QString resText;
        if ((a.kind == QLatin1String("image") || a.kind == QLatin1String("mask")) && QFileInfo::exists(fullPath)) {
            QImageReader reader(fullPath);
            const QSize sz = reader.size();
            if (sz.isValid()) resText = QStringLiteral("%1×%2").arg(sz.width()).arg(sz.height());
        }
        out.append(QVariantMap{
            { QStringLiteral("id"), a.id },
            { QStringLiteral("name"), a.name },
            { QStringLiteral("file"), a.file },
            { QStringLiteral("kind"), a.kind },
            { QStringLiteral("slot"), a.slot },
            { QStringLiteral("size"), a.size },
            { QStringLiteral("sizeText"), formatFileSize(a.size) },
            { QStringLiteral("resolution"), resText },
            { QStringLiteral("url"), QFileInfo::exists(fullPath) ? QUrl::fromLocalFile(fullPath).toString() : QString() },
            { QStringLiteral("uniform"), uni },
            { QStringLiteral("exposed"), a.exposed },
            { QStringLiteral("wrapMode"), a.wrapMode },
            { QStringLiteral("filterMode"), a.filterMode },
            { QStringLiteral("mipmaps"), a.mipmaps },
            { QStringLiteral("refCount"), a.refCount }
        });
    }
    return out;
}

void ShaderBuilder::ensureDefaultLayers() {
    if (!m_layers.isEmpty()) return;
    ProjectModel::Layer baseLayer;
    baseLayer.id = QStringLiteral("layer_shader_main");
    baseLayer.name = QStringLiteral("Main Shader");
    baseLayer.type = QStringLiteral("shader");
    baseLayer.visible = true;
    baseLayer.opacity = 1.0;
    baseLayer.blendMode = QStringLiteral("normal");
    baseLayer.shaderRef = QStringLiteral("shaders/main.frag");
    m_layers.push_back(std::move(baseLayer));
    if (m_selectedLayerId.isEmpty()) m_selectedLayerId = QStringLiteral("layer_shader_main");
}

QVariantList ShaderBuilder::layers() const {
    QVariantList out;
    out.reserve(m_layers.size());
    for (const auto &l : m_layers) {
        out.append(QVariantMap{
            { QStringLiteral("id"), l.id },
            { QStringLiteral("name"), l.name },
            { QStringLiteral("type"), l.type },
            { QStringLiteral("visible"), l.visible },
            { QStringLiteral("opacity"), l.opacity },
            { QStringLiteral("blendMode"), l.blendMode },
            { QStringLiteral("shaderRef"), l.shaderRef },
            { QStringLiteral("assetRef"), l.assetRef },
            { QStringLiteral("locked"), l.properties.value(QStringLiteral("locked")).toBool(false) },
            { QStringLiteral("maskType"), l.mask.type },
            { QStringLiteral("maskAssetRef"), l.mask.assetRef },
            { QStringLiteral("hasMask"), l.mask.type != QLatin1String("none") && !l.mask.type.isEmpty() }
        });
    }
    return out;
}

QVariantMap ShaderBuilder::selectedAsset() const {
    if (m_selectedAssetId.isEmpty()) return {};
    if (m_selectedAssetId == QLatin1String("__shader_main__")) {
        return QVariantMap{
            { QStringLiteral("id"), QStringLiteral("__shader_main__") },
            { QStringLiteral("name"), QStringLiteral("main.frag") },
            { QStringLiteral("file"), QStringLiteral("shaders/main.frag") },
            { QStringLiteral("kind"), QStringLiteral("shader") },
            { QStringLiteral("sizeText"), formatFileSize(m_glslCode.toUtf8().size()) },
            { QStringLiteral("uniformCount"), m_params.size() + 12 },
            { QStringLiteral("compileStatus"), m_errorText.isEmpty() ? QStringLiteral("OK") : QStringLiteral("ERROR") }
        };
    }
    for (const QVariant &v : assets()) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("id")).toString() == m_selectedAssetId) return m;
    }
    return {};
}

void ShaderBuilder::setMaskPainter(MaskPainter *mask) {
    m_mask = mask;
    if (m_mask) {
        loadMaskIntoPainterForLayer(m_selectedLayerId);
    }
}

void ShaderBuilder::saveMaskPngForLayer(const QString &layerId) {
    if (!m_mask || layerId.isEmpty() || !m_mask->imagePtr() || m_mask->imagePtr()->isNull()) return;
    QByteArray pngBytes;
    QBuffer buf(&pngBytes);
    if (buf.open(QIODevice::WriteOnly) && m_mask->imagePtr()->save(&buf, "PNG")) {
        m_layerMaskPngs.insert(layerId, pngBytes);
    }
}

void ShaderBuilder::syncActiveMaskBufferToLayer() {
    saveMaskPngForLayer(m_selectedLayerId);
}

void ShaderBuilder::loadMaskIntoPainterForLayer(const QString &layerId) {
    if (!m_mask) return;
    ProjectModel::Layer found;
    bool hasLayer = false;
    for (const auto &l : m_layers) {
        if (l.id == layerId) { found = l; hasLayer = true; break; }
    }
    const bool prevBlocked = m_mask->blockSignals(true);
    if (m_layerMaskPngs.contains(layerId)) {
        QImage img;
        if (img.loadFromData(m_layerMaskPngs.value(layerId), "PNG") && !img.isNull()) {
            const QString tmp = QDir(m_autosaveDir).filePath(QStringLiteral("_mask_restore.png"));
            img.save(tmp, "PNG");
            m_mask->loadMaskImage(tmp);
            QFile::remove(tmp);
        }
    } else if (hasLayer && !found.mask.assetRef.isEmpty()) {
        const QString full = resolveAssetPath(found.mask.assetRef);
        if (!full.isEmpty()) m_mask->loadMaskImage(full);
        else m_mask->clearMask(255);
    } else {
        m_mask->clearMask(255);
    }
    if (hasLayer) {
        m_mask->setInvertMask(found.mask.invert);
        m_mask->setShapeFeather(found.mask.feather);
        m_mask->setShapeExpansion(found.mask.expansion);
        const QString mt = found.mask.type.toLower();
        m_mask->setMaskMode(mt);
        m_mask->setPaintMode(mt == QLatin1String("paint"));
    } else {
        m_mask->setMaskMode(QStringLiteral("none"));
        m_mask->setPaintMode(false);
    }
    m_mask->blockSignals(prevBlocked);
    emit m_mask->maskChanged();
    emit m_mask->toolChanged();
}

void ShaderBuilder::setCameraMode(const QString &mode) {
    const QString m = (mode.toLower() == QLatin1String("3d")) ? QStringLiteral("3d") : QStringLiteral("2d");
    if (m_cameraMode == m) return;
    m_cameraMode = m;
    emit cameraChanged();
    commitHistory(QStringLiteral("Camera Mode %1").arg(m.toUpper()));
}

void ShaderBuilder::setCameraRig(const QString &rig) {
    const QString r = rig.trimmed().toLower();
    if (r.isEmpty() || m_cameraRig == r) return;
    m_cameraRig = r;
    emit cameraChanged();
    commitHistory(QStringLiteral("Camera Rig"));
}

void ShaderBuilder::setCameraOrbit(bool orbit) {
    if (m_cameraOrbit == orbit) return;
    m_cameraOrbit = orbit;
    emit cameraChanged();
}

void ShaderBuilder::selectLayer(const QString &layerId) {
    if (m_selectedLayerId == layerId && m_selectedAssetId.isEmpty()) return;
    if (m_selectedLayerId != layerId) {
        saveMaskPngForLayer(m_selectedLayerId);
        m_selectedLayerId = layerId;
        loadMaskIntoPainterForLayer(m_selectedLayerId);
    }
    m_selectedAssetId.clear();
    emit selectionChanged();
}

void ShaderBuilder::selectAsset(const QString &assetId) {
    if (m_selectedAssetId == assetId) return;
    m_selectedAssetId = assetId;
    emit selectionChanged();
}

QString ShaderBuilder::addLayer(const QString &type, const QString &name, const QString &assetOrShaderRef) {
    ensureDefaultLayers();
    ProjectModel::Layer l;
    l.id = QStringLiteral("layer_%1_%2").arg(type.toLower()).arg(m_layers.size() + 1);
    l.name = name.trimmed().isEmpty() ? QStringLiteral("Layer %1").arg(m_layers.size() + 1) : name.trimmed();
    l.type = type.toLower();
    l.visible = true;
    l.opacity = 1.0;
    l.blendMode = (l.type == QLatin1String("fx")) ? QStringLiteral("additive") : QStringLiteral("normal");
    if (l.type == QLatin1String("shader")) l.shaderRef = assetOrShaderRef.isEmpty() ? QStringLiteral("shaders/main.frag") : assetOrShaderRef;
    else l.assetRef = assetOrShaderRef;
    m_layers.push_back(l);
    m_selectedLayerId = l.id;
    m_selectedAssetId.clear();
    emit layersChanged();
    emit selectionChanged();
    emit assetsChanged();
    commitHistory(QStringLiteral("Add Layer %1").arg(l.name));
    logMessage(QStringLiteral("info"), QStringLiteral("Added layer “%1” (%2)").arg(l.name, l.type));
    return l.id;
}

void ShaderBuilder::removeLayer(const QString &layerId) {
    if (m_layers.size() <= 1) return;
    for (int i = 0; i < m_layers.size(); ++i) {
        if (m_layers[i].id != layerId) continue;
        const QString name = m_layers[i].name;
        m_layers.removeAt(i);
        if (m_selectedLayerId == layerId) {
            m_selectedLayerId = m_layers.isEmpty() ? QString() : m_layers.first().id;
        }
        emit layersChanged();
        emit selectionChanged();
        emit assetsChanged();
        commitHistory(QStringLiteral("Remove Layer %1").arg(name));
        return;
    }
}

void ShaderBuilder::reorderLayer(int fromIndex, int toIndex) {
    if (fromIndex < 0 || fromIndex >= m_layers.size() || toIndex < 0 || toIndex >= m_layers.size() || fromIndex == toIndex) {
        return;
    }
    m_layers.move(fromIndex, toIndex);
    emit layersChanged();
    commitHistory(QStringLiteral("Reorder Layers"));
}

void ShaderBuilder::setLayerProp(const QString &layerId, const QString &key, const QVariant &value) {
    for (auto &l : m_layers) {
        if (l.id != layerId) continue;
        if (key == QLatin1String("name")) l.name = value.toString();
        else if (key == QLatin1String("visible")) l.visible = value.toBool();
        else if (key == QLatin1String("opacity")) l.opacity = std::clamp(value.toDouble(), 0.0, 1.0);
        else if (key == QLatin1String("blendMode")) l.blendMode = value.toString().toLower();
        else if (key == QLatin1String("locked")) l.properties.insert(QStringLiteral("locked"), value.toBool());
        else if (key == QLatin1String("maskAssetRef")) {
            l.mask.assetRef = value.toString();
            l.mask.type = l.mask.assetRef.isEmpty() ? QStringLiteral("none") : QStringLiteral("image");
        } else if (key == QLatin1String("maskType")) {
            l.mask.type = value.toString().toLower();
        } else if (key == QLatin1String("maskInvert")) {
            l.mask.invert = value.toBool();
        } else if (key == QLatin1String("maskFeather")) {
            l.mask.feather = std::clamp(value.toDouble(), 0.0, 0.5);
        } else if (key == QLatin1String("maskExpansion")) {
            l.mask.expansion = std::clamp(value.toDouble(), -0.4, 0.4);
        }
        emit layersChanged();
        emit assetsChanged();
        commitHistory(QStringLiteral("Layer %1").arg(key));
        return;
    }
}

bool ShaderBuilder::renameAsset(const QString &assetId, const QString &newName) {
    const QString clean = safeAssetFileName(newName);
    if (clean.isEmpty()) return false;
    for (auto &a : m_assets) {
        if (a.id != assetId) continue;
        const QString oldRel = a.file;
        const QString dirPrefix = QFileInfo(oldRel).path();
        const QString newRel = (dirPrefix.isEmpty() || dirPrefix == QLatin1String("."))
            ? clean
            : (dirPrefix + QLatin1Char('/') + clean);
        const QString oldFull = QDir(m_liveDir).filePath(oldRel);
        const QString newFull = QDir(m_liveDir).filePath(newRel);
        if (oldFull != newFull) {
            if (QFileInfo::exists(newFull)) return false;
            if (QFileInfo::exists(oldFull) && !QFile::rename(oldFull, newFull)) return false;
        }
        a.name = newName.trimmed().isEmpty() ? clean : newName.trimmed();
        a.file = newRel;
        for (auto &l : m_layers) {
            if (l.assetRef == oldRel) l.assetRef = newRel;
            if (l.mask.assetRef == oldRel) l.mask.assetRef = newRel;
        }
        for (auto &p : m_params) {
            if (p.type == QLatin1String("file") && p.filePath == oldRel) p.filePath = newRel;
        }
        emit assetsChanged();
        emit layersChanged();
        emit paramsChanged();
        emit selectionChanged();
        commitHistory(QStringLiteral("Rename Asset"));
        pushCurrentToSonora();
        logMessage(QStringLiteral("info"), QStringLiteral("Renamed asset to “%1”").arg(a.name));
        return true;
    }
    return false;
}

namespace {
QString buildTemplateGlsl(const QString &kHeader, const QString &id) {
    return ShaderCatalog::buildGlslForId(kHeader, id);
}
} // namespace

QVariantList ShaderBuilder::projectTemplates() const {
    return ShaderCatalog::templatesAsVariantList();
}

void ShaderBuilder::createFromTemplate(const QString &templateId) {
    const auto *tpl = ShaderCatalog::findTemplate(templateId);
    newProject(false);
    const bool openEditor = tpl ? tpl->openEditor : (templateId == QLatin1String("shader_playground"));
    const bool circleMask = tpl ? tpl->enableCircleMask : (templateId == QLatin1String("depth_sandwich"));
    const QString camMode = tpl ? tpl->cameraMode : QStringLiteral("2d");
    m_cameraMode = camMode;

    if (templateId == QLatin1String("synthwave_glitch")) {
        m_presetName = tpl ? tpl->name : QStringLiteral("Synthwave Glitch Tunnel");
        setBaseScene(0);
        setParamValue(QStringLiteral("rgbSplit"), 1.0);
        setParamValue(QStringLiteral("scanlines"), 1.0);
        setParamValue(QStringLiteral("glitch"), 0.42);
    } else {
        m_presetName = tpl ? tpl->name : templateId;
        const QString glsl = buildTemplateGlsl(QString::fromUtf8(kV2Header), templateId);
        m_useCustomCode = true;
        m_glslCode = glsl.isEmpty() ? buildTemplateGlsl(QString::fromUtf8(kV2Header), QStringLiteral("blank_2d")) : glsl;
        parseAnnotationsFromCode();
        emit codeChanged();
        emit metaChanged();
        if (circleMask && m_mask) {
            m_mask->applyVectorShape(QStringLiteral("circle"));
            setLayerProp(m_selectedLayerId, QStringLiteral("maskType"), QStringLiteral("circle"));
            saveMaskPngForLayer(m_selectedLayerId);
        }
        compileNow();
    }

    emit cameraChanged();
    resetHistoryBaseline();
    logMessage(QStringLiteral("info"), QStringLiteral("Created project from template: %1").arg(m_presetName));
    emit templateApplied(openEditor, camMode, circleMask);
}

void ShaderBuilder::addEffectPreset(const QString &effectId) {
    if (effectId == QLatin1String("scene_tunnel")) { setBaseScene(0); return; }
    if (effectId == QLatin1String("scene_orb")) { setBaseScene(1); return; }
    if (effectId == QLatin1String("scene_terrain")) { setBaseScene(2); return; }
    if (effectId == QLatin1String("scene_galaxy")) { setBaseScene(3); return; }
    if (effectId == QLatin1String("scene_plasma")) { setBaseScene(4); return; }
    if (effectId == QLatin1String("scene_vortex")) { setBaseScene(5); return; }

    const auto *fx = ShaderCatalog::findEffect(effectId);
    if (!fx) {
        logMessage(QStringLiteral("warn"), QStringLiteral("Unknown effect id: %1").arg(effectId));
        return;
    }

    if (fx->kind == QLatin1String("generator")) {
        m_useCustomCode = true;
        m_glslCode = buildTemplateGlsl(QString::fromUtf8(kV2Header), effectId);
        parseAnnotationsFromCode();
        emit codeChanged();
        commitHistory(QStringLiteral("Apply %1").arg(fx->label));
        compileNow();
        return;
    }
    if (fx->kind == QLatin1String("hud")) {
        addLayer(QStringLiteral("hud"), fx->label);
        return;
    }
    if (fx->kind == QLatin1String("embers") || fx->kind == QLatin1String("postfx")) {
        bool recipeParamUpdated = false;
        if (!fx->recipeParamId.isEmpty()) {
            for (const ParamDef &d : m_params) {
                if (d.id == fx->recipeParamId) {
                    setParamValue(fx->recipeParamId, fx->recipeParamValue);
                    recipeParamUpdated = true;
                    break;
                }
            }
        }
        if (fx->postFxOverlayMode >= 0) {
            const QString lid = addLayer(QStringLiteral("fx"), fx->label);
            for (auto &l : m_layers) {
                if (l.id == lid) {
                    l.properties.insert(QStringLiteral("fxId"), fx->id);
                    l.properties.insert(QStringLiteral("overlayMode"), fx->postFxOverlayMode);
                    l.opacity = (fx->id == QLatin1String("fx_vignette")) ? 0.72 : 0.62;
                    l.blendMode = (fx->postFxOverlayMode == 3 || fx->postFxOverlayMode == 6)
                                      ? QStringLiteral("additive")
                                      : QStringLiteral("normal");
                    break;
                }
            }
            emit layersChanged();
            logMessage(QStringLiteral("info"), QStringLiteral("Added live GPU overlay layer: %1").arg(fx->label));
        } else if (!recipeParamUpdated) {
            logMessage(QStringLiteral("warn"),
                       QStringLiteral("“%1” requires a recipe scene with uniform '%2' — switch Base Scene or add manually in GLSL.")
                           .arg(fx->label, fx->recipeParamId));
        }
        return;
    }
}

void ShaderBuilder::clearConsole() {
    m_consoleLogs.clear();
    emit consoleChanged();
}

void ShaderBuilder::logMessage(const QString &level, const QString &text) {
    m_consoleLogs.append(QVariantMap{
        { QStringLiteral("time"), QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")) },
        { QStringLiteral("level"), level },
        { QStringLiteral("text"), text }
    });
    if (m_consoleLogs.size() > 150) m_consoleLogs.removeFirst();
    emit consoleChanged();
}

QString ShaderBuilder::maskOutputPath(const QString &layerId) const {
    const QString id = layerId.isEmpty() ? m_selectedLayerId : layerId;
    const QString dir = QDir(m_liveDir).filePath(QStringLiteral("assets/masks"));
    QDir().mkpath(dir);
    return QDir(dir).filePath(sanitizeId(id) + QStringLiteral("_mask.png"));
}

void ShaderBuilder::registerSavedMask(const QString &layerId, const QString &fullPath) {
    const QFileInfo fi(fullPath);
    if (!fi.exists()) return;
    const QString rel = QStringLiteral("assets/masks/") + fi.fileName();
    bool found = false;
    for (auto &a : m_assets) {
        if (a.file == rel) {
            a.size = fi.size();
            a.kind = QStringLiteral("mask");
            found = true;
            break;
        }
    }
    if (!found) {
        AssetDef a;
        a.id = QStringLiteral("mask_") + sanitizeId(fi.completeBaseName());
        a.name = fi.fileName();
        a.file = rel;
        a.kind = QStringLiteral("mask");
        a.size = fi.size();
        m_assets.push_back(std::move(a));
    }
    const QString id = layerId.isEmpty() ? m_selectedLayerId : layerId;
    setLayerProp(id, QStringLiteral("maskAssetRef"), rel);
    logMessage(QStringLiteral("ok"), QStringLiteral("Saved mask %1").arg(rel));
}

int ShaderBuilder::unusedAssetCount() const {
    ProjectModel pm = toProjectModel();
    pm.recomputeAssetRefCounts();
    return pm.unusedAssetCount();
}

bool ShaderBuilder::isDirty() const { return m_history && m_history->isDirty(); }
bool ShaderBuilder::canUndo() const { return m_history && m_history->canUndo(); }
bool ShaderBuilder::canRedo() const { return m_history && m_history->canRedo(); }
QString ShaderBuilder::undoLabel() const { return m_history ? m_history->undoLabel() : QString(); }
QString ShaderBuilder::redoLabel() const { return m_history ? m_history->redoLabel() : QString(); }

QString ShaderBuilder::thumbnailTempPath() const {
    return QDir(m_autosaveDir).filePath(QStringLiteral("thumbnail_tmp.png"));
}

QUrl ShaderBuilder::textureSlotUrl(int slotIndex) const {
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("file") && d.fileKind == QLatin1String("image")
            && d.slot == slotIndex && !d.filePath.isEmpty()) {
            const QString full = QDir(m_liveDir).filePath(d.filePath);
            if (QFileInfo::exists(full)) return QUrl::fromLocalFile(full);
        }
    }
    for (const AssetDef &a : m_assets) {
        if (a.kind == QLatin1String("image") && a.slot == slotIndex) {
            const QString full = QDir(m_liveDir).filePath(a.file);
            if (QFileInfo::exists(full)) return QUrl::fromLocalFile(full);
        }
    }
    return {};
}

QUrl ShaderBuilder::activeModelUrl() const {
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("file") && d.fileKind == QLatin1String("model")
            && !d.filePath.isEmpty()) {
            const QString full = QDir(m_liveDir).filePath(d.filePath);
            if (QFileInfo::exists(full)) return QUrl::fromLocalFile(full);
        }
    }
    for (const AssetDef &a : m_assets) {
        if (a.kind == QLatin1String("model") && a.slot == 0) {
            const QString full = QDir(m_liveDir).filePath(a.file);
            if (QFileInfo::exists(full)) return QUrl::fromLocalFile(full);
        }
    }
    for (const AssetDef &a : m_assets) {
        if (a.kind == QLatin1String("model")) {
            const QString full = QDir(m_liveDir).filePath(a.file);
            if (QFileInfo::exists(full)) return QUrl::fromLocalFile(full);
        }
    }
    return {};
}

QVariantMap ShaderBuilder::modelConfig() const {
    return QVariantMap{
        { QStringLiteral("renderMode"), m_modelConfig.renderMode },
        { QStringLiteral("scale"), m_modelConfig.scale },
        { QStringLiteral("spinSpeed"), m_modelConfig.spinSpeed },
        { QStringLiteral("audioPulse"), m_modelConfig.audioPulse },
        { QStringLiteral("posX"), m_modelConfig.posX },
        { QStringLiteral("posY"), m_modelConfig.posY },
        { QStringLiteral("tiltX"), m_modelConfig.tiltX },
        { QStringLiteral("opacity"), m_modelConfig.opacity },
        { QStringLiteral("primaryColor"), m_modelConfig.primaryColor },
        { QStringLiteral("secondaryColor"), m_modelConfig.secondaryColor }
    };
}

QVariantList ShaderBuilder::factoryPresets() const {
    return {
        QVariantMap{ { "index", 0 }, { "name", "Neon Singularity" }, { "desc", "Twisting 3D corridor with LFO rotation & bass zoom" }, { "c1", "#8B5CF6" }, { "c2", "#22D3EE" } },
        QVariantMap{ { "index", 1 }, { "name", "Cyber Liquid Orb" }, { "desc", "Audio-sculpted iridescent sphere with corona halo" }, { "c1", "#00F0FF" }, { "c2", "#8B5CF6" } },
        QVariantMap{ { "index", 2 }, { "name", "Sunset Canyon" },    { "desc", "Retro synthwave mountains & striped horizon sun" }, { "c1", "#FF6B2E" }, { "c2", "#FFCC40" } },
        QVariantMap{ { "index", 3 }, { "name", "Quantum Galaxy" },   { "desc", "Swirling starfield vortex with high-band sparkle" }, { "c1", "#1FEA9E" }, { "c2", "#6B7BFF" } },
        QVariantMap{ { "index", 4 }, { "name", "Prism Hyper Vortex" }, { "desc", "6× kaleidoscopic hyper-ring tunnel + RGB split" }, { "c1", "#FF2A85" }, { "c2", "#00F0FF" } }
    };
}

QVariantList ShaderBuilder::uniformChips() const {
    QVariantList out;
    const QStringList builtIns = {
        "uTime", "uBeat", "uBass", "uMid", "uTreble",
        "uResolution", "uAccent", "uSecondary", "uBgColor", "specAt(0.5)",
        "uTex0", "uTex1", "iTime", "iResolution",
        "hash21(uv)", "simplexNoise(uv)", "hsv2rgb(vec3(0.5,1,1))", "rotate2D(uTime)", "sdfCircle(uv,0.3)"
    };
    for (const QString &b : builtIns) {
        out.append(QVariantMap{ { "name", b }, { "custom", false } });
    }
    for (const ParamDef &d : m_params) {
        out.append(QVariantMap{ { "name", uniformNameFor(d) }, { "label", d.label }, { "custom", true } });
    }
    return out;
}

QVariantList ShaderBuilder::savedPresets() const {
    QVariantList out;
    const QDir dir(m_visualizersDir);
    const QStringList subdirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &sub : subdirs) {
        if (sub.startsWith(QLatin1Char('_'))) continue;
        const QString jsonPath = QDir(dir.filePath(sub)).filePath(QStringLiteral("preset.json"));
        QFile f(jsonPath);
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
        out.append(QVariantMap{
            { QStringLiteral("id"), obj.value(QStringLiteral("id")).toString(sub) },
            { QStringLiteral("name"), obj.value(QStringLiteral("name")).toString(sub) },
            { QStringLiteral("author"), obj.value(QStringLiteral("author")).toString(QStringLiteral("You")) },
            { QStringLiteral("desc"), obj.value(QStringLiteral("description")).toString() },
            { QStringLiteral("paramCount"), obj.value(QStringLiteral("params")).toArray().size() }
        });
    }
    return out;
}

void ShaderBuilder::refreshSavedPresets() { emit savedPresetsChanged(); }

double ShaderBuilder::evalLfo(double timeSec) const {
    const double phase = std::fmod(std::max(0.0, timeSec) * std::max(0.05, m_lfoRate), 1.0);
    if (m_lfoShape == QLatin1String("tri") || m_lfoShape == QLatin1String("triangle")) return 1.0 - 4.0 * std::abs(phase - 0.5);
    if (m_lfoShape == QLatin1String("saw")) return phase * 2.0 - 1.0;
    if (m_lfoShape == QLatin1String("square")) return phase < 0.5 ? 1.0 : -1.0;
    return std::sin(phase * 2.0 * kPi);
}

QVector4D ShaderBuilder::paramBank(int bankIndex) const {
    if (bankIndex < 0 || bankIndex >= kFloatBanks) return QVector4D(0, 0, 0, 0);
    const int base = bankIndex * 4;
    std::array<float, 4> v { 0.0f, 0.0f, 0.0f, 0.0f };
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("color") || d.type == QLatin1String("file")) continue;
        if (d.slot >= base && d.slot < base + 4) v[d.slot - base] = static_cast<float>(d.value);
        if (d.type == QLatin1String("xy") && d.slot + 1 >= base && d.slot + 1 < base + 4) {
            v[d.slot + 1 - base] = static_cast<float>(d.valueY);
        }
    }
    return QVector4D(v[0], v[1], v[2], v[3]);
}

QVector4D ShaderBuilder::modulatedParamBank(int bankIndex, double timeSec,
                                            double bass, double mid, double high) const {
    QVector4D vec = paramBank(bankIndex);
    if (bankIndex < 0 || bankIndex >= kFloatBanks) return vec;
    const int base = bankIndex * 4;
    float v[4] = { vec.x(), vec.y(), vec.z(), vec.w() };
    const double lfo = evalLfo(timeSec);
    for (const ParamDef &d : m_params) {
        if (d.type != QLatin1String("float") || d.slot < base || d.slot >= base + 4) continue;
        if (d.mod == QLatin1String("none") || d.mod.isEmpty()) continue;
        const double span = std::max(0.05, d.maxVal - d.minVal);
        double delta = 0.0;
        if (d.mod == QLatin1String("lfo")) delta = lfo * span * 0.30 * d.modAmount;
        else if (d.mod == QLatin1String("bass")) delta = bass * m_audioSens * span * 0.45 * d.modAmount;
        else if (d.mod == QLatin1String("mid")) delta = mid * m_audioSens * span * 0.45 * d.modAmount;
        else if (d.mod == QLatin1String("high")) delta = high * m_audioSens * span * 0.45 * d.modAmount;
        v[d.slot - base] = static_cast<float>(std::clamp(d.value + delta, d.minVal, d.maxVal));
    }
    return QVector4D(v[0], v[1], v[2], v[3]);
}

QColor ShaderBuilder::colorSlot(int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kColorSlots) return QColor(QStringLiteral("#8B5CF6"));
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("color") && d.slot == slotIndex) {
            const QColor c(d.color);
            if (c.isValid()) return c;
        }
    }
    static const char *kFb[kColorSlots] = { "#00F0FF", "#FF2A85", "#FFFFFF", "#070812" };
    return QColor(QString::fromLatin1(kFb[slotIndex]));
}

QVariantList ShaderBuilder::packFloatSlots() const {
    QVariantList out;
    out.resize(kMaxFloatSlots);
    for (int i = 0; i < kMaxFloatSlots; ++i) out[i] = 0.0;
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("color") || d.type == QLatin1String("file")) continue;
        if (d.slot >= 0 && d.slot < kMaxFloatSlots) out[d.slot] = d.value;
        if (d.type == QLatin1String("xy") && d.slot + 1 < kMaxFloatSlots) out[d.slot + 1] = d.valueY;
    }
    return out;
}

QVariantList ShaderBuilder::packColorSlots() const {
    QVariantList out;
    out.reserve(kColorSlots);
    for (int i = 0; i < kColorSlots; ++i) out.append(colorSlot(i).name(QColor::HexRgb));
    return out;
}

void ShaderBuilder::pushStateOnly() {
    if (m_bridge) m_bridge->sendStateOnly(packFloatSlots(), packColorSlots());
}

void ShaderBuilder::setBaseScene(int v) {
    v = std::clamp(v, 0, 5);
    if (m_baseScene == v && !m_useCustomCode) return;
    m_baseScene = v;
    m_useCustomCode = false;
    buildDefaultParamsForScene(v);
    emit recipeChanged();
    m_glslCode = generateGlslFromRecipe();
    emit codeChanged();
    commitHistory(QStringLiteral("Switch Scene"));
    scheduleCompile();
}

void ShaderBuilder::setPresetName(const QString &v) { if (m_presetName != v) { m_presetName = v; emit metaChanged(); commitHistory(QStringLiteral("Rename Project")); } }
void ShaderBuilder::setPresetAuthor(const QString &v) { if (m_presetAuthor != v) { m_presetAuthor = v; emit metaChanged(); commitHistory(QStringLiteral("Edit Author")); } }
void ShaderBuilder::setPresetDesc(const QString &v) { if (m_presetDesc != v) { m_presetDesc = v; emit metaChanged(); commitHistory(QStringLiteral("Edit Description")); } }
void ShaderBuilder::setLfoRate(double v) { v = std::clamp(v, 0.05, 8.0); if (!qFuzzyCompare(m_lfoRate, v)) { m_lfoRate = v; emit modConfigChanged(); commitHistory(QStringLiteral("LFO Rate")); } }
void ShaderBuilder::setLfoShape(const QString &s) { if (m_lfoShape != s) { m_lfoShape = s; emit modConfigChanged(); commitHistory(QStringLiteral("LFO Shape")); } }
void ShaderBuilder::setAudioSens(double v) { v = std::clamp(v, 0.1, 3.0); if (!qFuzzyCompare(m_audioSens, v)) { m_audioSens = v; emit modConfigChanged(); commitHistory(QStringLiteral("Audio Sensitivity")); } }
void ShaderBuilder::setAutoCompile(bool v) { if (m_autoCompile != v) { m_autoCompile = v; emit autoCompileChanged(); } }

void ShaderBuilder::setUseCustomCode(bool v) {
    if (m_useCustomCode == v) return;
    m_useCustomCode = v;
    emit codeChanged();
    if (!m_useCustomCode) {
        buildDefaultParamsForScene(m_baseScene);
        m_glslCode = generateGlslFromRecipe();
        emit codeChanged();
        scheduleCompile();
    }
    commitHistory(QStringLiteral("Toggle Custom Shader"));
}

void ShaderBuilder::setGlslCode(const QString &code) {
    if (m_glslCode == code) return;
    if (!m_restoringState && m_history && !m_glslHistoryPending) {
        m_glslHistoryPending = true;
        m_history->beginGesture(QStringLiteral("Edit Shader Code"), captureSnapshot());
    }
    m_glslCode = code;
    m_useCustomCode = true;
    emit codeChanged();
    if (!m_restoringState && m_glslHistoryTimer) {
        m_glslHistoryTimer->start();
    }
    if (m_autoCompile) scheduleCompile();
}

void ShaderBuilder::flushPendingGlslHistory() {
    if (m_glslHistoryTimer) m_glslHistoryTimer->stop();
    if (!m_glslHistoryPending) return;
    m_glslHistoryPending = false;
    if (m_history) m_history->endGesture(captureSnapshot());
}

void ShaderBuilder::resetShaderCode() {
    m_useCustomCode = false;
    m_glslCode = generateGlslFromRecipe();
    emit codeChanged();
    commitHistory(QStringLiteral("Reset Shader Code"));
    compileNow();
}

void ShaderBuilder::setParamValue(const QString &paramId, double value) {
    for (ParamDef &d : m_params) {
        if (d.id != paramId || d.type == QLatin1String("color")) continue;
        d.value = std::clamp(value, d.minVal, d.maxVal);
        emit paramsChanged();
        pushStateOnly();
        commitHistory(QStringLiteral("Adjust %1").arg(d.label));
        return;
    }
}

void ShaderBuilder::setParamXY(const QString &paramId, double x, double y) {
    for (ParamDef &d : m_params) {
        if (d.id != paramId || d.type != QLatin1String("xy")) continue;
        const double lo = (d.maxVal > d.minVal) ? d.minVal : -1.0;
        const double hi = (d.maxVal > d.minVal) ? d.maxVal : 1.0;
        d.value = std::clamp(x, lo, hi);
        d.valueY = std::clamp(y, lo, hi);
        emit paramsChanged();
        pushStateOnly();
        commitHistory(QStringLiteral("Move %1").arg(d.label));
        return;
    }
}

void ShaderBuilder::setColorValue(const QString &paramId, const QString &hex) {
    const QColor c(hex);
    if (!c.isValid()) return;
    for (ParamDef &d : m_params) {
        if (d.id != paramId || d.type != QLatin1String("color")) continue;
        d.color = c.name(QColor::HexRgb);
        emit paramsChanged();
        pushStateOnly();
        commitHistory(QStringLiteral("Color %1").arg(d.label));
        return;
    }
}

void ShaderBuilder::setParamExposed(const QString &paramId, bool exposed) {
    for (ParamDef &d : m_params) {
        if (d.id != paramId) continue;
        if (d.exposed == exposed) return;
        d.exposed = exposed;
        emit paramsChanged();
        commitHistory(exposed ? QStringLiteral("Pin %1").arg(d.label) : QStringLiteral("Hide %1").arg(d.label));
        pushCurrentToSonora(); // Live-update Sonora's dock visibility immediately!
        m_statusText = exposed
            ? QStringLiteral("Pinned “%1” to Sonora dock").arg(d.label)
            : QStringLiteral("Hid “%1” (Studio only)").arg(d.label);
        emit statusChanged();
        return;
    }
}

void ShaderBuilder::cycleParamMod(const QString &paramId) {
    static const QStringList kMods = { "none", "lfo", "bass", "mid", "high" };
    for (ParamDef &d : m_params) {
        if (d.id != paramId || d.type != QLatin1String("float")) continue;
        const int idx = kMods.indexOf(d.mod);
        d.mod = kMods[(idx + 1) % kMods.size()];
        emit paramsChanged();
        commitHistory(QStringLiteral("Bind %1").arg(d.label));
        pushCurrentToSonora();
        return;
    }
}

void ShaderBuilder::setParamModAmount(const QString &paramId, double amount) {
    for (ParamDef &d : m_params) {
        if (d.id != paramId) continue;
        d.modAmount = std::clamp(amount, 0.0, 2.0);
        emit paramsChanged();
        commitHistory(QStringLiteral("Mod Amount %1").arg(d.label));
        pushCurrentToSonora();
        return;
    }
}

int ShaderBuilder::nextFreeFloatSlot(int needed) const {
    std::array<bool, kMaxFloatSlots> used {};
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("color")) continue;
        if (d.slot >= 0 && d.slot < kMaxFloatSlots) used[d.slot] = true;
        if (d.type == QLatin1String("xy") && d.slot + 1 < kMaxFloatSlots) used[d.slot + 1] = true;
    }
    for (int i = 0; i <= kMaxFloatSlots - needed; ++i) {
        bool ok = true;
        for (int k = 0; k < needed; ++k) if (used[i + k]) { ok = false; break; }
        if (ok) return i;
    }
    return -1;
}

int ShaderBuilder::nextFreeColorSlot() const {
    std::array<bool, kColorSlots> used {};
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("color") && d.slot >= 0 && d.slot < kColorSlots) used[d.slot] = true;
    }
    for (int i = 0; i < kColorSlots; ++i) if (!used[i]) return i;
    return -1;
}

void ShaderBuilder::addParam(const QString &type, const QString &label, const QString &group,
                             double minVal, double maxVal, double defaultVal,
                             double step, const QString &optionsPipe, const QString &defaultHex,
                             bool exposed) {
    const QString t = type.toLower();
    ParamDef d;
    d.id = sanitizeId(label) + QStringLiteral("_") + QString::number(m_params.size() + 1);
    d.label = label.trimmed().isEmpty() ? QStringLiteral("Control %1").arg(m_params.size() + 1) : label.trimmed();
    d.group = group.trimmed().isEmpty() ? QStringLiteral("Custom") : group.trimmed();
    d.exposed = exposed;

    if (t == QLatin1String("color")) {
        const int slot = nextFreeColorSlot();
        if (slot < 0) { m_statusText = QStringLiteral("All 4 color slots used"); emit statusChanged(); return; }
        d.type = QStringLiteral("color"); d.slot = slot;
        d.defaultColor = QColor(defaultHex).isValid() ? defaultHex : QStringLiteral("#8B5CF6");
        d.color = d.defaultColor;
    } else if (t == QLatin1String("file")) {
        d.type = QStringLiteral("file");
        const QString fk = optionsPipe.trimmed().toLower();
        d.fileKind = (fk == QLatin1String("image") || fk == QLatin1String("model")) ? fk : QStringLiteral("any");
        int slot = 0;
        if (d.fileKind == QLatin1String("image")) {
            bool used0 = false;
            for (const ParamDef &ex : m_params) if (ex.type == QLatin1String("file") && ex.fileKind == QLatin1String("image") && ex.slot == 0) used0 = true;
            slot = used0 ? 1 : 0;
        }
        d.slot = slot;
    } else if (t == QLatin1String("xy")) {
        const int slot = nextFreeFloatSlot(2);
        if (slot < 0) { m_statusText = QStringLiteral("Need 2 free slots for XY Pad"); emit statusChanged(); return; }
        d.type = QStringLiteral("xy"); d.slot = slot;
        d.minVal = -1.0; d.maxVal = 1.0; d.step = 0.02; d.defaultVal = 0.0; d.value = 0.0; d.valueY = 0.0;
    } else {
        const int slot = nextFreeFloatSlot(1);
        if (slot < 0) { m_statusText = QStringLiteral("All 32 numeric slots used"); emit statusChanged(); return; }
        d.slot = slot;
        if (t == QLatin1String("bool")) {
            d.type = QStringLiteral("bool");
            d.minVal = 0.0; d.maxVal = 1.0; d.step = 1.0;
            d.defaultVal = defaultVal >= 0.5 ? 1.0 : 0.0; d.value = d.defaultVal;
        } else if (t == QLatin1String("choice")) {
            d.type = QStringLiteral("choice");
            d.options = optionsPipe.split(QLatin1Char('|'), Qt::SkipEmptyParts);
            if (d.options.isEmpty()) d.options = { QStringLiteral("Option A"), QStringLiteral("Option B") };
            d.minVal = 0.0; d.maxVal = d.options.size() - 1; d.step = 1.0;
            d.defaultVal = std::clamp(defaultVal, d.minVal, d.maxVal); d.value = d.defaultVal;
        } else {
            d.type = QStringLiteral("float");
            d.minVal = minVal; d.maxVal = std::max(minVal + 0.01, maxVal);
            d.step = std::max(0.001, step);
            d.defaultVal = std::clamp(defaultVal, d.minVal, d.maxVal); d.value = d.defaultVal;
        }
    }
    const QString uni = uniformNameFor(d);
    m_params.push_back(std::move(d));
    m_statusText = QStringLiteral("Added “%1” → %2").arg(label, uni);
    emit paramsChanged();
    emit statusChanged();
    commitHistory(QStringLiteral("Add Control"));
    pushCurrentToSonora();
}

void ShaderBuilder::removeParam(const QString &paramId) {
    for (int i = 0; i < m_params.size(); ++i) {
        if (m_params[i].id == paramId) {
            m_params.removeAt(i);
            emit paramsChanged();
            commitHistory(QStringLiteral("Remove Control"));
            pushCurrentToSonora();
            return;
        }
    }
}

QString ShaderBuilder::importAssetFile(const QString &localPath, const QString &forcedKind, int preferredSlot) {
    const QFileInfo fi(localPath);
    if (!fi.exists() || !fi.isFile()) return {};

    QDir().mkpath(liveAssetsDir());
    QString baseName = safeAssetFileName(fi.fileName());
    QString destPath = QDir(liveAssetsDir()).filePath(baseName);
    int n = 1;
    while (QFileInfo::exists(destPath)) {
        const QFileInfo dfi(baseName);
        const QString cand = QStringLiteral("%1_%2.%3").arg(dfi.completeBaseName()).arg(++n).arg(dfi.suffix());
        destPath = QDir(liveAssetsDir()).filePath(cand);
        if (n > 99) break;
    }
    if (!QFile::copy(fi.absoluteFilePath(), destPath)) return {};

    const QString storedName = QFileInfo(destPath).fileName();
    const QString rel = QStringLiteral("assets/") + storedName;
    const QString kind = forcedKind.isEmpty() ? classifyAssetKind(fi.suffix().toLower()) : forcedKind;

    AssetDef a;
    a.id = sanitizeId(fi.completeBaseName()) + QStringLiteral("_") + QString::number(m_assets.size() + 1);
    a.name = fi.fileName();
    a.file = rel;
    a.kind = kind;
    a.size = fi.size();
    a.exposed = false;
    if (preferredSlot >= 0) {
        a.slot = preferredSlot;
    } else if (kind == QLatin1String("image")) {
        bool s0 = false, s1 = false;
        for (const AssetDef &ex : m_assets) {
            if (ex.kind == QLatin1String("image") && ex.slot == 0) s0 = true;
            if (ex.kind == QLatin1String("image") && ex.slot == 1) s1 = true;
        }
        a.slot = !s0 ? 0 : (!s1 ? 1 : -1);
    } else if (kind == QLatin1String("model")) {
        bool hasPrimary = false;
        for (const AssetDef &ex : m_assets) if (ex.kind == QLatin1String("model") && ex.slot == 0) hasPrimary = true;
        a.slot = hasPrimary ? -1 : 0;
    }
    m_assets.push_back(std::move(a));
    emit assetsChanged();
    commitHistory(QStringLiteral("Add Asset"));
    pushCurrentToSonora();

    const QString ext = fi.suffix().toLower();
    if (ext == QLatin1String("fbx") || ext == QLatin1String("gltf")) {
        m_statusText = QStringLiteral("Stored %1 (export as .obj/.glb for live 3D)").arg(fi.fileName());
    } else {
        m_statusText = QStringLiteral("Added asset: %1").arg(fi.fileName());
    }
    emit statusChanged();
    return rel;
}

bool ShaderBuilder::addAssetDialog(const QString &kindFilter) {
    const QString k = kindFilter.toLower();
    QString filter;
    if (k == QLatin1String("image")) {
        filter = QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*)");
    } else if (k == QLatin1String("model")) {
        filter = QStringLiteral("3D Models (*.obj *.glb *.stl);;All Files (*)");
    } else {
        filter = QStringLiteral("Visualizer Assets (*.obj *.glb *.stl *.png *.jpg *.jpeg *.bmp *.webp *.ttf *.otf *.json *.txt *.cube *.lut);;All Files (*)");
    }
    const QString path = QFileDialog::getOpenFileName(nullptr, QStringLiteral("Import Visualizer Asset"), QString(), filter);
    if (path.isEmpty()) return false;
    return !importAssetFile(path).isEmpty();
}

int ShaderBuilder::addAssetFromUrls(const QVariantList &urls) {
    int count = 0;
    for (const QVariant &v : urls) {
        const QUrl u = v.canConvert<QUrl>() ? v.toUrl() : QUrl(v.toString());
        const QString local = u.isLocalFile() ? u.toLocalFile() : u.toString();
        if (!importAssetFile(local).isEmpty()) ++count;
    }
    return count;
}

void ShaderBuilder::removeAsset(const QString &assetId) {
    for (int i = 0; i < m_assets.size(); ++i) {
        if (m_assets[i].id != assetId) continue;
        const QString rel = m_assets[i].file;
        QFile::remove(QDir(m_liveDir).filePath(rel));
        m_assets.removeAt(i);
        for (ParamDef &d : m_params) {
            if (d.type == QLatin1String("file") && d.filePath == rel) d.filePath.clear();
        }
        emit assetsChanged();
        emit paramsChanged();
        commitHistory(QStringLiteral("Remove Asset"));
        pushCurrentToSonora();
        return;
    }
}

void ShaderBuilder::setAssetSlot(const QString &assetId, int slot) {
    QString kind;
    for (const AssetDef &a : m_assets) if (a.id == assetId) { kind = a.kind; break; }
    if (kind.isEmpty()) return;
    for (AssetDef &a : m_assets) {
        if (a.kind == kind && slot >= 0 && a.slot == slot && a.id != assetId) a.slot = -1;
        if (a.id == assetId) a.slot = slot;
    }
    emit assetsChanged();
    commitHistory(QStringLiteral("Bind Asset Slot"));
    pushCurrentToSonora();
}

void ShaderBuilder::setAssetExposed(const QString &assetId, bool exposed) {
    for (AssetDef &a : m_assets) {
        if (a.id != assetId) continue;
        a.exposed = exposed;
        emit assetsChanged();
        commitHistory(QStringLiteral("Pin Asset"));
        pushCurrentToSonora();
        return;
    }
}

void ShaderBuilder::setAssetMeta(const QString &assetId, const QString &key, const QVariant &value) {
    for (AssetDef &a : m_assets) {
        if (a.id != assetId) continue;
        if (key == QLatin1String("wrapMode")) a.wrapMode = value.toString().toLower();
        else if (key == QLatin1String("filterMode")) a.filterMode = value.toString().toLower();
        else if (key == QLatin1String("mipmaps")) a.mipmaps = value.toBool();
        emit assetsChanged();
        commitHistory(QStringLiteral("Asset Properties"));
        pushCurrentToSonora();
        return;
    }
}

int ShaderBuilder::purgeUnusedAssets() {
    ProjectModel pm = toProjectModel();
    const int removed = pm.purgeUnusedAssets(m_liveDir);
    if (removed > 0) {
        m_assets.clear();
        for (const auto &am : pm.assets) {
            AssetDef d;
            d.id = am.id; d.name = am.name; d.file = am.file; d.kind = am.kind;
            d.slot = am.slot; d.size = am.size; d.exposed = am.exposed;
            d.wrapMode = am.wrapMode; d.filterMode = am.filterMode;
            d.mipmaps = am.mipmaps; d.refCount = am.refCount;
            m_assets.push_back(std::move(d));
        }
        emit assetsChanged();
        commitHistory(QStringLiteral("Purge Unused Assets"));
        pushCurrentToSonora();
        m_statusText = QStringLiteral("Purged %1 unused asset%2").arg(removed).arg(removed == 1 ? "" : "s");
        emit statusChanged();
    } else {
        m_statusText = QStringLiteral("No unused assets to purge");
        emit statusChanged();
    }
    return removed;
}

void ShaderBuilder::setParamFileDialog(const QString &paramId) {
    QString fKind = QStringLiteral("any");
    int slot = -1;
    for (const ParamDef &d : m_params) {
        if (d.id == paramId && d.type == QLatin1String("file")) {
            fKind = d.fileKind;
            slot = d.slot;
            break;
        }
    }
    QString filter = QStringLiteral("All Files (*)");
    if (fKind == QLatin1String("image")) filter = QStringLiteral("Images (*.png *.jpg *.jpeg *.bmp *.webp);;All Files (*)");
    else if (fKind == QLatin1String("model")) filter = QStringLiteral("3D Models (*.obj *.glb *.stl);;All Files (*)");
    const QString path = QFileDialog::getOpenFileName(nullptr, QStringLiteral("Select Asset File"), QString(), filter);
    if (path.isEmpty()) return;
    const QString rel = importAssetFile(path, fKind == QLatin1String("any") ? QString() : fKind, slot);
    if (rel.isEmpty()) return;
    for (ParamDef &d : m_params) {
        if (d.id == paramId) {
            d.filePath = rel;
            break;
        }
    }
    emit paramsChanged();
    emit assetsChanged();
    commitHistory(QStringLiteral("Set File Parameter"));
    pushCurrentToSonora();
}

void ShaderBuilder::clearParamFile(const QString &paramId) {
    for (ParamDef &d : m_params) {
        if (d.id == paramId && d.type == QLatin1String("file")) {
            d.filePath.clear();
            emit paramsChanged();
            emit assetsChanged();
            pushCurrentToSonora();
            return;
        }
    }
}

void ShaderBuilder::setModelProp(const QString &key, const QVariant &value) {
    if (key == QLatin1String("renderMode")) m_modelConfig.renderMode = value.toString().toLower();
    else if (key == QLatin1String("scale")) m_modelConfig.scale = std::clamp(value.toDouble(), 0.1, 4.0);
    else if (key == QLatin1String("spinSpeed")) m_modelConfig.spinSpeed = std::clamp(value.toDouble(), -4.0, 4.0);
    else if (key == QLatin1String("audioPulse")) m_modelConfig.audioPulse = std::clamp(value.toDouble(), 0.0, 2.0);
    else if (key == QLatin1String("posX")) m_modelConfig.posX = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QLatin1String("posY")) m_modelConfig.posY = std::clamp(value.toDouble(), -1.0, 1.0);
    else if (key == QLatin1String("tiltX")) m_modelConfig.tiltX = std::clamp(value.toDouble(), -1.5, 1.5);
    else if (key == QLatin1String("opacity")) m_modelConfig.opacity = std::clamp(value.toDouble(), 0.05, 1.0);
    else if (key == QLatin1String("primaryColor") && QColor(value.toString()).isValid()) m_modelConfig.primaryColor = value.toString();
    else if (key == QLatin1String("secondaryColor") && QColor(value.toString()).isValid()) m_modelConfig.secondaryColor = value.toString();
    emit modelConfigChanged();
    commitHistory(QStringLiteral("3D Model %1").arg(key));
    pushCurrentToSonora();
}

void ShaderBuilder::pickModelColor(const QString &key) {
    const QString cur = (key == QLatin1String("secondaryColor")) ? m_modelConfig.secondaryColor : m_modelConfig.primaryColor;
    const QString picked = pickColorNative(cur);
    if (!picked.isEmpty()) setModelProp(key, picked);
}

bool ShaderBuilder::copyAssetSnippet(const QString &assetId) const {
    for (const AssetDef &a : m_assets) {
        if (a.id != assetId) continue;
        if (a.kind == QLatin1String("image") && a.slot >= 0) {
            return copyText(QStringLiteral("texture(uTex%1, qt_TexCoord0).rgb").arg(a.slot));
        }
        return copyText(a.file);
    }
    return false;
}

void ShaderBuilder::copyAssetsToDir(const QString &destDir) const {
    const QString srcDir = liveAssetsDir();
    if (QDir(srcDir).canonicalPath() != QDir(destDir).canonicalPath()) {
        QDir(destDir).removeRecursively();
    }
    if (!QDir(srcDir).exists() || m_assets.isEmpty()) return;
    QDir().mkpath(destDir);
    for (const AssetDef &a : m_assets) {
        const QString name = QFileInfo(a.file).fileName();
        const QString src = QDir(srcDir).filePath(name);
        const QString dst = QDir(destDir).filePath(name);
        if (QFileInfo::exists(src)) {
            QFile::remove(dst);
            QFile::copy(src, dst);
        }
    }
}

void ShaderBuilder::resetParam(const QString &paramId) {
    for (ParamDef &d : m_params) {
        if (d.id != paramId) continue;
        d.value = d.defaultVal;
        d.valueY = 0.0;
        d.color = d.defaultColor;
        emit paramsChanged();
        commitHistory(QStringLiteral("Reset %1").arg(d.label));
        pushStateOnly();
        return;
    }
}

void ShaderBuilder::resetParams() {
    for (ParamDef &d : m_params) {
        d.value = d.defaultVal;
        d.valueY = 0.0;
        d.color = d.defaultColor;
    }
    emit paramsChanged();
    commitHistory(QStringLiteral("Reset Controls"));
    pushStateOnly();
}

void ShaderBuilder::loadFactoryPreset(int index) {
    auto applyColor = [this](const QString &id, const QString &hex) {
        for (ParamDef &d : m_params) if (d.id == id) d.color = hex;
    };
    auto applyVal = [this](const QString &id, double v) {
        for (ParamDef &d : m_params) if (d.id == id) d.value = std::clamp(v, d.minVal, d.maxVal);
    };
    auto applyMod = [this](const QString &id, const QString &m) {
        for (ParamDef &d : m_params) if (d.id == id) d.mod = m;
    };

    switch (index) {
    case 0: // Neon Singularity
        m_presetName = QStringLiteral("Neon Singularity");
        m_presetDesc = QStringLiteral("Twisting 3D corridor with LFO rotation & bass zoom");
        setBaseScene(0);
        applyVal("useTheme", 1.0); applyVal("beatZoom", 1.0); applyVal("kaleidoscope", 0.0);
        break;
    case 1: // Cyber Liquid Orb
        m_presetName = QStringLiteral("Cyber Liquid Orb");
        m_presetDesc = QStringLiteral("Audio-sculpted iridescent sphere with corona halo");
        setBaseScene(1);
        applyVal("useTheme", 0.0); applyColor("primaryColor", "#00F0FF"); applyColor("secondaryColor", "#8B5CF6");
        applyMod("ripple", "bass"); applyVal("rgbSplit", 1.0); applyVal("rgbAmount", 0.65);
        break;
    case 2: // Sunset Canyon
        m_presetName = QStringLiteral("Sunset Canyon");
        m_presetDesc = QStringLiteral("Retro synthwave mountains & striped horizon sun");
        setBaseScene(2);
        applyVal("useTheme", 0.0); applyColor("primaryColor", "#FF2A85"); applyColor("secondaryColor", "#FFB020");
        applyVal("scanlines", 1.0); applyVal("scanAmount", 0.14);
        break;
    case 3: // Quantum Galaxy
        m_presetName = QStringLiteral("Quantum Galaxy");
        m_presetDesc = QStringLiteral("Swirling starfield vortex with high-band sparkle");
        setBaseScene(3);
        applyVal("useTheme", 0.0); applyColor("primaryColor", "#1FEA9E"); applyColor("secondaryColor", "#6B7BFF");
        applyVal("warp", 1.25); applyMod("starGlow", "high");
        break;
    default: // Prism Hyper Vortex
        m_presetName = QStringLiteral("Prism Hyper Vortex");
        m_presetDesc = QStringLiteral("6× kaleidoscopic hyper-ring tunnel + RGB split");
        setBaseScene(5);
        applyVal("useTheme", 0.0); applyColor("primaryColor", "#FF2A85"); applyColor("secondaryColor", "#00F0FF");
        applyVal("kaleidoscope", 3.0); applyVal("rgbSplit", 1.0); applyVal("rgbAmount", 1.1);
        applyVal("glitch", 0.35); applyMod("swirl", "lfo");
        break;
    }
    emit metaChanged();
    emit paramsChanged();
    commitHistory(QStringLiteral("Load Preset"));
    pushCurrentToSonora();
    m_statusText = QStringLiteral("Loaded preset “%1”").arg(m_presetName);
    emit statusChanged();
}

void ShaderBuilder::mutate() {
    auto *rng = QRandomGenerator::global();
    auto rf = [rng](double a, double b) { return a + rng->generateDouble() * (b - a); };
    auto randHex = [rng]() {
        return QColor::fromHsl(rng->bounded(360), 215 + rng->bounded(40), 140 + rng->bounded(55)).name(QColor::HexRgb);
    };

    if (!m_useCustomCode) {
        m_baseScene = rng->bounded(6);
        buildDefaultParamsForScene(m_baseScene);
        emit recipeChanged();
        m_glslCode = generateGlslFromRecipe();
        emit codeChanged();
        scheduleCompile();
    }

    for (ParamDef &d : m_params) {
        if (d.id == QLatin1String("useTheme")) d.value = 0.0;
        else if (d.id == QLatin1String("kaleidoscope")) d.value = rng->bounded(5);
        else if (d.id == QLatin1String("rgbSplit")) d.value = rng->bounded(2);
        else if (d.id == QLatin1String("scanlines")) d.value = rng->bounded(3) == 0 ? 1.0 : 0.0;
        else if (d.id == QLatin1String("glitch")) d.value = rng->bounded(2) == 0 ? rf(0.1, 0.9) : 0.0;
        else if (d.type == QLatin1String("float")) d.value = std::round(rf(d.minVal, d.maxVal) * 20.0) / 20.0;
        else if (d.type == QLatin1String("color") && d.slot < 2) d.color = randHex();
        else if (d.type == QLatin1String("xy")) { d.value = rf(-0.35, 0.35); d.valueY = rf(-0.35, 0.35); }
    }
    emit paramsChanged();
    commitHistory(QStringLiteral("Mutate"));
    pushStateOnly();
    m_statusText = QStringLiteral("Mutated! (%1 live controls)").arg(m_params.size());
    emit statusChanged();
}

QVariantList ShaderBuilder::autocompleteItems() const {
    return {
        QVariantMap{ { "label", "uTime" }, { "insert", "uTime" }, { "hint", "elapsed seconds" } },
        QVariantMap{ { "label", "uBass" }, { "insert", "uBass" }, { "hint", "smoothed low band (0..1)" } },
        QVariantMap{ { "label", "uMid" }, { "insert", "uMid" }, { "hint", "smoothed mid band (0..1)" } },
        QVariantMap{ { "label", "uTreble" }, { "insert", "uTreble" }, { "hint", "smoothed high band (0..1)" } },
        QVariantMap{ { "label", "uBeat" }, { "insert", "uBeat" }, { "hint", "transient beat energy" } },
        QVariantMap{ { "label", "uResolution" }, { "insert", "uResolution" }, { "hint", "viewport vec2 size" } },
        QVariantMap{ { "label", "uAccent" }, { "insert", "uAccent" }, { "hint", "album/theme accent color" } },
        QVariantMap{ { "label", "uTex0" }, { "insert", "texture(uTex0, qt_TexCoord0).rgb" }, { "hint", "bound image slot 0" } },
        QVariantMap{ { "label", "uTex1" }, { "insert", "texture(uTex1, qt_TexCoord0).rgb" }, { "hint", "bound image slot 1" } },
        QVariantMap{ { "label", "iTime" }, { "insert", "iTime" }, { "hint", "Shadertoy alias for uTime" } },
        QVariantMap{ { "label", "iResolution" }, { "insert", "iResolution" }, { "hint", "Shadertoy alias vec3" } },
        QVariantMap{ { "label", "hash21(p)" }, { "insert", "hash21(uv)" }, { "hint", "fast 2D→1D hash helper" } },
        QVariantMap{ { "label", "simplexNoise(p)" }, { "insert", "simplexNoise(uv * 4.0)" }, { "hint", "smooth noise (-1..1)" } },
        QVariantMap{ { "label", "hsv2rgb(c)" }, { "insert", "hsv2rgb(vec3(uTime * 0.2, 0.9, 1.0))" }, { "hint", "HSV→RGB color helper" } },
        QVariantMap{ { "label", "rotate2D(a)" }, { "insert", "rotate2D(uTime)" }, { "hint", "2D rotation matrix" } },
        QVariantMap{ { "label", "sdfCircle(p, r)" }, { "insert", "sdfCircle(uv, 0.35)" }, { "hint", "circle SDF helper" } },
        QVariantMap{ { "label", "@param float" }, { "insert", "// @param float myKnob \"My Knob\" 0.0 2.0 1.0 0.05 \"Custom\" exposed" }, { "hint", "auto UI slider annotation" } },
        QVariantMap{ { "label", "@range" }, { "insert", "// @range(0.0, 2.0, 1.0) @label(\"Intensity\") @group(\"FX\")" }, { "hint", "inline uniform annotation" } },
        QVariantMap{ { "label", "@color" }, { "insert", "// @color(#00f0ff) @label(\"Glow\") @group(\"Colors\")" }, { "hint", "color picker annotation" } }
    };
}

QString ShaderBuilder::activeTexturePath(int slotIndex) const {
    const QUrl u = textureSlotUrl(slotIndex);
    return u.isLocalFile() ? u.toLocalFile() : QString();
}

const ShaderBuilder::AssetDef *ShaderBuilder::activeTextureAsset(int slotIndex) const {
    for (const ParamDef &d : m_params) {
        if (d.type == QLatin1String("file") && d.fileKind == QLatin1String("image")
            && d.slot == slotIndex && !d.filePath.isEmpty()) {
            for (const AssetDef &a : m_assets) {
                if (a.file == d.filePath) return &a;
            }
        }
    }
    for (const AssetDef &a : m_assets) {
        if (a.kind == QLatin1String("image") && a.slot == slotIndex) return &a;
    }
    return nullptr;
}

QString ShaderBuilder::activeModelPath() const {
    const QUrl u = activeModelUrl();
    return u.isLocalFile() ? u.toLocalFile() : QString();
}

QString ShaderBuilder::resolveAssetPath(const QString &relativeOrLocal) const {
    if (relativeOrLocal.isEmpty()) return {};
    if (QFileInfo::exists(relativeOrLocal)) return relativeOrLocal;
    const QString full = QDir(m_liveDir).filePath(relativeOrLocal);
    return QFileInfo::exists(full) ? full : QString();
}

void ShaderBuilder::setParamFileDirect(const QString &paramId, const QString &assetRelativePath) {
    if (paramId.isEmpty() || assetRelativePath.isEmpty()) return;
    bool changed = false;
    for (ParamDef &d : m_params) {
        if (d.id == paramId) {
            if (d.filePath != assetRelativePath) {
                d.filePath = assetRelativePath;
                changed = true;
            }
            break;
        }
    }
    if (!changed) return;
    emit paramsChanged();
    emit assetsChanged();
    commitHistory(QStringLiteral("Assign asset"));
    pushCurrentToSonora();
}

QString ShaderBuilder::injectMathHelpers(const QString &userGlsl, int *insertAfterLineOut, int *addedLinesOut) {
    if (userGlsl.contains(QLatin1String("@no-helpers")) || userGlsl.contains(QLatin1String("float simplexNoise("))) {
        if (insertAfterLineOut) *insertAfterLineOut = 0;
        if (addedLinesOut) *addedLinesOut = 0;
        return userGlsl;
    }

    static const QString kHelpers = QStringLiteral(
        "\n// --- Sonora Auto-Injected Helpers & Shadertoy Aliases ---\n"
        "#define iTime uTime\n"
        "#define iResolution vec3(uResolution, 1.0)\n"
        "#define iMouse vec4(uP4.x * 0.5 + 0.5, uP4.y * 0.5 + 0.5, 0.0, 0.0)\n"
        "float hash21(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }\n"
        "float simplexNoise(vec2 p) { vec2 i = floor(p); vec2 f = fract(p); vec2 u = f * f * (3.0 - 2.0 * f); return mix(mix(hash21(i), hash21(i + vec2(1.0, 0.0)), u.x), mix(hash21(i + vec2(0.0, 1.0)), hash21(i + vec2(1.0, 1.0)), u.x), u.y) * 2.0 - 1.0; }\n"
        "vec3 hsv2rgb(vec3 c) { vec4 K = vec4(1.0, 2.0 / 3.0, 1.0 / 3.0, 3.0); vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www); return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y); }\n"
        "mat2 rotate2D(float a) { float c = cos(a), s = sin(a); return mat2(c, -s, s, c); }\n"
        "float sdfCircle(vec2 p, float r) { return length(p) - r; }\n"
        "// --- End Sonora Helpers ---\n");

    const qsizetype bufPos = userGlsl.indexOf(QLatin1String("uniform buf"));
    if (bufPos < 0) {
        if (insertAfterLineOut) *insertAfterLineOut = 0;
        if (addedLinesOut) *addedLinesOut = 0;
        return userGlsl;
    }
    const qsizetype closePos = userGlsl.indexOf(QLatin1String("};"), bufPos);
    if (closePos < 0) {
        if (insertAfterLineOut) *insertAfterLineOut = 0;
        if (addedLinesOut) *addedLinesOut = 0;
        return userGlsl;
    }
    const qsizetype insertAt = closePos + 2;
    const int afterLine = static_cast<int>(userGlsl.left(insertAt).count(QLatin1Char('\n'))) + 1;
    const int added = static_cast<int>(kHelpers.count(QLatin1Char('\n')));
    if (insertAfterLineOut) *insertAfterLineOut = afterLine;
    if (addedLinesOut) *addedLinesOut = added;

    QString out = userGlsl;
    out.insert(insertAt, kHelpers);
    return out;
}

QVariantList ShaderBuilder::parseCompilerErrors(const QString &rawLog, int insertAfterLine, int addedLines) {
    static const QRegularExpression reGlsl(R"RX((?:ERROR:\s*\d+:|\S+\.frag:)(\d+):\s*(.+))RX");
    QVariantList items;
    for (const QString &line : rawLog.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        const auto m = reGlsl.match(line);
        if (!m.hasMatch()) continue;
        int ln = m.captured(1).toInt();
        if (addedLines > 0 && ln > insertAfterLine) ln = std::max(1, ln - addedLines);
        items.append(QVariantMap{
            { QStringLiteral("line"), ln },
            { QStringLiteral("message"), m.captured(2).trimmed() },
            { QStringLiteral("raw"), QStringLiteral("Line %1: %2").arg(ln).arg(m.captured(2).trimmed()) }
        });
    }
    return items;
}

int ShaderBuilder::parseAnnotationsFromCode() {
    static const QRegularExpression reFloat(
        R"RX(//\s*@param\s+float\s+(\w+)\s+"([^"]+)"\s+(-?\d*\.?\d+)\s+(-?\d*\.?\d+)\s+(-?\d*\.?\d+)(?:\s+(\d*\.?\d+))?(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");
    static const QRegularExpression reBool(
        R"RX(//\s*@param\s+bool\s+(\w+)\s+"([^"]+)"\s+(0|1|true|false)(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");
    static const QRegularExpression reChoice(
        R"RX(//\s*@param\s+choice\s+(\w+)\s+"([^"]+)"\s+"([^"]+)"\s+(\d+)(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");
    static const QRegularExpression reColor(
        R"RX(//\s*@param\s+color\s+(\w+)\s+"([^"]+)"\s+(#[0-9A-Fa-f]{6})(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");
    static const QRegularExpression reXY(
        R"RX(//\s*@param\s+xy\s+(\w+)\s+"([^"]+)"\s+(-?\d*\.?\d+)\s+(-?\d*\.?\d+)(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");
    static const QRegularExpression reFile(
        R"RX(//\s*@param\s+file\s+(\w+)\s+"([^"]+)"\s+(image|model|mask|any)(?:\s+"([^"]+)")?(?:\s+slot=(\d+))?)RX");

    // Phase 4 inline annotations: @range(min, max, def), @label("..."), @group("..."), @color(#hex), @enum("A","B")
    static const QRegularExpression reRange(R"RX(@range\(\s*(-?\d*\.?\d+)\s*,\s*(-?\d*\.?\d+)\s*,\s*(-?\d*\.?\d+)\s*\))RX");
    static const QRegularExpression reLabel(R"RX(@label\(\s*"([^"]+)"\s*\))RX");
    static const QRegularExpression reGroup(R"RX(@group\(\s*"([^"]+)"\s*\))RX");
    static const QRegularExpression reColTag(R"RX(@color\(\s*(#[0-9A-Fa-f]{6})\s*\))RX");
    static const QRegularExpression reEnumTag(R"RX(@enum\(\s*([^)]+)\s*\))RX");
    static const QRegularExpression reIdHint(R"RX((?:uniform\s+\w+\s+|@id\s+)(\w+))RX");

    // Preserve existing values for unchanged parameter IDs on hot-reload!
    QHash<QString, ParamDef> prev;
    for (const ParamDef &p : m_params) prev.insert(p.id, p);

    QVector<ParamDef> parsed;
    std::array<bool, kMaxFloatSlots> usedFloat {};
    std::array<bool, kColorSlots> usedColor {};

    auto reserveFloat = [&](int requestedSlot, int count) -> int {
        if (requestedSlot >= 0 && requestedSlot + count <= kMaxFloatSlots) {
            bool free = true;
            for (int k = 0; k < count; ++k) if (usedFloat[requestedSlot + k]) free = false;
            if (free) {
                for (int k = 0; k < count; ++k) usedFloat[requestedSlot + k] = true;
                return requestedSlot;
            }
        }
        for (int s = 0; s <= kMaxFloatSlots - count; ++s) {
            bool free = true;
            for (int k = 0; k < count; ++k) if (usedFloat[s + k]) { free = false; break; }
            if (free) {
                for (int k = 0; k < count; ++k) usedFloat[s + k] = true;
                return s;
            }
        }
        return -1;
    };
    auto reserveColor = [&](int requestedSlot) -> int {
        if (requestedSlot >= 0 && requestedSlot < kColorSlots && !usedColor[requestedSlot]) {
            usedColor[requestedSlot] = true;
            return requestedSlot;
        }
        for (int s = 0; s < kColorSlots; ++s) {
            if (!usedColor[s]) { usedColor[s] = true; return s; }
        }
        return -1;
    };

    // First pass: parse entries keeping explicit slot hints separate (-1 = auto).
    QVector<int> requestedSlots;
    QVector<int> slotCounts;
    for (const QString &line : m_glslCode.split(QLatin1Char('\n'))) {
        const bool exp = line.contains(QRegularExpression(R"(\bexposed\b)"));
        if (line.contains(QLatin1String("@param"))) {
            if (auto m = reFloat.match(line); m.hasMatch()) {
                const int req = m.captured(8).isEmpty() ? -1 : m.captured(8).toInt();
                const double step = m.captured(6).isEmpty() ? 0.05 : m.captured(6).toDouble();
                const QString grp = m.captured(7).isEmpty() ? QStringLiteral("Controls") : m.captured(7);
                parsed.push_back(makeFloat(m.captured(1), m.captured(2), grp, req,
                                           m.captured(3).toDouble(), m.captured(4).toDouble(), m.captured(5).toDouble(), step, exp));
                requestedSlots.push_back(req);
                slotCounts.push_back(1);
            } else if (auto m = reBool.match(line); m.hasMatch()) {
                const int req = m.captured(5).isEmpty() ? -1 : m.captured(5).toInt();
                const bool defV = (m.captured(3) == QLatin1String("1") || m.captured(3) == QLatin1String("true"));
                const QString grp = m.captured(4).isEmpty() ? QStringLiteral("Effects") : m.captured(4);
                parsed.push_back(makeBool(m.captured(1), m.captured(2), grp, req, defV, exp));
                requestedSlots.push_back(req);
                slotCounts.push_back(1);
            } else if (auto m = reChoice.match(line); m.hasMatch()) {
                const int req = m.captured(6).isEmpty() ? -1 : m.captured(6).toInt();
                const QString grp = m.captured(5).isEmpty() ? QStringLiteral("Controls") : m.captured(5);
                parsed.push_back(makeChoice(m.captured(1), m.captured(2), grp, req,
                                            m.captured(3).split(QLatin1Char('|'), Qt::SkipEmptyParts), m.captured(4).toInt(), exp));
                requestedSlots.push_back(req);
                slotCounts.push_back(1);
            } else if (auto m = reColor.match(line); m.hasMatch()) {
                const int req = m.captured(5).isEmpty() ? -1 : m.captured(5).toInt();
                const QString grp = m.captured(4).isEmpty() ? QStringLiteral("Colors") : m.captured(4);
                parsed.push_back(makeColor(m.captured(1), m.captured(2), grp, req, m.captured(3), exp));
                requestedSlots.push_back(req);
                slotCounts.push_back(1);
            } else if (auto m = reXY.match(line); m.hasMatch()) {
                const int req = m.captured(6).isEmpty() ? -1 : m.captured(6).toInt();
                const QString grp = m.captured(5).isEmpty() ? QStringLiteral("Controls") : m.captured(5);
                parsed.push_back(makeXY(m.captured(1), m.captured(2), grp, req,
                                        m.captured(3).toDouble(), m.captured(4).toDouble(), exp));
                requestedSlots.push_back(req);
                slotCounts.push_back(2);
            } else if (auto m = reFile.match(line); m.hasMatch()) {
                const int req = m.captured(5).isEmpty() ? -1 : m.captured(5).toInt();
                const QString grp = m.captured(4).isEmpty() ? QStringLiteral("Assets") : m.captured(4);
                ParamDef fd;
                fd.id = m.captured(1); fd.type = QStringLiteral("file"); fd.label = m.captured(2);
                fd.group = grp; fd.fileKind = m.captured(3).toLower(); fd.slot = std::clamp(req < 0 ? 0 : req, 0, 1);
                fd.exposed = exp;
                parsed.push_back(fd);
                requestedSlots.push_back(fd.slot);
                slotCounts.push_back(0);
            }
        } else if (line.contains(QLatin1String("@range(")) || line.contains(QLatin1String("@color(")) || line.contains(QLatin1String("@enum("))) {
            const auto idM = reIdHint.match(line);
            const QString id = idM.hasMatch() ? idM.captured(1) : QStringLiteral("u_p%1").arg(parsed.size());
            const auto lblM = reLabel.match(line);
            const auto grpM = reGroup.match(line);
            const QString lbl = lblM.hasMatch() ? lblM.captured(1) : id;
            const QString grp = grpM.hasMatch() ? grpM.captured(1) : QStringLiteral("Custom");
            if (auto cm = reColTag.match(line); cm.hasMatch()) {
                parsed.push_back(makeColor(id, lbl, grp, -1, cm.captured(1), exp));
                requestedSlots.push_back(-1); slotCounts.push_back(1);
            } else if (auto em = reEnumTag.match(line); em.hasMatch()) {
                QStringList opts;
                for (QString tok : em.captured(1).split(QLatin1Char(','), Qt::SkipEmptyParts)) {
                    tok = tok.trimmed(); tok.remove(QLatin1Char('"'));
                    if (!tok.isEmpty()) opts.append(tok);
                }
                parsed.push_back(makeChoice(id, lbl, grp, -1, opts, 0, exp));
                requestedSlots.push_back(-1); slotCounts.push_back(1);
            } else if (auto rm = reRange.match(line); rm.hasMatch()) {
                parsed.push_back(makeFloat(id, lbl, grp, -1,
                                           rm.captured(1).toDouble(), rm.captured(2).toDouble(), rm.captured(3).toDouble(), 0.05, exp));
                requestedSlots.push_back(-1); slotCounts.push_back(1);
            }
        }
    }

    // Two-pass slot allocation: explicit slot= hints reserve first, auto slots fill remaining gaps!
    for (int i = 0; i < parsed.size(); ++i) {
        if (slotCounts[i] <= 0 || requestedSlots[i] < 0) continue;
        if (parsed[i].type == QLatin1String("color")) {
            parsed[i].slot = std::max(0, reserveColor(requestedSlots[i]));
        } else {
            parsed[i].slot = std::max(0, reserveFloat(requestedSlots[i], slotCounts[i]));
        }
    }
    for (int i = 0; i < parsed.size(); ++i) {
        if (slotCounts[i] <= 0 || requestedSlots[i] >= 0) continue;
        if (parsed[i].type == QLatin1String("color")) {
            parsed[i].slot = std::max(0, reserveColor(-1));
        } else {
            parsed[i].slot = std::max(0, reserveFloat(-1, slotCounts[i]));
        }
    }

    if (!parsed.isEmpty()) {
        for (ParamDef &d : parsed) {
            if (!prev.contains(d.id)) continue;
            const ParamDef &old = prev[d.id];
            if (old.type == d.type) {
                d.value = std::clamp(old.value, d.minVal, d.maxVal);
                d.valueY = old.valueY;
                d.color = old.color;
                d.exposed = old.exposed;
                d.mod = old.mod;
                d.modAmount = old.modAmount;
                d.filePath = old.filePath;
            }
        }
        m_params = std::move(parsed);
        emit paramsChanged();
        pushCurrentToSonora();
        m_statusText = QStringLiteral("Parsed %1 controls (%2 exposed)").arg(m_params.size()).arg(exposedCount());
        emit statusChanged();
    }
    return m_params.size();
}

bool ShaderBuilder::applyProjectObject(const QJsonObject &obj, const QString &fallbackName, const QString &sourceDir) {
    m_presetName = obj.value(QStringLiteral("name")).toString(fallbackName);
    m_presetAuthor = obj.value(QStringLiteral("author")).toString(QStringLiteral("You"));
    m_presetDesc = obj.value(QStringLiteral("description")).toString();
    emit metaChanged();

    const QJsonObject mc = obj.value(QStringLiteral("modConfig")).toObject();
    if (!mc.isEmpty()) {
        m_lfoRate = std::clamp(mc.value(QStringLiteral("lfoRate")).toDouble(1.2), 0.05, 8.0);
        m_lfoShape = mc.value(QStringLiteral("lfoShape")).toString(QStringLiteral("sine"));
        m_audioSens = std::clamp(mc.value(QStringLiteral("audioSens")).toDouble(1.0), 0.1, 3.0);
        emit modConfigChanged();
    }

    const QJsonObject mdc = obj.value(QStringLiteral("modelConfig")).toObject();
    if (!mdc.isEmpty()) {
        m_modelConfig.renderMode = mdc.value(QStringLiteral("renderMode")).toString(m_modelConfig.renderMode).toLower();
        m_modelConfig.scale = std::clamp(mdc.value(QStringLiteral("scale")).toDouble(1.0), 0.1, 4.0);
        m_modelConfig.spinSpeed = std::clamp(mdc.value(QStringLiteral("spinSpeed")).toDouble(0.55), -4.0, 4.0);
        m_modelConfig.audioPulse = std::clamp(mdc.value(QStringLiteral("audioPulse")).toDouble(0.35), 0.0, 2.0);
        m_modelConfig.posX = std::clamp(mdc.value(QStringLiteral("posX")).toDouble(0.0), -1.0, 1.0);
        m_modelConfig.posY = std::clamp(mdc.value(QStringLiteral("posY")).toDouble(0.0), -1.0, 1.0);
        m_modelConfig.tiltX = std::clamp(mdc.value(QStringLiteral("tiltX")).toDouble(0.25), -1.5, 1.5);
        m_modelConfig.opacity = std::clamp(mdc.value(QStringLiteral("opacity")).toDouble(0.92), 0.05, 1.0);
        if (QColor(mdc.value(QStringLiteral("primaryColor")).toString()).isValid()) m_modelConfig.primaryColor = mdc.value(QStringLiteral("primaryColor")).toString();
        if (QColor(mdc.value(QStringLiteral("secondaryColor")).toString()).isValid()) m_modelConfig.secondaryColor = mdc.value(QStringLiteral("secondaryColor")).toString();
        emit modelConfigChanged();
    }

    // Restore project assets from disk
    m_assets.clear();
    QDir(liveAssetsDir()).removeRecursively();
    const QJsonArray assetsArr = obj.value(QStringLiteral("assets")).toArray();
    if (!assetsArr.isEmpty()) {
        QDir().mkpath(liveAssetsDir());
        for (int i = 0; i < assetsArr.size(); ++i) {
            const QJsonObject ao = assetsArr[i].toObject();
            AssetDef a;
            a.id = ao.value(QStringLiteral("id")).toString(QStringLiteral("asset_%1").arg(i));
            a.name = ao.value(QStringLiteral("name")).toString();
            a.file = ao.value(QStringLiteral("file")).toString();
            a.kind = ao.value(QStringLiteral("kind")).toString(QStringLiteral("data")).toLower();
            a.slot = ao.value(QStringLiteral("slot")).toInt(-1);
            a.size = ao.value(QStringLiteral("size")).toVariant().toLongLong();
            a.exposed = ao.value(QStringLiteral("exposed")).toBool(false);
            a.wrapMode = ao.value(QStringLiteral("wrapMode")).toString(QStringLiteral("clamp")).toLower();
            a.filterMode = ao.value(QStringLiteral("filterMode")).toString(QStringLiteral("linear")).toLower();
            a.mipmaps = ao.value(QStringLiteral("mipmaps")).toBool(false);
            if (a.file.isEmpty()) continue;

            const QString dst = QDir(m_liveDir).filePath(a.file);
            QDir().mkpath(QFileInfo(dst).absolutePath());
            if (!sourceDir.isEmpty()) {
                const QString src = QDir(sourceDir).filePath(a.file);
                if (QFileInfo::exists(src)) {
                    QFile::remove(dst);
                    QFile::copy(src, dst);
                    a.size = QFileInfo(dst).size();
                }
            }
            if (QFileInfo::exists(dst)) m_assets.push_back(std::move(a));
        }
    }
    emit assetsChanged();

    const QJsonArray arr = obj.value(QStringLiteral("params")).toArray();
    if (!arr.isEmpty()) {
        m_params.clear();
        int nextF = 0, nextC = 0;
        const int ver = obj.value(QStringLiteral("version")).toInt(1);
        for (int i = 0; i < arr.size(); ++i) {
            const QJsonObject po = arr[i].toObject();
            ParamDef d;
            d.id = po.value(QStringLiteral("id")).toString(QStringLiteral("p%1").arg(i));
            d.type = po.value(QStringLiteral("type")).toString(QStringLiteral("float")).toLower();
            d.label = po.value(QStringLiteral("label")).toString(d.id);
            d.group = po.value(QStringLiteral("group")).toString(QStringLiteral("Controls"));
            d.exposed = po.contains(QStringLiteral("exposed")) ? po.value(QStringLiteral("exposed")).toBool(false) : (ver < 2 || i < 4);
            d.mod = po.value(QStringLiteral("mod")).toString(QStringLiteral("none")).toLower();
            d.modAmount = std::clamp(po.value(QStringLiteral("modAmount")).toDouble(0.5), 0.0, 2.0);
            if (d.type == QLatin1String("color")) {
                d.slot = po.contains(QStringLiteral("slot")) ? po.value(QStringLiteral("slot")).toInt(nextC) : nextC;
                nextC = std::max(nextC, d.slot + 1);
                d.defaultColor = po.value(QStringLiteral("default")).toString(QStringLiteral("#8B5CF6"));
                d.color = d.defaultColor;
            } else if (d.type == QLatin1String("file")) {
                d.slot = std::clamp(po.value(QStringLiteral("slot")).toInt(0), 0, 3);
                d.fileKind = po.value(QStringLiteral("fileKind")).toString(QStringLiteral("any")).toLower();
                d.filePath = po.value(QStringLiteral("default")).toString();
            } else {
                d.slot = po.contains(QStringLiteral("slot")) ? po.value(QStringLiteral("slot")).toInt(nextF) : nextF;
                nextF = std::max(nextF, d.slot + (d.type == QLatin1String("xy") ? 2 : 1));
                if (d.type == QLatin1String("bool")) {
                    d.minVal = 0.0; d.maxVal = 1.0; d.step = 1.0;
                    d.defaultVal = po.value(QStringLiteral("default")).toDouble(0.0) >= 0.5 ? 1.0 : 0.0;
                } else if (d.type == QLatin1String("choice")) {
                    for (const QJsonValue &ov : po.value(QStringLiteral("options")).toArray()) d.options.append(ov.toString());
                    d.minVal = 0.0; d.maxVal = std::max(0, static_cast<int>(d.options.size()) - 1); d.step = 1.0;
                    d.defaultVal = std::clamp(po.value(QStringLiteral("default")).toDouble(0.0), d.minVal, d.maxVal);
                } else if (d.type == QLatin1String("xy")) {
                    d.minVal = -1.0; d.maxVal = 1.0; d.step = 0.02;
                    d.defaultVal = po.value(QStringLiteral("default")).toDouble(0.0);
                    d.valueY = po.value(QStringLiteral("defaultY")).toDouble(0.0);
                } else {
                    d.type = QStringLiteral("float");
                    d.minVal = po.value(QStringLiteral("min")).toDouble(0.0);
                    d.maxVal = po.value(QStringLiteral("max")).toDouble(2.0);
                    d.step = std::max(0.001, po.value(QStringLiteral("step")).toDouble(0.05));
                    d.defaultVal = std::clamp(po.value(QStringLiteral("default")).toDouble(1.0), d.minVal, d.maxVal);
                }
                d.value = d.defaultVal;
            }
            m_params.push_back(std::move(d));
        }
        emit paramsChanged();
    }

    if (obj.contains(QStringLiteral("glsl"))) {
        m_useCustomCode = true;
        m_glslCode = obj.value(QStringLiteral("glsl")).toString();
        emit codeChanged();
        compileNow();
        return true;
    }

    if (!sourceDir.isEmpty()) {
        const QString srcName = obj.value(QStringLiteral("source")).toString();
        const QString fragPath = !srcName.isEmpty()
            ? QDir(sourceDir).filePath(srcName)
            : QDir(sourceDir).filePath(fallbackName + QStringLiteral(".frag"));
        if (QFileInfo::exists(fragPath)) {
            QFile ff(fragPath);
            if (ff.open(QIODevice::ReadOnly)) {
                m_useCustomCode = true;
                m_glslCode = QString::fromUtf8(ff.readAll());
                emit codeChanged();
                compileNow();
                return true;
            }
        }
    }
    return false;
}

bool ShaderBuilder::loadPresetById(const QString &presetId) {
    const QString dirPath = QDir(m_visualizersDir).filePath(presetId);
    QFile f(QDir(dirPath).filePath(QStringLiteral("preset.json")));
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
    return applyProjectObject(obj, presetId, dirPath);
}

bool ShaderBuilder::deleteSavedPreset(const QString &presetId) {
    const QString dirPath = QDir(m_visualizersDir).filePath(presetId);
    if (!QDir(dirPath).exists() || presetId.startsWith(QLatin1Char('_'))) return false;
    QDir(dirPath).removeRecursively();
    refreshSavedPresets();
    if (m_bridge) m_bridge->sendReloadAndSelect(QString());
    return true;
}

QString ShaderBuilder::pickColorNative(const QString &currentHex) const {
    const QColor initial(currentHex);
    const QColor picked = QColorDialog::getColor(initial.isValid() ? initial : QColor(QStringLiteral("#8B5CF6")),
                                                 nullptr, QStringLiteral("Pick Color"));
    return picked.isValid() ? picked.name(QColor::HexRgb) : QString();
}

ProjectModel ShaderBuilder::toProjectModel() const {
    ProjectModel pm;
    pm.id = sanitizeId(m_presetName);
    pm.name = m_presetName;
    pm.author = m_presetAuthor;
    pm.description = m_presetDesc;
    pm.baseScene = m_baseScene;
    pm.useCustomCode = m_useCustomCode;
    pm.glslFile = QStringLiteral("shaders/main.frag");
    pm.qsbFile = QStringLiteral("shaders/main.qsb");

    pm.modConfig.lfoRate = m_lfoRate;
    pm.modConfig.lfoShape = m_lfoShape;
    pm.modConfig.audioSens = m_audioSens;

    pm.camera.mode = m_cameraMode;
    pm.camera.rig = m_cameraRig;
    pm.camera.orbit = m_cameraOrbit;
    pm.camera.scale = m_modelConfig.scale;
    pm.camera.spinSpeed = m_modelConfig.spinSpeed;
    pm.camera.audioPulse = m_modelConfig.audioPulse;
    pm.camera.posX = m_modelConfig.posX;
    pm.camera.posY = m_modelConfig.posY;
    pm.camera.tiltX = m_modelConfig.tiltX;
    pm.camera.opacity = m_modelConfig.opacity;
    pm.camera.renderMode = m_modelConfig.renderMode;
    pm.camera.primaryColor = m_modelConfig.primaryColor;
    pm.camera.secondaryColor = m_modelConfig.secondaryColor;

    // Persist the explicit Layer Stack (always ensure a base shader layer exists).
    if (m_layers.isEmpty()) {
        ProjectModel::Layer baseLayer;
        baseLayer.id = QStringLiteral("layer_shader_main");
        baseLayer.name = QStringLiteral("Main Shader");
        baseLayer.type = QStringLiteral("shader");
        baseLayer.visible = true;
        baseLayer.opacity = 1.0;
        baseLayer.blendMode = QStringLiteral("normal");
        baseLayer.shaderRef = pm.glslFile;
        pm.layers.push_back(std::move(baseLayer));
    } else {
        pm.layers = m_layers;
    }

    for (const ParamDef &d : m_params) {
        ProjectModel::Param p;
        p.id = d.id; p.type = d.type; p.label = d.label; p.group = d.group;
        p.slot = d.slot; p.exposed = d.exposed;
        p.minVal = d.minVal; p.maxVal = d.maxVal; p.defaultVal = d.defaultVal;
        p.value = d.value; p.valueY = d.valueY; p.step = d.step;
        p.options = d.options; p.defaultColor = d.defaultColor; p.color = d.color;
        p.fileKind = d.fileKind; p.filePath = d.filePath;
        pm.params.push_back(std::move(p));

        if (d.type == QLatin1String("float") && !d.mod.isEmpty() && d.mod != QLatin1String("none")) {
            ProjectModel::AudioBinding b;
            b.paramId = d.id; b.source = d.mod; b.amount = d.modAmount;
            pm.audioBindings.push_back(std::move(b));
        }

        if (d.id == QLatin1String("kaleidoscope") || d.id == QLatin1String("rgbSplit")
            || d.id == QLatin1String("scanlines") || d.id == QLatin1String("vignette")
            || d.id == QLatin1String("glitch")) {
            ProjectModel::PostFxNode fx;
            fx.id = d.id; fx.type = d.id;
            fx.enabled = (d.type == QLatin1String("bool")) ? (d.value >= 0.5) : (d.value > 0.01);
            fx.params.insert(QStringLiteral("value"), d.value);
            pm.postFx.push_back(std::move(fx));
        }
    }

    for (const AssetDef &a : m_assets) {
        ProjectModel::AssetMeta am;
        am.id = a.id; am.name = a.name; am.file = a.file; am.kind = a.kind;
        am.slot = a.slot; am.size = a.size; am.exposed = a.exposed;
        am.wrapMode = a.wrapMode; am.filterMode = a.filterMode; am.mipmaps = a.mipmaps;
        pm.assets.push_back(std::move(am));
    }
    pm.recomputeAssetRefCounts();
    return pm;
}

void ShaderBuilder::applyProjectModel(const ProjectModel &pm, bool recompile) {
    const bool prevRestoring = m_restoringState;
    m_restoringState = true;

    m_presetName = pm.name;
    m_presetAuthor = pm.author;
    m_presetDesc = pm.description;
    m_baseScene = std::clamp(pm.baseScene, 0, 5);
    m_useCustomCode = pm.useCustomCode;

    m_lfoRate = pm.modConfig.lfoRate;
    m_lfoShape = pm.modConfig.lfoShape;
    m_audioSens = pm.modConfig.audioSens;

    m_cameraMode = (pm.camera.mode == QLatin1String("3d")) ? QStringLiteral("3d") : QStringLiteral("2d");
    m_cameraRig = pm.camera.rig.isEmpty() ? QStringLiteral("static") : pm.camera.rig;
    m_cameraOrbit = pm.camera.orbit;
    m_modelConfig.scale = pm.camera.scale;
    m_modelConfig.spinSpeed = pm.camera.spinSpeed;
    m_modelConfig.audioPulse = pm.camera.audioPulse;
    m_modelConfig.posX = pm.camera.posX;
    m_modelConfig.posY = pm.camera.posY;
    m_modelConfig.tiltX = pm.camera.tiltX;
    m_modelConfig.opacity = pm.camera.opacity;
    m_modelConfig.renderMode = pm.camera.renderMode;
    m_modelConfig.primaryColor = pm.camera.primaryColor;
    m_modelConfig.secondaryColor = pm.camera.secondaryColor;

    QHash<QString, ProjectModel::AudioBinding> binds;
    for (const auto &b : pm.audioBindings) binds.insert(b.paramId, b);

    m_params.clear();
    for (const auto &p : pm.params) {
        ParamDef d;
        d.id = p.id; d.type = p.type; d.label = p.label; d.group = p.group;
        d.slot = p.slot; d.exposed = p.exposed;
        d.minVal = p.minVal; d.maxVal = p.maxVal; d.defaultVal = p.defaultVal;
        d.value = p.value; d.valueY = p.valueY; d.step = p.step;
        d.options = p.options; d.defaultColor = p.defaultColor; d.color = p.color;
        d.fileKind = p.fileKind; d.filePath = p.filePath;
        if (binds.contains(d.id)) {
            d.mod = binds[d.id].source;
            d.modAmount = binds[d.id].amount;
        }
        m_params.push_back(std::move(d));
    }

    m_assets.clear();
    for (const auto &am : pm.assets) {
        AssetDef a;
        a.id = am.id; a.name = am.name; a.file = am.file; a.kind = am.kind;
        a.slot = am.slot; a.size = am.size; a.exposed = am.exposed;
        a.wrapMode = am.wrapMode; a.filterMode = am.filterMode; a.mipmaps = am.mipmaps;
        a.refCount = am.refCount;
        m_assets.push_back(std::move(a));
    }

    m_layers = pm.layers;
    ensureDefaultLayers();
    if (!m_layers.isEmpty()) m_selectedLayerId = m_layers.first().id;
    loadMaskIntoPainterForLayer(m_selectedLayerId);

    emit metaChanged();
    emit recipeChanged();
    emit modConfigChanged();
    emit cameraChanged();
    emit modelConfigChanged();
    emit paramsChanged();
    emit layersChanged();
    emit selectionChanged();
    emit assetsChanged();
    if (recompile) scheduleCompile();
    pushCurrentToSonora();

    m_restoringState = prevRestoring;
}

QByteArray ShaderBuilder::captureSnapshot() const {
    QJsonObject obj = toProjectModel().toJson();
    obj.remove(QStringLiteral("updatedAt")); // keep byte-identical for dirty baseline checks
    obj.remove(QStringLiteral("createdAt"));
    obj.insert(QStringLiteral("__glsl"), m_glslCode);
    // Include active mask pixel buffer + per-layer mask PNGs so Undo/Redo restores painted strokes!
    if (m_mask && m_mask->imagePtr() && !m_mask->imagePtr()->isNull()) {
        QByteArray curPng;
        QBuffer buf(&curPng);
        if (buf.open(QIODevice::WriteOnly) && m_mask->imagePtr()->save(&buf, "PNG")) {
            QJsonObject maskPngs;
            for (auto it = m_layerMaskPngs.cbegin(); it != m_layerMaskPngs.cend(); ++it) {
                if (it.key() != m_selectedLayerId) {
                    maskPngs.insert(it.key(), QString::fromLatin1(it.value().toBase64()));
                }
            }
            maskPngs.insert(m_selectedLayerId, QString::fromLatin1(curPng.toBase64()));
            obj.insert(QStringLiteral("__maskPngs"), maskPngs);
        }
        obj.insert(QStringLiteral("__maskMeta"), QJsonObject{
            { QStringLiteral("mode"), m_mask->maskMode() },
            { QStringLiteral("invert"), m_mask->invertMask() },
            { QStringLiteral("feather"), m_mask->shapeFeather() },
            { QStringLiteral("expansion"), m_mask->shapeExpansion() },
            { QStringLiteral("brushSize"), m_mask->brushSize() },
            { QStringLiteral("brushHardness"), m_mask->brushHardness() },
            { QStringLiteral("brushOpacity"), m_mask->brushOpacity() }
        });
    }
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

void ShaderBuilder::applySnapshot(const QByteArray &bytes) {
    const QJsonObject obj = QJsonDocument::fromJson(bytes).object();
    ProjectModel pm;
    if (!pm.fromJson(obj)) return;
    if (obj.contains(QStringLiteral("__maskPngs"))) {
        m_layerMaskPngs.clear();
        const QJsonObject mp = obj.value(QStringLiteral("__maskPngs")).toObject();
        for (auto it = mp.begin(); it != mp.end(); ++it) {
            m_layerMaskPngs.insert(it.key(), QByteArray::fromBase64(it.value().toString().toLatin1()));
        }
    }
    const QString prevGlsl = m_glslCode;
    const QString snapGlsl = obj.value(QStringLiteral("__glsl")).toString();
    const bool glslChanged = (!snapGlsl.isEmpty() && snapGlsl != prevGlsl);
    if (!snapGlsl.isEmpty()) m_glslCode = snapGlsl;
    applyProjectModel(pm, glslChanged);
    if (m_mask && obj.contains(QStringLiteral("__maskMeta"))) {
        const QJsonObject mm = obj.value(QStringLiteral("__maskMeta")).toObject();
        m_mask->setBrushSize(mm.value(QStringLiteral("brushSize")).toDouble(m_mask->brushSize()));
        m_mask->setBrushHardness(mm.value(QStringLiteral("brushHardness")).toDouble(m_mask->brushHardness()));
        m_mask->setBrushOpacity(mm.value(QStringLiteral("brushOpacity")).toDouble(m_mask->brushOpacity()));
        m_mask->setInvertMask(mm.value(QStringLiteral("invert")).toBool(false));
    }
    if (glslChanged) emit codeChanged();
}

void ShaderBuilder::commitHistory(const QString &label) {
    if (m_restoringState || !m_history) return;
    m_history->pushSnapshot(label, captureSnapshot());
}

void ShaderBuilder::resetHistoryBaseline() {
    if (!m_history) return;
    m_history->reset(captureSnapshot());
}

void ShaderBuilder::beginEditGesture(const QString &label) {
    if (!m_history) return;
    m_history->beginGesture(label, captureSnapshot());
}

void ShaderBuilder::endEditGesture() {
    if (!m_history) return;
    m_history->endGesture(captureSnapshot());
}

void ShaderBuilder::undo() {
    flushPendingGlslHistory();
    if (!m_history) return;
    const QByteArray snap = m_history->undo();
    if (!snap.isEmpty()) {
        applySnapshot(snap);
        m_statusText = QStringLiteral("Undid edit");
        emit statusChanged();
    }
}

void ShaderBuilder::redo() {
    flushPendingGlslHistory();
    if (!m_history) return;
    const QByteArray snap = m_history->redo();
    if (!snap.isEmpty()) {
        applySnapshot(snap);
        m_statusText = QStringLiteral("Redid edit");
        emit statusChanged();
    }
}

void ShaderBuilder::newProject(bool compile) {
    flushPendingGlslHistory();
    m_restoringState = true;
    m_projectPath.clear();
    m_assets.clear();
    QDir(liveAssetsDir()).removeRecursively();
    QDir().mkpath(QDir(m_liveDir).filePath(QStringLiteral("assets/masks")));
    m_modelConfig = ModelConfig{};
    m_presetName = QStringLiteral("Untitled Project");
    m_presetAuthor = QStringLiteral("You");
    m_presetDesc = QStringLiteral("Built in Sonora FX Studio");
    m_lfoRate = 1.2; m_lfoShape = QStringLiteral("sine"); m_audioSens = 1.0;
    m_baseScene = 0; m_useCustomCode = false;
    m_cameraMode = QStringLiteral("2d");
    m_cameraRig = QStringLiteral("static");
    m_cameraOrbit = false;
    m_layerMaskPngs.clear();
    if (m_mask) {
        m_mask->clearMask(255);
        m_mask->setMaskMode(QStringLiteral("none"));
        m_mask->setPaintMode(false);
        m_mask->setInvertMask(false);
    }
    m_layers.clear();
    ensureDefaultLayers();
    m_selectedLayerId = QStringLiteral("layer_shader_main");
    m_selectedAssetId.clear();
    buildDefaultParamsForScene(0);
    m_glslCode = generateGlslFromRecipe();
    m_restoringState = false;
    emit projectChanged();
    emit metaChanged();
    emit recipeChanged();
    emit modConfigChanged();
    emit modelConfigChanged();
    emit layersChanged();
    emit selectionChanged();
    emit assetsChanged();
    emit codeChanged();
    resetHistoryBaseline();
    if (m_history) m_history->clearRecovery();
    if (compile) compileNow();
    m_statusText = QStringLiteral("Created new project");
    emit statusChanged();
}

QString ShaderBuilder::pickSaveProjectPath() const {
    const QString suggested = sanitizeId(m_presetName) + QStringLiteral(".sonoraviz");
    QString path = QFileDialog::getSaveFileName(nullptr, QStringLiteral("Save Sonora Visualizer Project"),
                                                suggested,
                                                QStringLiteral("Sonora Visualizer Project (*.sonoraviz);;All Files (*)"));
    if (!path.isEmpty() && !path.endsWith(QLatin1String(".sonoraviz"), Qt::CaseInsensitive)) {
        path += QStringLiteral(".sonoraviz");
    }
    return path;
}

bool ShaderBuilder::saveProjectToFile(const QString &zipPath, const QString &thumbnailPngPath) {
    if (zipPath.isEmpty()) return false;
    flushPendingGlslHistory();
    // Ensure painted masks are persisted to assets/masks/ before zipping
    if (m_mask && m_mask->hasActiveMask() && (m_mask->maskMode() == QLatin1String("paint") || m_mask->maskMode() == QLatin1String("image"))) {
        const QString mOut = maskOutputPath(m_selectedLayerId);
        if (!mOut.isEmpty() && m_mask->saveMaskPng(mOut)) {
            registerSavedMask(m_selectedLayerId, mOut);
            saveMaskPngForLayer(m_selectedLayerId);
        }
    }
    QByteArray thumbBytes;
    if (!thumbnailPngPath.isEmpty() && QFileInfo::exists(thumbnailPngPath)) {
        QFile tf(thumbnailPngPath);
        if (tf.open(QIODevice::ReadOnly)) thumbBytes = tf.readAll();
        QFile::remove(thumbnailPngPath);
    }

    QString err;
    const ProjectModel pm = toProjectModel();
    if (!pm.saveArchive(zipPath, m_liveDir, m_glslCode, m_lastCompiledQsb, thumbBytes, &err)) {
        m_statusText = QStringLiteral("Save failed: %1").arg(err);
        emit statusChanged();
        return false;
    }

    m_projectPath = zipPath;
    if (m_history) m_history->markSaved(captureSnapshot());
    emit projectChanged();
    m_statusText = QStringLiteral("Saved %1").arg(QFileInfo(zipPath).fileName());
    emit statusChanged();
    return true;
}

bool ShaderBuilder::openProjectDialog() {
    const QString path = QFileDialog::getOpenFileName(nullptr, QStringLiteral("Open Sonora Visualizer Project"),
                                                      QString(),
                                                      QStringLiteral("Sonora Visualizer Project (*.sonoraviz);;All Files (*)"));
    if (path.isEmpty()) return false;
    return loadProjectFile(path);
}

bool ShaderBuilder::loadProjectFile(const QString &zipPath) {
    ProjectModel pm;
    QString glsl;
    QString extractedQsb;
    QString err;
    if (!pm.loadArchive(zipPath, m_liveDir, &glsl, &extractedQsb, nullptr, &err)) {
        m_statusText = QStringLiteral("Open failed: %1").arg(err);
        emit statusChanged();
        return false;
    }

    m_projectPath = zipPath;
    m_layerMaskPngs.clear();
    for (const auto &l : pm.layers) {
        if (!l.mask.assetRef.isEmpty()) {
            QFile mf(QDir(m_liveDir).filePath(l.mask.assetRef));
            if (mf.open(QIODevice::ReadOnly)) m_layerMaskPngs.insert(l.id, mf.readAll());
        }
    }
    if (!glsl.isEmpty()) m_glslCode = glsl;
    applyProjectModel(pm, true);
    emit projectChanged();
    emit codeChanged();
    resetHistoryBaseline();
    m_statusText = QStringLiteral("Opened %1").arg(QFileInfo(zipPath).fileName());
    emit statusChanged();
    return true;
}

void ShaderBuilder::restoreRecovery() {
    if (!m_history || !m_history->hasRecoverySnapshot()) return;
    const QByteArray raw = m_history->loadRecoverySnapshot();
    if (!raw.isEmpty()) {
        applySnapshot(raw);
        m_history->pushSnapshot(QStringLiteral("Recovered Session"), raw);
    }
    m_hasRecovery = false;
    m_recoveryTime.clear();
    emit recoveryChanged();
    m_statusText = QStringLiteral("Recovered unsaved session");
    emit statusChanged();
}

void ShaderBuilder::discardRecovery() {
    if (m_history) m_history->clearRecovery();
    m_hasRecovery = false;
    m_recoveryTime.clear();
    emit recoveryChanged();
}

void ShaderBuilder::endCleanSession() {
    if (m_history) m_history->endCleanSession();
}

QString ShaderBuilder::generateGlslFromRecipe() const {
    QString s = QString::fromUtf8(kV2Header);
    if (m_baseScene == 0) {
        s += R"GLSL(
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float speed = uP0.x; float twist = uP0.y; float glowAmt = uP0.z * uP3.y; float shapeMix = clamp(uP0.w, 0.0, 1.0);
    float t = uTime * speed;
    vec3 col = bg * 0.65;
    vec3 ro = vec3(sin(t * 0.45) * 0.18, cos(t * 0.37) * 0.14, t * 2.4);
    vec3 rd = normalize(vec3(uv, 1.25 - uBeat * 0.14 * react));
    float dist = 0.0; vec3 tint = vec3(0.0);
    for (int i = 0; i < 48; ++i) {
        vec3 p = ro + rd * dist;
        vec2 q = rot2(p.z * twist * 0.18 + sin(t * 0.3) * 0.25 * uMid * react) * p.xy;
        float r = mix(length(q), max(abs(q.x), abs(q.y)) * 1.12, shapeMix);
        float ang = atan(q.y, q.x) / 6.2831853 + 0.5;
        float band = specAt(abs(ang * 2.0 - 1.0)) * react;
        float wallD = (1.25 + uBass * 0.22 * react - band * 0.26) - r;
        float ringD = max(abs(wallD), abs(fract(p.z * 0.55) - 0.5) * 1.35);
        float rail = exp(-abs(fract(ang * 8.0) - 0.5) * 26.0) * exp(-abs(wallD) * 6.5) * (0.35 + band * 1.2);
        float g = (exp(-ringD * 10.5) * (0.65 + uBeat * 0.9 * react + band * 0.85) + rail * 0.85 + exp(-abs(wallD) * 7.5) * (0.12 + band * 0.35)) * exp(-dist * 0.11) * 0.085 * glowAmt;
        vec3 sc = mix(acc, sec, 0.5 + 0.5 * sin(p.z * 0.38 - t * 0.6 + ang * 6.2831853));
        tint += mix(sc, hi, clamp(band * 0.35 + uBeat * 0.25 * react, 0.0, 0.65)) * g;
        dist += max(0.028, abs(wallD) * 0.55 + 0.015);
        if (dist > 18.0) break;
    }
    return col + tint + mix(sec, hi, 0.55) * exp(-length(uv) * (4.2 - uBeat * 1.1 * react)) * (0.35 + uBass * 0.85 * react) * glowAmt;
}
)GLSL";
    } else if (m_baseScene == 1) {
        s += R"GLSL(
float mapOrb(vec3 p, float react) {
    float spin = uTime * uP0.y;
    p.xz = rot2(spin * 0.65) * p.xz;
    p.yz = rot2(spin * 0.35 + sin(uTime * 0.4) * 0.25) * p.yz;
    float band = specAt(clamp(abs(p.y) / max(0.001, length(p)), 0.0, 1.0)) * react;
    float w1 = sin(p.x * 5.0 + uTime * 2.1) * cos(p.y * 5.0 - uTime * 1.7) * sin(p.z * 5.0 + uTime * 1.3);
    float w2 = sin(p.x * 10.0 - uTime * 3.0 + p.y * 6.0) * 0.35 * (0.2 + uTreble * react);
    return (length(p) - (0.88 + uBeat * 0.12 * react + band * 0.06) - (w1 * (0.08 + uBass * 0.22 * react + band * 0.14) + w2 * (0.05 + uMid * 0.12 * react)) * uP0.x) * 0.68;
}
vec3 calcNormal(vec3 p, float react) {
    vec2 e = vec2(0.003, -0.003);
    return normalize(e.xyy * mapOrb(p + e.xyy, react) + e.yyx * mapOrb(p + e.yyx, react) + e.yxy * mapOrb(p + e.yxy, react) + e.xxx * mapOrb(p + e.xxx, react));
}
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float glowAmt = uP0.z * uP3.y; float zoom = clamp(uP0.w, 1.8, 5.2);
    vec3 ro = vec3(0.0, 0.0, zoom); vec3 rd = normalize(vec3(uv, -1.6));
    float bgRad = length(uv);
    vec3 col = bg * 0.85 + mix(acc, sec, 0.5 + 0.5 * sin(uTime * 0.4 + uv.x)) * exp(-bgRad * 2.1) * (0.22 + uBass * 0.32 * react) * glowAmt;
    float rs = specAt(abs(atan(uv.y, uv.x) / 3.14159265)) * react;
    col += mix(sec, acc, rs) * exp(-abs(bgRad - (0.40 + uBeat * 0.03 * react + rs * 0.05) * (3.0 / zoom)) * 38.0) * (0.28 + rs * 0.65) * glowAmt;
    float t = 0.0, hit = 0.0, closest = 10.0;
    for (int i = 0; i < 52; ++i) { float d = mapOrb(ro + rd * t, react); closest = min(closest, d); if (d < 0.0025) { hit = 1.0; break; } t += d; if (t > 8.5) break; }
    if (hit > 0.5) {
        vec3 n = calcNormal(ro + rd * t, react); vec3 v = -rd;
        float fres = pow(clamp(1.0 - max(dot(n, v), 0.0), 0.0, 1.0), 2.6);
        vec3 baseCol = mix(acc, sec, 0.5 + 0.5 * sin(dot(n, vec3(2.2, 3.1, 1.7)) * 2.4 + uTime * 0.9));
        vec3 l1 = normalize(vec3(1.8, 2.4, 2.2));
        col = bg * 0.28 + baseCol * (0.22 + max(dot(n, l1), 0.0) * 0.55) + mix(acc, sec, 0.55) * fres * (1.25 + uBeat * 0.8 * react) * glowAmt + hi * pow(max(dot(reflect(-l1, n), v), 0.0), 28.0) * (0.75 + uTreble * 0.5 * react);
    } else {
        col += mix(acc, sec, 0.5 + 0.5 * sin(uv.y * 3.0 + uTime)) * exp(-closest * 9.0) * (0.55 + uBeat * 0.65 * react) * glowAmt * 0.65;
    }
    return col;
}
)GLSL";
    } else if (m_baseScene == 2) {
        s += R"GLSL(
float terrainH(vec2 p, float react) {
    float valley = smoothstep(0.55, 4.8, abs(p.x));
    float band = specAt(clamp(abs(p.x) / 9.0, 0.0, 1.0)) * react;
    return max(0.0, sin(p.x * 0.65) * cos(p.y * 0.42) * 0.6 + sin(p.x * 1.45 - p.y * 0.85) * 0.35 + cos(p.y * 1.6) * 0.18 + 0.55) * valley * uP0.y * (0.65 + band * 1.35 + uBass * 0.35 * react);
}
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float speed = uP0.x; float gridGlow = uP0.z * uP3.y; float sunSize = uP0.w;
    vec3 skyCol = mix(mix(bg, acc, 0.28 + uBeat * 0.12 * react), bg * 0.55, clamp(uv.y * 1.45 + 0.25, 0.0, 1.0));
    vec2 sp = vec2(0.0, 0.11); float sd = length(uv - sp); float sr = sunSize * (1.0 + uBeat * 0.06 * react);
    skyCol += mix(acc, sec, 0.4) * exp(-sd * 3.8) * (0.45 + uBass * 0.45 * react) * uP3.y;
    if (sd < sr) {
        float sy = clamp((uv.y - (sp.y - sr)) / max(0.001, 2.0 * sr), 0.0, 1.0);
        float yCut = clamp((0.52 - sy) / 0.52, 0.0, 1.0);
        float gap = mix(0.07, 0.23, yCut);
        float cut = (sy < 0.52 && yCut > 0.10) ? smoothstep(gap - 0.035, gap + 0.035, abs(fract(yCut * 5.0) - 0.5)) : 1.0;
        vec3 sunCol = mix(mix(sec, acc, 0.35) * 1.15, mix(acc, hi, 0.55) * 1.25, pow(sy, 0.85));
        skyCol = mix(skyCol, sunCol, cut * smoothstep(sr, sr - 0.004, sd));
    }
    skyCol += mix(acc, sec, 0.55) * exp(-abs(uv.y + 0.02) * 26.0) * (0.45 + uBass * 0.55 * react) * uP3.y;
    vec3 col = skyCol;
    float camX = sin(uTime * 0.25) * 0.45;
    float camZ = uTime * speed * 3.2;
    float camY = max(1.42 + uBass * 0.12 * react, terrainH(vec2(camX, camZ), react) + 0.45);
    vec3 ro = vec3(camX, camY, camZ);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.10, 1.35));
    if (rd.y < 0.42) {
        float t = 0.15, prevT = 0.15, hit = 0.0;
        vec3 hp = ro;
        for (int i = 0; i < 128; ++i) {
            vec3 p = ro + rd * t;
            float d = p.y - terrainH(p.xz, react);
            if (d <= 0.0) {
                float tLo = prevT, tHi = t;
                for (int b = 0; b < 6; ++b) {
                    float tMid = 0.5 * (tLo + tHi);
                    vec3 pm = ro + rd * tMid;
                    if (pm.y - terrainH(pm.xz, react) > 0.0) tLo = tMid;
                    else tHi = tMid;
                }
                t = 0.5 * (tLo + tHi);
                hp = ro + rd * t;
                hit = 1.0;
                break;
            }
            prevT = t;
            t += 0.08 + t * 0.020;
            if (t > 42.0) break;
        }
        if (hit < 0.5 && rd.y < -0.002) {
            float tg = -ro.y / rd.y;
            if (tg > 0.0 && tg < 60.0) { t = tg; hp = ro + rd * t; hit = 1.0; }
        }
        if (hit > 0.5) {
            float e = 0.08;
            float hx = terrainH(hp.xz + vec2(e, 0.0), react) - terrainH(hp.xz - vec2(e, 0.0), react);
            float hz = terrainH(hp.xz + vec2(0.0, e), react) - terrainH(hp.xz - vec2(0.0, e), react);
            vec3 n = normalize(vec3(-hx, 2.0 * e, -hz));
            float rim = pow(clamp(1.0 - max(dot(n, -rd), 0.0), 0.0, 1.0), 2.5);
            vec2 g = abs(fract(hp.xz * 0.95 - 0.5) - 0.5);
            float elev = clamp(hp.y * 0.55, 0.0, 1.0);
            vec3 ground = bg * 0.14 + mix(bg * 0.22, acc * 0.26, elev) * rim
                        + mix(sec, acc, elev) * exp(-min(g.x, g.y) * 20.0) * gridGlow * (0.55 + uMid * 0.75 * react + uBeat * 0.45 * react);
            float fog = 1.0 - exp(-t * 0.044);
            col = mix(ground, skyCol, clamp(fog * smoothstep(18.0, 42.0, t), 0.0, 0.78));
        }
    }
    return col;
}
)GLSL";
    } else if (m_baseScene == 3) {
        s += R"GLSL(
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float spin = uP0.x; float spread = uP0.y; float glowAmt = uP0.z * uP3.y; float warp = uP0.w;
    vec3 col = bg * 0.65 + mix(acc, sec, 0.5) * exp(-length(uv) * 3.2) * (0.38 + uBass * 0.55 * react) * glowAmt;
    for (int i = 0; i < 72; ++i) {
        float fi = float(i); float layer = mod(fi, 4.0) + 1.0;
        float ang = fi * 2.39996 + uTime * spin * (0.35 + layer * 0.14) * 0.28 + sin(length(uv) * 4.0 * warp - uTime) * 0.35 * warp;
        float rad = (0.10 + fract(fi * 0.61803 + uTime * 0.05 * warp) * 0.72 * spread) * (0.92 + uBeat * 0.16 * react);
        float band = specAt(fract(fi * 0.173)) * react;
        float sGlow = exp(-length(uv - vec2(cos(ang), sin(ang)) * rad) * (28.0 - band * 10.0)) * (0.28 + band * 0.85) * glowAmt;
        col += mix(mix(acc, sec, fract(fi * 0.317)), hi, clamp(sGlow * 0.45, 0.0, 0.8)) * sGlow * 0.62;
    }
    return col;
}
)GLSL";
    } else if (m_baseScene == 4) {
        s += R"GLSL(
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float speed = uP0.x; float scale = uP0.y; float glowAmt = uP0.z * uP3.y; float warp = uP0.w;
    vec2 p = uv * scale * 2.4; float t = uTime * speed; float v = 0.0;
    for (int i = 1; i <= 5; ++i) {
        float fi = float(i);
        p.x += (0.55 / fi) * sin(fi * p.y * warp + t * (0.8 + fi * 0.15) + uMid * 1.4 * react);
        p.y += (0.55 / fi) * cos(fi * p.x * warp - t * (0.7 + fi * 0.12) + uBass * 1.6 * react);
        v += sin(p.x + p.y + t) * 0.25;
    }
    float energy = (0.5 + 0.5 * sin(v * 4.5 + length(p) * 0.5)) * (0.65 + specAt(abs(fract(v * 0.5 + 0.5) * 2.0 - 1.0)) * react * 0.95 + uBeat * 0.45 * react);
    return mix(bg * 0.7, mix(acc, sec, 0.5 + 0.5 * sin(p.x * 0.8 - p.y * 0.8)), energy * glowAmt * 0.85) + hi * pow(clamp(energy, 0.0, 1.0), 4.0) * (0.28 + uTreble * 0.55 * react) * glowAmt;
}
)GLSL";
    } else {
        s += R"GLSL(
vec3 renderScene(vec2 uv, vec3 acc, vec3 sec, vec3 hi, vec3 bg, float react) {
    float speed = uP0.x; float rings = max(4.0, uP0.y); float pull = uP0.z * uP3.y; float swirl = uP0.w;
    float r = length(uv); float a = atan(uv.y, uv.x);
    vec3 col = bg * 0.55;
    for (int i = 0; i < 16; ++i) {
        float fi = float(i);
        float z = fract(fi / rings - uTime * speed * 0.25);
        float rr = pow(z, 1.55) * 1.25;
        float twist = a + (1.0 - z) * swirl * 2.2 + uTime * 0.4;
        float band = specAt(abs(sin(twist * 3.0))) * react;
        float ring = exp(-abs(r - rr) * (28.0 + (1.0 - z) * 24.0)) * (1.0 - z) * (0.45 + band * 1.4 + uBeat * 0.7 * react);
        vec3 rc = mix(acc, sec, z);
        col += mix(rc, hi, clamp(band * 0.45, 0.0, 0.7)) * ring * pull * 0.8;
    }
    return col + mix(sec, hi, 0.4) * exp(-r * 6.0) * (0.35 + uBass * 0.8 * react) * pull;
}
)GLSL";
    }

    s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    float react = max(0.05, uP1.z);

    // XY Camera Offset (uP4.xy)
    uv += uP4.xy * 0.45;

    // Beat Zoom & Shake (uP1.xy)
    if (uP1.x > 0.5) uv *= 1.0 - uBeat * 0.10 * react - uBass * 0.05 * react;
    if (uP1.y > 0.001) uv += vec2(sin(uTime * 19.0), cos(uTime * 17.0)) * uBeat * 0.012 * uP1.y * react;

    // Kaleidoscope Mirror (uP1.w)
    int kMode = int(floor(uP1.w + 0.5));
    if (kMode > 0) {
        float seg = 6.2831853 / float(kMode * 2);
        float kAng = abs(mod(atan(uv.y, uv.x), seg) - seg * 0.5);
        uv = vec2(cos(kAng), sin(kAng)) * length(uv);
    }

    vec3 acc = uP3.z > 0.5 ? uAccent.rgb : uColor0.rgb;
    vec3 sec = uP3.z > 0.5 ? uSecondary.rgb : uColor1.rgb;
    vec3 hi  = uColor2.rgb;
    vec3 bg  = uBgColor.rgb;

    // Glitch Bands (uP3.w)
    if (uP3.w > 0.01) {
        float band = step(0.84, fract(sin(floor(uv.y * 22.0 + uTime * 9.0) * 91.7) * 43758.5));
        uv.x += band * (sin(uTime * 31.0) * 0.06 * uP3.w * (0.4 + uBeat * react));
    }

    // RGB Chromatic Split (uP2.xy)
    vec3 col;
    if (uP2.x > 0.5) {
        float split = (0.004 + uBeat * 0.014 * react + uTreble * 0.008 * react) * uP2.y;
        col.r = renderScene(uv + vec2(split, 0.0), acc, sec, hi, bg, react).r;
        col.g = renderScene(uv, acc, sec, hi, bg, react).g;
        col.b = renderScene(uv - vec2(split, 0.0), acc, sec, hi, bg, react).b;
    } else {
        col = renderScene(uv, acc, sec, hi, bg, react);
    }

    // CRT Scanlines (uP2.zw)
    if (uP2.z > 0.5) {
        float depth = clamp(uP2.w, 0.0, 0.6);
        col *= (1.0 - depth) + depth * sin(qt_TexCoord0.y * max(120.0, uResolution.y) * 1.65);
    }

    // Vignette (uP3.x)
    if (uP3.x > 0.5) col *= 0.58 + 0.42 * (1.0 - smoothstep(0.45, 1.32, length((qt_TexCoord0 - 0.5) * 1.6)));

    col = col / (col + vec3(1.0)) * 1.26;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
    return s;
}

void ShaderBuilder::scheduleCompile() { m_compileTimer->start(); }

QByteArray ShaderBuilder::serializeProjectJson(const QString &id, const QString &qsbFileName,
                                               const QString &fragFileName) const {
    static const char *kIcons[] = { "orbit", "sparkles", "sunset", "sparkles", "waves", "orbit" };
    QJsonArray paramsArr;
    for (const ParamDef &d : m_params) {
        QJsonObject po;
        po.insert(QStringLiteral("id"), d.id);
        po.insert(QStringLiteral("type"), d.type);
        po.insert(QStringLiteral("label"), d.label);
        po.insert(QStringLiteral("group"), d.group);
        po.insert(QStringLiteral("slot"), d.slot);
        po.insert(QStringLiteral("exposed"), d.exposed);
        po.insert(QStringLiteral("mod"), d.mod);
        po.insert(QStringLiteral("modAmount"), d.modAmount);
        if (d.type == QLatin1String("color")) {
            po.insert(QStringLiteral("default"), d.color);
        } else if (d.type == QLatin1String("file")) {
            po.insert(QStringLiteral("fileKind"), d.fileKind);
            po.insert(QStringLiteral("default"), d.filePath);
        } else if (d.type == QLatin1String("bool")) {
            po.insert(QStringLiteral("default"), d.value >= 0.5 ? 1 : 0);
        } else if (d.type == QLatin1String("choice")) {
            po.insert(QStringLiteral("options"), QJsonArray::fromStringList(d.options));
            po.insert(QStringLiteral("default"), static_cast<int>(qRound(d.value)));
        } else if (d.type == QLatin1String("xy")) {
            po.insert(QStringLiteral("default"), d.value);
            po.insert(QStringLiteral("defaultY"), d.valueY);
        } else {
            po.insert(QStringLiteral("min"), d.minVal);
            po.insert(QStringLiteral("max"), d.maxVal);
            po.insert(QStringLiteral("default"), d.value);
            po.insert(QStringLiteral("step"), d.step);
        }
        paramsArr.append(po);
    }
    QJsonObject obj;
    obj.insert(QStringLiteral("version"), 2);
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("name"), m_presetName.trimmed().isEmpty() ? QStringLiteral("My Visual") : m_presetName.trimmed());
    obj.insert(QStringLiteral("author"), m_presetAuthor.trimmed().isEmpty() ? QStringLiteral("You") : m_presetAuthor.trimmed());
    obj.insert(QStringLiteral("description"), m_presetDesc.trimmed());
    obj.insert(QStringLiteral("icon"), QString::fromLatin1(kIcons[std::clamp(m_baseScene, 0, 5)]));
    obj.insert(QStringLiteral("shader"), qsbFileName);
    if (!fragFileName.isEmpty()) obj.insert(QStringLiteral("source"), fragFileName);
    obj.insert(QStringLiteral("modConfig"), QJsonObject{
        { QStringLiteral("lfoRate"), m_lfoRate },
        { QStringLiteral("lfoShape"), m_lfoShape },
        { QStringLiteral("audioSens"), m_audioSens }
    });
    obj.insert(QStringLiteral("modelConfig"), QJsonObject{
        { QStringLiteral("renderMode"), m_modelConfig.renderMode },
        { QStringLiteral("scale"), m_modelConfig.scale },
        { QStringLiteral("spinSpeed"), m_modelConfig.spinSpeed },
        { QStringLiteral("audioPulse"), m_modelConfig.audioPulse },
        { QStringLiteral("posX"), m_modelConfig.posX },
        { QStringLiteral("posY"), m_modelConfig.posY },
        { QStringLiteral("tiltX"), m_modelConfig.tiltX },
        { QStringLiteral("opacity"), m_modelConfig.opacity },
        { QStringLiteral("primaryColor"), m_modelConfig.primaryColor },
        { QStringLiteral("secondaryColor"), m_modelConfig.secondaryColor }
    });
    QJsonArray assetsArr;
    for (const AssetDef &a : m_assets) {
        assetsArr.append(QJsonObject{
            { QStringLiteral("id"), a.id },
            { QStringLiteral("name"), a.name },
            { QStringLiteral("file"), a.file },
            { QStringLiteral("kind"), a.kind },
            { QStringLiteral("slot"), a.slot },
            { QStringLiteral("size"), a.size },
            { QStringLiteral("exposed"), a.exposed },
            { QStringLiteral("wrapMode"), a.wrapMode },
            { QStringLiteral("filterMode"), a.filterMode },
            { QStringLiteral("mipmaps"), a.mipmaps }
        });
    }
    if (!assetsArr.isEmpty()) obj.insert(QStringLiteral("assets"), assetsArr);
    obj.insert(QStringLiteral("camera"), QJsonObject{
        { QStringLiteral("mode"), m_cameraMode },
        { QStringLiteral("rig"), m_cameraRig },
        { QStringLiteral("orbit"), m_cameraOrbit }
    });
    const ProjectModel pm = toProjectModel();
    const QJsonObject fullProjectObj = pm.toJson();
    obj.insert(QStringLiteral("layers"), fullProjectObj.value(QStringLiteral("layers")));
    obj.insert(QStringLiteral("params"), paramsArr);
    return QJsonDocument(obj).toJson(QJsonDocument::Indented);
}

void ShaderBuilder::writePresetJson(const QString &path, const QString &id,
                                    const QString &qsbFileName, const QString &fragFileName) const {
    QFile out(path);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        out.write(serializeProjectJson(id, qsbFileName, fragFileName));
    }
}

void ShaderBuilder::compileNow() {
    flushPendingGlslHistory();
    if (m_qsbBin.isEmpty()) {
        m_errorText = QStringLiteral("Qt Shader Baker (qsb) not found. Set SONORA_QSB_PATH or install Qt ShaderTools.");
        m_statusText = QStringLiteral("Compiler missing");
        emit statusChanged();
        return;
    }
    if (m_compiling) { m_pendingRecompile = true; return; }

    QDir().mkpath(m_liveDir);
    const QString fragPath = QDir(m_liveDir).filePath(QStringLiteral("working.frag"));
    QFile f(fragPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return;
    const QString compiledSource = injectMathHelpers(m_glslCode, &m_injectAfterLine, &m_prependedLineCount);
    f.write(compiledSource.toUtf8());
    f.close();

    ++m_previewSeq;
    const QString qsbName = QStringLiteral("preview_%1.qsb").arg(m_previewSeq);
    const QString outQsb = QDir(m_liveDir).filePath(qsbName);

    m_compiling = true; m_pendingRecompile = false;
    m_statusText = QStringLiteral("Compiling .qsb…");
    emit statusChanged();

    m_proc->setProperty("outQsb", outQsb);
    m_proc->setProperty("qsbName", qsbName);
    m_proc->start(m_qsbBin, { QStringLiteral("--qt6"), QStringLiteral("-o"), outQsb, fragPath });
}

void ShaderBuilder::finishCompile(int exitCode) {
    const QString errOut = QString::fromUtf8(m_proc->readAllStandardError()).trimmed();
    const QString outQsb = m_proc->property("outQsb").toString();
    const QString qsbName = m_proc->property("qsbName").toString();
    m_compiling = false;

    if (exitCode == 0 && QFileInfo::exists(outQsb)) {
        const QString oldQsb = m_lastCompiledQsb;
        m_lastCompiledQsb = outQsb;
        m_lastCompiledJson = QDir(m_liveDir).filePath(QStringLiteral("preset.json"));
        writePresetJson(m_lastCompiledJson, QStringLiteral("_live_preview"), qsbName);

        m_errorText.clear();
        m_errorItems.clear();
        m_firstErrorLine = -1;
        m_statusText = QStringLiteral("COMPILED OK  ·  %1 KB .qsb")
                           .arg(QString::number(QFileInfo(outQsb).size() / 1024.0, 'f', 1));
        logMessage(QStringLiteral("ok"), m_statusText);
        m_previewQsbUrl = QUrl::fromLocalFile(outQsb);
        emit previewReady();
        emit statusChanged();
        emit selectionChanged();
        pushCurrentToSonora();

        if (!oldQsb.isEmpty() && oldQsb != outQsb) {
            QTimer::singleShot(600, this, [oldQsb]() { QFile::remove(oldQsb); });
        }
    } else {
        m_errorItems = parseCompilerErrors(errOut, m_injectAfterLine, m_prependedLineCount);
        m_firstErrorLine = m_errorItems.isEmpty() ? -1 : m_errorItems.first().toMap().value(QStringLiteral("line"), -1).toInt();
        if (!m_errorItems.isEmpty()) {
            QStringList formatted;
            for (const QVariant &v : m_errorItems) formatted.append(v.toMap().value(QStringLiteral("raw")).toString());
            m_errorText = formatted.join(QLatin1Char('\n'));
        } else {
            m_errorText = errOut.isEmpty() ? QStringLiteral("Shader compilation failed.") : errOut;
        }
        m_statusText = m_firstErrorLine > 0
            ? QStringLiteral("GLSL ERROR (line %1)").arg(m_firstErrorLine)
            : QStringLiteral("GLSL ERROR");
        logMessage(QStringLiteral("error"), m_errorText);
        emit statusChanged();
        emit selectionChanged();
    }

    if (m_pendingRecompile) { m_pendingRecompile = false; compileNow(); }
}

void ShaderBuilder::pushCurrentToSonora() {
    if (!m_bridge || m_lastCompiledQsb.isEmpty()) return;
    if (!m_lastCompiledJson.isEmpty()) {
        writePresetJson(m_lastCompiledJson, QStringLiteral("_live_preview"),
                        QFileInfo(m_lastCompiledQsb).fileName());
    }
    m_bridge->sendLivePreview(
        m_lastCompiledQsb, m_lastCompiledJson,
        m_presetName.trimmed().isEmpty() ? QStringLiteral("Live Preview") : m_presetName.trimmed(),
        packFloatSlots(), packColorSlots());
}

QString ShaderBuilder::saveToSonora() {
    if (m_lastCompiledQsb.isEmpty() || !QFileInfo::exists(m_lastCompiledQsb)) {
        m_statusText = QStringLiteral("Compile first before saving");
        emit statusChanged();
        return {};
    }
    const QString id = sanitizeId(m_presetName);
    const QString destDir = QDir(m_visualizersDir).filePath(id);
    QDir().mkpath(destDir);

    const QString qsbFile = id + QStringLiteral(".qsb");
    const QString fragFile = id + QStringLiteral(".frag");
    const QString destQsb = QDir(destDir).filePath(qsbFile);
    QFile::remove(destQsb);
    if (!QFile::copy(m_lastCompiledQsb, destQsb)) {
        m_statusText = QStringLiteral("Failed to write preset file");
        emit statusChanged();
        return {};
    }

    QFile fragOut(QDir(destDir).filePath(fragFile));
    if (fragOut.open(QIODevice::WriteOnly | QIODevice::Truncate)) fragOut.write(m_glslCode.toUtf8());

    copyAssetsToDir(QDir(destDir).filePath(QStringLiteral("assets")));

    writePresetJson(QDir(destDir).filePath(QStringLiteral("preset.json")), id, qsbFile, fragFile);
    refreshSavedPresets();
    if (m_bridge) m_bridge->sendReloadAndSelect(id);

    int editorOnlyCount = 0;
    for (const auto &l : m_layers) {
        if (l.type == QLatin1String("image") || l.type == QLatin1String("fx")
            || l.type == QLatin1String("hud") || l.mask.type != QLatin1String("none")) {
            ++editorOnlyCount;
        }
    }
    if (editorOnlyCount > 0) {
        logMessage(QStringLiteral("warn"),
                   QStringLiteral("Exported shader & metadata to Sonora. Note: %1 Studio layer/mask/HUD overlay(s) are saved in preset.json metadata but SonoraApp currently renders the primary shader + 3D model overlay.")
                       .arg(editorOnlyCount));
    }

    m_statusText = QStringLiteral("Saved “%1” (%2 exposed to Sonora)").arg(m_presetName).arg(exposedCount());
    emit statusChanged();
    return id;
}

bool ShaderBuilder::copyAiSpec() const {
    QFile f(QStringLiteral(":/spec/SHADER_SPEC.md"));
    if (!f.open(QIODevice::ReadOnly)) return false;
    return copyText(QString::fromUtf8(f.readAll()));
}

bool ShaderBuilder::copyText(const QString &text) const {
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(text);
        return true;
    }
    return false;
}

void ShaderBuilder::openPresetsFolder() const {
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_visualizersDir));
}
