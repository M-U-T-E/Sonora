#include "ShaderPresetManager.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

namespace {
constexpr double kPi = 3.14159265358979323846;

double evalLfoWave(double timeSec, double rateHz, const QString &shape) {
    const double phase = std::fmod(std::max(0.0, timeSec) * std::max(0.05, rateHz), 1.0);
    if (shape == QLatin1String("triangle")) return 1.0 - 4.0 * std::abs(phase - 0.5);
    if (shape == QLatin1String("saw")) return phase * 2.0 - 1.0;
    if (shape == QLatin1String("square")) return phase < 0.5 ? 1.0 : -1.0;
    return std::sin(phase * 2.0 * kPi);
}

QString remixesFilePath(const QString &userDir) {
    return QDir(userDir).filePath(QStringLiteral("remixes.json"));
}

QString sanitizeId(const QString &raw) {
    QString out;
    out.reserve(raw.size());
    for (QChar ch : raw.toLower()) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-')) {
            out.append(ch);
        } else if (ch == QLatin1Char(' ')) {
            out.append(QLatin1Char('_'));
        }
    }
    return out.isEmpty() ? QStringLiteral("custom_shader") : out;
}

QVector<ShaderPresetManager::ParamDef> parseParamsArray(const QJsonArray &arr, int version) {
    QVector<ShaderPresetManager::ParamDef> out;
    out.reserve(arr.size());
    int nextFloatSlot = 0;
    int nextColorSlot = 0;

    for (int i = 0; i < arr.size(); ++i) {
        const QJsonObject po = arr[i].toObject();
        ShaderPresetManager::ParamDef d;
        d.id = po.value(QStringLiteral("id")).toString(QStringLiteral("p%1").arg(i));
        d.type = po.value(QStringLiteral("type")).toString(QStringLiteral("float")).toLower();
        if (d.type != QLatin1String("bool") && d.type != QLatin1String("choice")
            && d.type != QLatin1String("color") && d.type != QLatin1String("xy")
            && d.type != QLatin1String("file")) {
            d.type = QStringLiteral("float");
        }
        d.label = po.value(QStringLiteral("label")).toString(QStringLiteral("Param %1").arg(i + 1));
        d.group = po.value(QStringLiteral("group")).toString(
            d.type == QLatin1String("color") ? QStringLiteral("Colors") : QStringLiteral("Controls"));
        // v1 presets (<=4 knobs) stay exposed by default; v2 presets respect explicit flag.
        d.exposed = po.contains(QStringLiteral("exposed"))
            ? po.value(QStringLiteral("exposed")).toBool(false)
            : (version < 2 || i < 4);
        d.mod = po.value(QStringLiteral("mod")).toString(QStringLiteral("none")).toLower();
        d.modAmount = std::clamp(po.value(QStringLiteral("modAmount")).toDouble(0.5), 0.0, 2.0);

        if (d.type == QLatin1String("color")) {
            const int explicitSlot = po.contains(QStringLiteral("slot"))
                ? po.value(QStringLiteral("slot")).toInt(nextColorSlot)
                : nextColorSlot;
            d.slot = std::clamp(explicitSlot, 0, ShaderPresetManager::kColorSlots - 1);
            nextColorSlot = std::max(nextColorSlot, d.slot + 1);
            const QString defHex = po.value(QStringLiteral("default")).toString(QStringLiteral("#8B5CF6"));
            d.defaultColor = QColor(defHex).isValid() ? defHex : QStringLiteral("#8B5CF6");
        } else if (d.type == QLatin1String("file")) {
            d.slot = std::clamp(po.value(QStringLiteral("slot")).toInt(0), 0, 3);
            d.fileKind = po.value(QStringLiteral("fileKind")).toString(QStringLiteral("any")).toLower();
            d.defaultFile = po.value(QStringLiteral("default")).toString();
        } else {
            const int explicitSlot = po.contains(QStringLiteral("slot"))
                ? po.value(QStringLiteral("slot")).toInt(nextFloatSlot)
                : nextFloatSlot;
            d.slot = std::clamp(explicitSlot, 0, ShaderPresetManager::kMaxFloatSlots - 1);
            nextFloatSlot = std::max(nextFloatSlot, d.slot + (d.type == QLatin1String("xy") ? 2 : 1));

            if (d.type == QLatin1String("bool")) {
                d.minVal = 0.0; d.maxVal = 1.0; d.step = 1.0;
                const QJsonValue dv = po.value(QStringLiteral("default"));
                d.defaultVal = dv.isBool() ? (dv.toBool() ? 1.0 : 0.0) : (dv.toDouble(0.0) >= 0.5 ? 1.0 : 0.0);
            } else if (d.type == QLatin1String("choice")) {
                const QJsonArray opts = po.value(QStringLiteral("options")).toArray();
                for (const QJsonValue &ov : opts) d.options.append(ov.toString());
                if (d.options.isEmpty()) d.options = { QStringLiteral("Off"), QStringLiteral("On") };
                d.minVal = 0.0;
                d.maxVal = std::max(0, static_cast<int>(d.options.size()) - 1);
                d.step = 1.0;
                d.defaultVal = std::clamp(po.value(QStringLiteral("default")).toDouble(0.0), d.minVal, d.maxVal);
            } else if (d.type == QLatin1String("xy")) {
                d.minVal = -1.0; d.maxVal = 1.0; d.step = 0.02;
                d.defaultVal = std::clamp(po.value(QStringLiteral("default")).toDouble(0.0), -1.0, 1.0);
                d.defaultValY = std::clamp(po.value(QStringLiteral("defaultY")).toDouble(0.0), -1.0, 1.0);
            } else {
                d.minVal = po.value(QStringLiteral("min")).toDouble(0.0);
                d.maxVal = po.value(QStringLiteral("max")).toDouble(2.0);
                if (d.maxVal <= d.minVal) d.maxVal = d.minVal + 1.0;
                d.defaultVal = std::clamp(po.value(QStringLiteral("default")).toDouble(1.0), d.minVal, d.maxVal);
                d.step = std::max(0.001, po.value(QStringLiteral("step")).toDouble(0.05));
            }
        }
        out.push_back(std::move(d));
    }
    return out;
}
QVector<ShaderPresetManager::AssetDef> parseAssetsArray(const QJsonArray &arr) {
    QVector<ShaderPresetManager::AssetDef> out;
    out.reserve(arr.size());
    for (int i = 0; i < arr.size(); ++i) {
        const QJsonObject ao = arr[i].toObject();
        ShaderPresetManager::AssetDef a;
        a.id = ao.value(QStringLiteral("id")).toString(QStringLiteral("asset_%1").arg(i));
        a.name = ao.value(QStringLiteral("name")).toString(QFileInfo(ao.value(QStringLiteral("file")).toString()).fileName());
        a.file = ao.value(QStringLiteral("file")).toString();
        a.kind = ao.value(QStringLiteral("kind")).toString(QStringLiteral("data")).toLower();
        a.slot = ao.value(QStringLiteral("slot")).toInt(-1);
        a.size = ao.value(QStringLiteral("size")).toVariant().toLongLong();
        a.exposed = ao.value(QStringLiteral("exposed")).toBool(false);
        if (!a.file.isEmpty()) out.push_back(std::move(a));
    }
    return out;
}

ShaderPresetManager::ModelConfig parseModelConfig(const QJsonObject &mo) {
    ShaderPresetManager::ModelConfig cfg;
    if (mo.isEmpty()) return cfg;
    cfg.renderMode = mo.value(QStringLiteral("renderMode")).toString(cfg.renderMode).toLower();
    cfg.scale = std::clamp(mo.value(QStringLiteral("scale")).toDouble(cfg.scale), 0.1, 4.0);
    cfg.spinSpeed = std::clamp(mo.value(QStringLiteral("spinSpeed")).toDouble(cfg.spinSpeed), -4.0, 4.0);
    cfg.audioPulse = std::clamp(mo.value(QStringLiteral("audioPulse")).toDouble(cfg.audioPulse), 0.0, 2.0);
    cfg.posX = std::clamp(mo.value(QStringLiteral("posX")).toDouble(cfg.posX), -1.0, 1.0);
    cfg.posY = std::clamp(mo.value(QStringLiteral("posY")).toDouble(cfg.posY), -1.0, 1.0);
    cfg.tiltX = std::clamp(mo.value(QStringLiteral("tiltX")).toDouble(cfg.tiltX), -1.5, 1.5);
    cfg.opacity = std::clamp(mo.value(QStringLiteral("opacity")).toDouble(cfg.opacity), 0.05, 1.0);
    const QString c1 = mo.value(QStringLiteral("primaryColor")).toString();
    if (QColor(c1).isValid()) cfg.primaryColor = c1;
    const QString c2 = mo.value(QStringLiteral("secondaryColor")).toString();
    if (QColor(c2).isValid()) cfg.secondaryColor = c2;
    return cfg;
}

QVariantMap modelConfigToMap(const ShaderPresetManager::ModelConfig &cfg) {
    return QVariantMap{
        { QStringLiteral("renderMode"), cfg.renderMode },
        { QStringLiteral("scale"), cfg.scale },
        { QStringLiteral("spinSpeed"), cfg.spinSpeed },
        { QStringLiteral("audioPulse"), cfg.audioPulse },
        { QStringLiteral("posX"), cfg.posX },
        { QStringLiteral("posY"), cfg.posY },
        { QStringLiteral("tiltX"), cfg.tiltX },
        { QStringLiteral("opacity"), cfg.opacity },
        { QStringLiteral("primaryColor"), cfg.primaryColor },
        { QStringLiteral("secondaryColor"), cfg.secondaryColor }
    };
}

QUrl resolveAssetUrl(const QString &baseDir, const QString &relOrAbs) {
    if (relOrAbs.isEmpty()) return {};
    if (relOrAbs.startsWith(QLatin1String("file:///")) || relOrAbs.startsWith(QLatin1String("qrc:/"))) {
        return QUrl(relOrAbs);
    }
    const QFileInfo fi(relOrAbs);
    if (fi.isAbsolute()) return fi.exists() ? QUrl::fromLocalFile(fi.absoluteFilePath()) : QUrl();
    if (baseDir.isEmpty()) return {};
    const QString full = QDir(baseDir).filePath(relOrAbs);
    return QFileInfo::exists(full) ? QUrl::fromLocalFile(full) : QUrl();
}
} // namespace

ShaderPresetManager::ShaderPresetManager(QObject *parent)
    : QObject(parent) {
    m_liveFloats.fill(1.0f);
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    m_userDir = QDir(dataDir).filePath(QStringLiteral("visualizers"));
    QDir().mkpath(m_userDir);

    loadRemixes();
    reload();
}

const ShaderPresetManager::Preset *ShaderPresetManager::findPreset(const QString &id) const {
    for (const Preset &p : m_presets) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

void ShaderPresetManager::loadRemixes() {
    m_remixes.clear();
    QFile f(remixesFilePath(m_userDir));
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;

    const QJsonObject root = doc.object();
    for (auto it = root.constBegin(); it != root.constEnd(); ++it) {
        RemixState state;
        if (it.value().isArray()) {
            // Migrate legacy v1 array remixes cleanly.
            const QJsonArray arr = it.value().toArray();
            for (int i = 0; i < arr.size(); ++i) {
                state.floats.insert(QStringLiteral("p%1").arg(i), arr[i].toDouble(1.0));
            }
        } else if (it.value().isObject()) {
            const QJsonObject obj = it.value().toObject();
            const QJsonObject fo = obj.value(QStringLiteral("p")).toObject();
            for (auto fi = fo.constBegin(); fi != fo.constEnd(); ++fi) {
                state.floats.insert(fi.key(), fi.value().toDouble());
            }
            const QJsonObject co = obj.value(QStringLiteral("c")).toObject();
            for (auto ci = co.constBegin(); ci != co.constEnd(); ++ci) {
                const QString hex = ci.value().toString();
                if (QColor(hex).isValid()) state.colors.insert(ci.key(), hex);
            }
            const QJsonObject filo = obj.value(QStringLiteral("f")).toObject();
            for (auto fli = filo.constBegin(); fli != filo.constEnd(); ++fli) {
                state.files.insert(fli.key(), fli.value().toString());
            }
        }
        m_remixes.insert(it.key(), std::move(state));
    }
}

void ShaderPresetManager::saveRemixes() const {
    QJsonObject root;
    for (auto it = m_remixes.constBegin(); it != m_remixes.constEnd(); ++it) {
        QJsonObject fo;
        for (auto fi = it.value().floats.constBegin(); fi != it.value().floats.constEnd(); ++fi) {
            fo.insert(fi.key(), fi.value());
        }
        QJsonObject co;
        for (auto ci = it.value().colors.constBegin(); ci != it.value().colors.constEnd(); ++ci) {
            co.insert(ci.key(), ci.value());
        }
        QJsonObject filo;
        for (auto fli = it.value().files.constBegin(); fli != it.value().files.constEnd(); ++fli) {
            filo.insert(fli.key(), fli.value());
        }
        root.insert(it.key(), QJsonObject{
            { QStringLiteral("p"), fo },
            { QStringLiteral("c"), co },
            { QStringLiteral("f"), filo }
        });
    }
    QFile f(remixesFilePath(m_userDir));
    if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }
}

void ShaderPresetManager::loadPresetJson(const QString &jsonPath, const QString &baseUrl, bool builtin) {
    QFile f(jsonPath);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) return;
    const QJsonObject obj = doc.object();

    const QString id = sanitizeId(obj.value(QStringLiteral("id")).toString());
    const QString shaderFile = obj.value(QStringLiteral("shader")).toString();
    if (id.isEmpty() || shaderFile.isEmpty()) return;

    Preset p;
    p.id = id;
    p.name = obj.value(QStringLiteral("name")).toString(id);
    p.author = obj.value(QStringLiteral("author")).toString(QStringLiteral("Community"));
    p.description = obj.value(QStringLiteral("description")).toString();
    p.icon = obj.value(QStringLiteral("icon")).toString(QStringLiteral("sparkles"));
    p.qsbUrl = builtin
        ? (baseUrl + shaderFile)
        : QUrl::fromLocalFile(QDir(baseUrl).filePath(shaderFile)).toString();
    p.sourceDir = builtin ? QString() : baseUrl;
    p.builtin = builtin;
    const int ver = obj.value(QStringLiteral("version")).toInt(1);
    const QJsonObject mc = obj.value(QStringLiteral("modConfig")).toObject();
    if (!mc.isEmpty()) {
        p.modConfig.lfoRate = std::clamp(mc.value(QStringLiteral("lfoRate")).toDouble(1.2), 0.05, 10.0);
        p.modConfig.lfoShape = mc.value(QStringLiteral("lfoShape")).toString(QStringLiteral("sine"));
        p.modConfig.audioSens = std::clamp(mc.value(QStringLiteral("audioSens")).toDouble(1.0), 0.1, 3.0);
    }
    p.modelConfig = parseModelConfig(obj.value(QStringLiteral("modelConfig")).toObject());
    p.assets = parseAssetsArray(obj.value(QStringLiteral("assets")).toArray());
    p.params = parseParamsArray(obj.value(QStringLiteral("params")).toArray(), ver);

    for (const Preset &existing : m_presets) {
        if (existing.id == p.id) return;
    }
    m_presets.push_back(std::move(p));
}

void ShaderPresetManager::reload() {
    m_presets.clear();

    for (const QString &name : { QStringLiteral("neon_tunnel"),
                                 QStringLiteral("liquid_orb"),
                                 QStringLiteral("cyber_terrain") }) {
        loadPresetJson(QStringLiteral(":/shaders/%1.json").arg(name),
                       QStringLiteral("qrc:/shaders/"), true);
    }

    const QDir dir(m_userDir);
    const QStringList subdirs = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const QString &sub : subdirs) {
        if (sub.startsWith(QLatin1Char('_'))) continue;
        const QString subPath = dir.filePath(sub);
        const QString jsonPath = QDir(subPath).filePath(QStringLiteral("preset.json"));
        if (QFileInfo::exists(jsonPath)) {
            loadPresetJson(jsonPath, subPath, false);
        }
    }

    emit presetsChanged();
}

QVariantMap ShaderPresetManager::toVariantMap(const Preset &p) const {
    const auto remixIt = m_remixes.constFind(p.id);
    QVariantList paramList;
    paramList.reserve(p.params.size());
    for (const ParamDef &d : p.params) {
        double numVal = d.defaultVal;
        double numValY = d.defaultValY;
        QString colVal = d.defaultColor;
        QString fileVal = d.defaultFile;
        if (remixIt != m_remixes.constEnd()) {
            if (d.type == QLatin1String("color")) {
                colVal = remixIt.value().colors.value(d.id, d.defaultColor);
            } else if (d.type == QLatin1String("file")) {
                fileVal = remixIt.value().files.value(d.id, d.defaultFile);
            } else {
                const auto fi = remixIt.value().floats.constFind(d.id);
                if (fi != remixIt.value().floats.constEnd()) {
                    numVal = std::clamp(fi.value(), d.minVal, d.maxVal);
                }
                if (d.type == QLatin1String("xy")) {
                    const auto fyi = remixIt.value().floats.constFind(d.id + QStringLiteral("_y"));
                    if (fyi != remixIt.value().floats.constEnd()) {
                        numValY = std::clamp(fyi.value(), -1.0, 1.0);
                    }
                }
            }
        }
        paramList.append(QVariantMap{
            { QStringLiteral("id"), d.id },
            { QStringLiteral("type"), d.type },
            { QStringLiteral("label"), d.label },
            { QStringLiteral("group"), d.group },
            { QStringLiteral("slot"), d.slot },
            { QStringLiteral("exposed"), d.exposed },
            { QStringLiteral("mod"), d.mod },
            { QStringLiteral("modAmount"), d.modAmount },
            { QStringLiteral("min"), d.minVal },
            { QStringLiteral("max"), d.maxVal },
            { QStringLiteral("defaultValue"), d.defaultVal },
            { QStringLiteral("value"), numVal },
            { QStringLiteral("valueY"), numValY },
            { QStringLiteral("step"), d.step },
            { QStringLiteral("options"), d.options },
            { QStringLiteral("defaultColor"), d.defaultColor },
            { QStringLiteral("color"), colVal },
            { QStringLiteral("fileKind"), d.fileKind },
            { QStringLiteral("filePath"), fileVal }
        });
    }
    return QVariantMap{
        { QStringLiteral("id"), p.id },
        { QStringLiteral("name"), p.name },
        { QStringLiteral("author"), p.author },
        { QStringLiteral("description"), p.description },
        { QStringLiteral("icon"), p.icon },
        { QStringLiteral("qsbUrl"), p.qsbUrl },
        { QStringLiteral("builtin"), p.builtin },
        { QStringLiteral("live"), false },
        { QStringLiteral("params"), paramList }
    };
}

QVariantList ShaderPresetManager::presets() const {
    QVariantList out;
    out.reserve(m_presets.size());
    for (const Preset &p : m_presets) out.append(toVariantMap(p));
    return out;
}

QVariantMap ShaderPresetManager::presetById(const QString &presetId) const {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) return m_livePreset;
    if (const Preset *p = findPreset(presetId)) return toVariantMap(*p);
    return {};
}

QVector4D ShaderPresetManager::paramBank(const QString &presetId, int bankIndex) const {
    if (bankIndex < 0 || bankIndex >= kFloatBanks) return QVector4D(0, 0, 0, 0);
    const int base = bankIndex * 4;
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        return QVector4D(m_liveFloats[base], m_liveFloats[base + 1],
                         m_liveFloats[base + 2], m_liveFloats[base + 3]);
    }
    std::array<float, 4> out { 0.0f, 0.0f, 0.0f, 0.0f };
    if (bankIndex == 0) out = { 1.0f, 1.0f, 1.0f, 1.0f }; // sensible v1 default
    if (const Preset *p = findPreset(presetId)) {
        const auto remixIt = m_remixes.constFind(p->id);
        for (const ParamDef &d : p->params) {
            if (d.type == QLatin1String("color") || d.type == QLatin1String("file")) continue;
            if (d.slot >= base && d.slot < base + 4) {
                double val = d.defaultVal;
                if (remixIt != m_remixes.constEnd()) {
                    const auto fi = remixIt.value().floats.constFind(d.id);
                    if (fi != remixIt.value().floats.constEnd()) {
                        val = std::clamp(fi.value(), d.minVal, d.maxVal);
                    }
                }
                out[d.slot - base] = static_cast<float>(val);
            }
            if (d.type == QLatin1String("xy") && d.slot + 1 >= base && d.slot + 1 < base + 4) {
                double valY = d.defaultValY;
                if (remixIt != m_remixes.constEnd()) {
                    const auto fyi = remixIt.value().floats.constFind(d.id + QStringLiteral("_y"));
                    if (fyi != remixIt.value().floats.constEnd()) {
                        valY = std::clamp(fyi.value(), -1.0, 1.0);
                    }
                }
                out[d.slot + 1 - base] = static_cast<float>(valY);
            }
        }
    }
    return QVector4D(out[0], out[1], out[2], out[3]);
}

QVector4D ShaderPresetManager::modulatedParamBank(const QString &presetId, int bankIndex,
                                                   double timeSec, double bass, double mid, double high) const {
    QVector4D baseVec = paramBank(presetId, bankIndex);
    if (bankIndex < 0 || bankIndex >= kFloatBanks) return baseVec;
    const int baseSlot = bankIndex * 4;
    float out[4] = { baseVec.x(), baseVec.y(), baseVec.z(), baseVec.w() };

    auto applyMod = [&](double val, double minV, double maxV, const QString &mod, double amt,
                        double lfoRate, const QString &lfoShape, double audioSens) -> double {
        if (mod == QLatin1String("none") || mod.isEmpty()) return val;
        const double span = std::max(0.05, maxV - minV);
        double delta = 0.0;
        if (mod == QLatin1String("lfo")) delta = evalLfoWave(timeSec, lfoRate, lfoShape) * span * 0.30 * amt;
        else if (mod == QLatin1String("bass")) delta = bass * audioSens * span * 0.45 * amt;
        else if (mod == QLatin1String("mid")) delta = mid * audioSens * span * 0.45 * amt;
        else if (mod == QLatin1String("high")) delta = high * audioSens * span * 0.45 * amt;
        return std::clamp(val + delta, minV, maxV);
    };

    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        const double lfoRate = m_livePreset.value(QStringLiteral("lfoRate"), 1.2).toDouble();
        const QString lfoShape = m_livePreset.value(QStringLiteral("lfoShape"), QStringLiteral("sine")).toString();
        const double sens = m_livePreset.value(QStringLiteral("audioSens"), 1.0).toDouble();
        for (const QVariant &v : list) {
            const QVariantMap m = v.toMap();
            const QString t = m.value(QStringLiteral("type")).toString();
            const int slot = m.value(QStringLiteral("slot")).toInt();
            if (t != QLatin1String("float") || slot < baseSlot || slot >= baseSlot + 4) continue;
            const QString mod = m.value(QStringLiteral("mod")).toString();
            if (mod == QLatin1String("none") || mod.isEmpty()) continue;
            out[slot - baseSlot] = static_cast<float>(applyMod(
                out[slot - baseSlot], m.value(QStringLiteral("min")).toDouble(),
                m.value(QStringLiteral("max")).toDouble(), mod,
                m.value(QStringLiteral("modAmount"), 0.5).toDouble(), lfoRate, lfoShape, sens));
        }
        return QVector4D(out[0], out[1], out[2], out[3]);
    }

    if (const Preset *p = findPreset(presetId)) {
        for (const ParamDef &d : p->params) {
            if (d.type != QLatin1String("float") || d.slot < baseSlot || d.slot >= baseSlot + 4) continue;
            if (d.mod == QLatin1String("none") || d.mod.isEmpty()) continue;
            out[d.slot - baseSlot] = static_cast<float>(applyMod(
                out[d.slot - baseSlot], d.minVal, d.maxVal, d.mod, d.modAmount,
                p->modConfig.lfoRate, p->modConfig.lfoShape, p->modConfig.audioSens));
        }
    }
    return QVector4D(out[0], out[1], out[2], out[3]);
}

bool ShaderPresetManager::presetHasModulation(const QString &presetId) const {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        for (const QVariant &v : list) {
            const QString m = v.toMap().value(QStringLiteral("mod")).toString();
            if (!m.isEmpty() && m != QLatin1String("none")) return true;
        }
        return false;
    }
    if (const Preset *p = findPreset(presetId)) {
        for (const ParamDef &d : p->params) {
            if (!d.mod.isEmpty() && d.mod != QLatin1String("none")) return true;
        }
    }
    return false;
}

QColor ShaderPresetManager::colorSlot(const QString &presetId, int slotIndex) const {
    if (slotIndex < 0 || slotIndex >= kColorSlots) return QColor(QStringLiteral("#8B5CF6"));
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        return m_liveColors[slotIndex];
    }
    if (const Preset *p = findPreset(presetId)) {
        const auto remixIt = m_remixes.constFind(p->id);
        for (const ParamDef &d : p->params) {
            if (d.type == QLatin1String("color") && d.slot == slotIndex) {
                QString hex = d.defaultColor;
                if (remixIt != m_remixes.constEnd()) {
                    hex = remixIt.value().colors.value(d.id, d.defaultColor);
                }
                const QColor c(hex);
                if (c.isValid()) return c;
            }
        }
    }
    static const char *kFallbacks[kColorSlots] = { "#8B5CF6", "#22D3EE", "#F472B6", "#070812" };
    return QColor(QString::fromLatin1(kFallbacks[slotIndex]));
}

QUrl ShaderPresetManager::textureSlotUrl(const QString &presetId, int slotIndex) const {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QString srcDir = m_livePreset.value(QStringLiteral("sourceDir")).toString();
        for (const QVariant &v : m_livePreset.value(QStringLiteral("params")).toList()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("type")).toString() == QLatin1String("file")
                && m.value(QStringLiteral("fileKind")).toString() == QLatin1String("image")
                && m.value(QStringLiteral("slot")).toInt() == slotIndex) {
                const QUrl u = resolveAssetUrl(srcDir, m.value(QStringLiteral("filePath")).toString());
                if (!u.isEmpty()) return u;
            }
        }
        for (const QVariant &v : m_livePreset.value(QStringLiteral("assets")).toList()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("kind")).toString() == QLatin1String("image")
                && m.value(QStringLiteral("slot")).toInt() == slotIndex) {
                const QUrl u = resolveAssetUrl(srcDir, m.value(QStringLiteral("file")).toString());
                if (!u.isEmpty()) return u;
            }
        }
        return {};
    }
    const Preset *p = findPreset(presetId);
    if (!p) return {};
    const auto remixIt = m_remixes.constFind(p->id);
    for (const ParamDef &d : p->params) {
        if (d.type == QLatin1String("file") && d.fileKind == QLatin1String("image") && d.slot == slotIndex) {
            const QString val = (remixIt != m_remixes.constEnd())
                ? remixIt.value().files.value(d.id, d.defaultFile)
                : d.defaultFile;
            const QUrl u = resolveAssetUrl(p->sourceDir, val);
            if (!u.isEmpty()) return u;
        }
    }
    for (const AssetDef &a : p->assets) {
        if (a.kind == QLatin1String("image") && a.slot == slotIndex) {
            return resolveAssetUrl(p->sourceDir, a.file);
        }
    }
    return {};
}

QUrl ShaderPresetManager::activeModelUrl(const QString &presetId) const {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QString srcDir = m_livePreset.value(QStringLiteral("sourceDir")).toString();
        for (const QVariant &v : m_livePreset.value(QStringLiteral("params")).toList()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("type")).toString() == QLatin1String("file")
                && m.value(QStringLiteral("fileKind")).toString() == QLatin1String("model")) {
                const QUrl u = resolveAssetUrl(srcDir, m.value(QStringLiteral("filePath")).toString());
                if (!u.isEmpty()) return u;
            }
        }
        for (const QVariant &v : m_livePreset.value(QStringLiteral("assets")).toList()) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("kind")).toString() == QLatin1String("model")) {
                const QUrl u = resolveAssetUrl(srcDir, m.value(QStringLiteral("file")).toString());
                if (!u.isEmpty()) return u;
            }
        }
        return {};
    }
    const Preset *p = findPreset(presetId);
    if (!p) return {};
    const auto remixIt = m_remixes.constFind(p->id);
    for (const ParamDef &d : p->params) {
        if (d.type == QLatin1String("file") && d.fileKind == QLatin1String("model")) {
            const QString val = (remixIt != m_remixes.constEnd())
                ? remixIt.value().files.value(d.id, d.defaultFile)
                : d.defaultFile;
            const QUrl u = resolveAssetUrl(p->sourceDir, val);
            if (!u.isEmpty()) return u;
        }
    }
    for (const AssetDef &a : p->assets) {
        if (a.kind == QLatin1String("model")) {
            return resolveAssetUrl(p->sourceDir, a.file);
        }
    }
    return {};
}

QVariantMap ShaderPresetManager::modelConfig(const QString &presetId) const {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantMap mc = m_livePreset.value(QStringLiteral("modelConfig")).toMap();
        if (!mc.isEmpty()) return mc;
    }
    if (const Preset *p = findPreset(presetId)) return modelConfigToMap(p->modelConfig);
    return modelConfigToMap(ModelConfig{});
}

void ShaderPresetManager::setFileParamValue(const QString &presetId, const QString &paramId, const QUrl &fileUrl) {
    const QString local = fileUrl.isLocalFile() ? fileUrl.toLocalFile() : fileUrl.toString();
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        for (int i = 0; i < list.size(); ++i) {
            QVariantMap m = list[i].toMap();
            if (m.value(QStringLiteral("id")).toString() == paramId) {
                m.insert(QStringLiteral("filePath"), local);
                list[i] = m;
                m_livePreset.insert(QStringLiteral("params"), list);
                emit paramsChanged(presetId);
                return;
            }
        }
        return;
    }
    const Preset *p = findPreset(presetId);
    if (!p) return;
    for (const ParamDef &d : p->params) {
        if (d.id != paramId || d.type != QLatin1String("file")) continue;
        if (local.isEmpty()) m_remixes[presetId].files.remove(paramId);
        else m_remixes[presetId].files.insert(paramId, local);
        saveRemixes();
        emit paramsChanged(presetId);
        return;
    }
}

void ShaderPresetManager::setParamValue(const QString &presetId, const QString &paramId, double value) {
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        for (const QVariant &v : list) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toString() == paramId) {
                const int slot = std::clamp(m.value(QStringLiteral("slot")).toInt(), 0, kMaxFloatSlots - 1);
                m_liveFloats[slot] = static_cast<float>(std::clamp(value, m.value(QStringLiteral("min")).toDouble(),
                                                                   m.value(QStringLiteral("max")).toDouble()));
                emit paramsChanged(presetId);
                return;
            }
        }
        return;
    }
    const Preset *p = findPreset(presetId);
    if (!p) return;
    for (const ParamDef &d : p->params) {
        if (d.id != paramId || d.type == QLatin1String("color")) continue;
        m_remixes[presetId].floats.insert(paramId, std::clamp(value, d.minVal, d.maxVal));
        saveRemixes();
        emit paramsChanged(presetId);
        return;
    }
}

void ShaderPresetManager::setParamXY(const QString &presetId, const QString &paramId, double x, double y) {
    const double cx = std::clamp(x, -1.0, 1.0);
    const double cy = std::clamp(y, -1.0, 1.0);
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        for (const QVariant &v : list) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toString() == paramId) {
                const int slot = std::clamp(m.value(QStringLiteral("slot")).toInt(), 0, kMaxFloatSlots - 2);
                m_liveFloats[slot] = static_cast<float>(cx);
                m_liveFloats[slot + 1] = static_cast<float>(cy);
                emit paramsChanged(presetId);
                return;
            }
        }
        return;
    }
    const Preset *p = findPreset(presetId);
    if (!p) return;
    for (const ParamDef &d : p->params) {
        if (d.id != paramId || d.type != QLatin1String("xy")) continue;
        m_remixes[presetId].floats.insert(paramId, cx);
        m_remixes[presetId].floats.insert(paramId + QStringLiteral("_y"), cy);
        saveRemixes();
        emit paramsChanged(presetId);
        return;
    }
}

void ShaderPresetManager::setColorValue(const QString &presetId, const QString &paramId, const QString &hex) {
    const QColor c(hex);
    if (!c.isValid()) return;
    const QString norm = c.name(QColor::HexRgb);
    if (presetId == QLatin1String("_live_preview") && m_liveActive) {
        const QVariantList list = m_livePreset.value(QStringLiteral("params")).toList();
        for (const QVariant &v : list) {
            const QVariantMap m = v.toMap();
            if (m.value(QStringLiteral("id")).toString() == paramId) {
                const int slot = std::clamp(m.value(QStringLiteral("slot")).toInt(), 0, kColorSlots - 1);
                m_liveColors[slot] = c;
                emit paramsChanged(presetId);
                return;
            }
        }
        return;
    }
    const Preset *p = findPreset(presetId);
    if (!p) return;
    for (const ParamDef &d : p->params) {
        if (d.id != paramId || d.type != QLatin1String("color")) continue;
        m_remixes[presetId].colors.insert(paramId, norm);
        saveRemixes();
        emit paramsChanged(presetId);
        return;
    }
}

void ShaderPresetManager::resetPresetParams(const QString &presetId) {
    if (m_remixes.remove(presetId) > 0) {
        saveRemixes();
        emit paramsChanged(presetId);
    }
}

QString ShaderPresetManager::importPresetFromUrl(const QUrl &url) {
    const QString localPath = url.isLocalFile() ? url.toLocalFile() : url.toString();
    const QFileInfo fi(localPath);
    if (!fi.exists()) return {};

    QString srcJson;
    QString srcQsb;
    QString srcFrag;
    QString desiredId;

    if (fi.isFile() && fi.suffix().compare(QStringLiteral("json"), Qt::CaseInsensitive) == 0) {
        srcJson = fi.absoluteFilePath();
        QFile f(srcJson);
        if (!f.open(QIODevice::ReadOnly)) return {};
        const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
        desiredId = sanitizeId(obj.value(QStringLiteral("id")).toString(fi.baseName()));
        srcQsb = QDir(fi.absolutePath()).filePath(obj.value(QStringLiteral("shader")).toString());
        const QString fragName = obj.value(QStringLiteral("source")).toString();
        if (!fragName.isEmpty()) srcFrag = QDir(fi.absolutePath()).filePath(fragName);
    } else if (fi.isFile() && fi.suffix().compare(QStringLiteral("qsb"), Qt::CaseInsensitive) == 0) {
        srcQsb = fi.absoluteFilePath();
        desiredId = sanitizeId(fi.baseName());
    } else if (fi.isDir()) {
        srcJson = QDir(localPath).filePath(QStringLiteral("preset.json"));
        if (!QFileInfo::exists(srcJson)) return {};
        QFile f(srcJson);
        if (!f.open(QIODevice::ReadOnly)) return {};
        const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
        desiredId = sanitizeId(obj.value(QStringLiteral("id")).toString(fi.fileName()));
        srcQsb = QDir(localPath).filePath(obj.value(QStringLiteral("shader")).toString());
        const QString fragName = obj.value(QStringLiteral("source")).toString();
        if (!fragName.isEmpty()) srcFrag = QDir(localPath).filePath(fragName);
    } else {
        return {};
    }

    if (srcQsb.isEmpty() || !QFileInfo::exists(srcQsb)) return {};
    if (desiredId.isEmpty()) desiredId = QStringLiteral("custom_shader");
    for (const Preset &existing : m_presets) {
        if (existing.builtin && existing.id == desiredId) {
            desiredId += QStringLiteral("_custom");
            break;
        }
    }

    const QString destDir = QDir(m_userDir).filePath(desiredId);
    QDir().mkpath(destDir);
    const QString qsbFileName = QFileInfo(srcQsb).fileName();
    const QString destQsb = QDir(destDir).filePath(qsbFileName);
    QFile::remove(destQsb);
    if (!QFile::copy(srcQsb, destQsb)) return {};

    if (!srcFrag.isEmpty() && QFileInfo::exists(srcFrag)) {
        const QString destFrag = QDir(destDir).filePath(QFileInfo(srcFrag).fileName());
        QFile::remove(destFrag);
        QFile::copy(srcFrag, destFrag);
    }

    // Copy bundled assets/ subdirectory when importing a preset folder or manifest.
    if (!srcJson.isEmpty()) {
        const QDir srcAssetsDir(QDir(QFileInfo(srcJson).absolutePath()).filePath(QStringLiteral("assets")));
        if (srcAssetsDir.exists()) {
            const QString destAssets = QDir(destDir).filePath(QStringLiteral("assets"));
            QDir().mkpath(destAssets);
            for (const QFileInfo &afi : srcAssetsDir.entryInfoList(QDir::Files)) {
                const QString dstFile = QDir(destAssets).filePath(afi.fileName());
                QFile::remove(dstFile);
                QFile::copy(afi.absoluteFilePath(), dstFile);
            }
        }
    }

    const QString destJson = QDir(destDir).filePath(QStringLiteral("preset.json"));
    if (!srcJson.isEmpty() && QFileInfo::exists(srcJson)) {
        QFile in(srcJson);
        if (in.open(QIODevice::ReadOnly)) {
            QJsonObject obj = QJsonDocument::fromJson(in.readAll()).object();
            obj.insert(QStringLiteral("id"), desiredId);
            obj.insert(QStringLiteral("shader"), qsbFileName);
            QFile out(destJson);
            if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                out.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
            }
        }
    } else {
        QJsonObject obj;
        obj.insert(QStringLiteral("version"), 2);
        obj.insert(QStringLiteral("id"), desiredId);
        obj.insert(QStringLiteral("name"), fi.baseName());
        obj.insert(QStringLiteral("author"), QStringLiteral("Imported"));
        obj.insert(QStringLiteral("description"), QStringLiteral("Custom .qsb shader preset"));
        obj.insert(QStringLiteral("icon"), QStringLiteral("sparkles"));
        obj.insert(QStringLiteral("shader"), qsbFileName);
        QJsonArray params;
        for (int i = 0; i < 4; ++i) {
            params.append(QJsonObject{
                { QStringLiteral("id"), QStringLiteral("p%1").arg(i) },
                { QStringLiteral("type"), QStringLiteral("float") },
                { QStringLiteral("label"), QStringLiteral("Knob %1").arg(i + 1) },
                { QStringLiteral("group"), QStringLiteral("Controls") },
                { QStringLiteral("slot"), i },
                { QStringLiteral("min"), 0.0 },
                { QStringLiteral("max"), 2.5 },
                { QStringLiteral("default"), 1.0 },
                { QStringLiteral("step"), 0.05 }
            });
        }
        obj.insert(QStringLiteral("params"), params);
        QFile out(destJson);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            out.write(QJsonDocument(obj).toJson(QJsonDocument::Indented));
        }
    }

    reload();
    return desiredId;
}

bool ShaderPresetManager::deletePreset(const QString &presetId) {
    for (const Preset &p : m_presets) {
        if (p.id == presetId && !p.builtin) {
            QDir(QDir(m_userDir).filePath(presetId)).removeRecursively();
            m_remixes.remove(presetId);
            saveRemixes();
            reload();
            return true;
        }
    }
    return false;
}

void ShaderPresetManager::openPresetsFolder() const {
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_userDir));
}

bool ShaderPresetManager::copyShaderSpec() const {
    QFile f(QStringLiteral(":/shaders/SHADER_SPEC.md"));
    if (!f.open(QIODevice::ReadOnly)) return false;
    if (QClipboard *cb = QGuiApplication::clipboard()) {
        cb->setText(QString::fromUtf8(f.readAll()));
        return true;
    }
    return false;
}

void ShaderPresetManager::applyLivePreview(const QString &qsbPath, const QString &jsonPath,
                                           const QString &name,
                                           const std::array<float, kMaxFloatSlots> &floatSlots,
                                           const std::array<QColor, kColorSlots> &colorSlots) {
    if (!QFileInfo::exists(qsbPath)) return;

    m_liveFloats = floatSlots;
    m_liveColors = colorSlots;

    QVariantList paramList;
    QVariantList assetList;
    QVariantMap modelCfgMap = modelConfigToMap(ModelConfig{});
    QString srcDir;
    QString desc = QStringLiteral("Live preview from Sonora Visualizer Studio");
    QString icon = QStringLiteral("sparkles");
    QString author = QStringLiteral("Studio Live");
    double lfoRate = 1.2;
    QString lfoShape = QStringLiteral("sine");
    double audioSens = 1.0;

    if (!jsonPath.isEmpty() && QFileInfo::exists(jsonPath)) {
        srcDir = QFileInfo(jsonPath).absolutePath();
        QFile f(jsonPath);
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject obj = QJsonDocument::fromJson(f.readAll()).object();
            desc = obj.value(QStringLiteral("description")).toString(desc);
            icon = obj.value(QStringLiteral("icon")).toString(icon);
            author = obj.value(QStringLiteral("author")).toString(author);
            modelCfgMap = modelConfigToMap(parseModelConfig(obj.value(QStringLiteral("modelConfig")).toObject()));
            for (const AssetDef &a : parseAssetsArray(obj.value(QStringLiteral("assets")).toArray())) {
                assetList.append(QVariantMap{
                    { QStringLiteral("id"), a.id },
                    { QStringLiteral("name"), a.name },
                    { QStringLiteral("file"), a.file },
                    { QStringLiteral("kind"), a.kind },
                    { QStringLiteral("slot"), a.slot },
                    { QStringLiteral("size"), a.size },
                    { QStringLiteral("exposed"), a.exposed }
                });
            }
            const QJsonObject mc = obj.value(QStringLiteral("modConfig")).toObject();
            if (!mc.isEmpty()) {
                lfoRate = mc.value(QStringLiteral("lfoRate")).toDouble(1.2);
                lfoShape = mc.value(QStringLiteral("lfoShape")).toString(QStringLiteral("sine"));
                audioSens = mc.value(QStringLiteral("audioSens")).toDouble(1.0);
            }
            const auto defs = parseParamsArray(obj.value(QStringLiteral("params")).toArray(),
                                               obj.value(QStringLiteral("version")).toInt(2));
            for (const ParamDef &d : defs) {
                const double val = (d.type == QLatin1String("color") || d.type == QLatin1String("file"))
                    ? 0.0
                    : static_cast<double>(m_liveFloats[d.slot]);
                const double valY = (d.type == QLatin1String("xy") && d.slot + 1 < kMaxFloatSlots)
                    ? static_cast<double>(m_liveFloats[d.slot + 1])
                    : 0.0;
                const QString col = (d.type == QLatin1String("color"))
                    ? m_liveColors[d.slot].name(QColor::HexRgb)
                    : d.defaultColor;
                paramList.append(QVariantMap{
                    { QStringLiteral("id"), d.id },
                    { QStringLiteral("type"), d.type },
                    { QStringLiteral("label"), d.label },
                    { QStringLiteral("group"), d.group },
                    { QStringLiteral("slot"), d.slot },
                    { QStringLiteral("exposed"), d.exposed },
                    { QStringLiteral("mod"), d.mod },
                    { QStringLiteral("modAmount"), d.modAmount },
                    { QStringLiteral("min"), d.minVal },
                    { QStringLiteral("max"), d.maxVal },
                    { QStringLiteral("defaultValue"), d.defaultVal },
                    { QStringLiteral("value"), val },
                    { QStringLiteral("valueY"), valY },
                    { QStringLiteral("step"), d.step },
                    { QStringLiteral("options"), d.options },
                    { QStringLiteral("defaultColor"), d.defaultColor },
                    { QStringLiteral("color"), col },
                    { QStringLiteral("fileKind"), d.fileKind },
                    { QStringLiteral("filePath"), d.defaultFile }
                });
            }
        }
    }

    m_livePreset = QVariantMap{
        { QStringLiteral("id"), QStringLiteral("_live_preview") },
        { QStringLiteral("name"), name },
        { QStringLiteral("author"), author },
        { QStringLiteral("description"), desc },
        { QStringLiteral("icon"), icon },
        { QStringLiteral("qsbUrl"), QUrl::fromLocalFile(qsbPath).toString() },
        { QStringLiteral("sourceDir"), srcDir },
        { QStringLiteral("builtin"), true },
        { QStringLiteral("live"), true },
        { QStringLiteral("lfoRate"), lfoRate },
        { QStringLiteral("lfoShape"), lfoShape },
        { QStringLiteral("audioSens"), audioSens },
        { QStringLiteral("modelConfig"), modelCfgMap },
        { QStringLiteral("assets"), assetList },
        { QStringLiteral("params"), paramList }
    };
    m_liveActive = true;
    emit livePreviewChanged();
    emit paramsChanged(QStringLiteral("_live_preview"));
}

void ShaderPresetManager::setLiveState(const std::array<float, kMaxFloatSlots> &floatSlots,
                                       const std::array<QColor, kColorSlots> &colorSlots) {
    m_liveFloats = floatSlots;
    m_liveColors = colorSlots;
    if (m_liveActive) emit paramsChanged(QStringLiteral("_live_preview"));
}

void ShaderPresetManager::clearLivePreview() {
    if (!m_liveActive) return;
    m_liveActive = false;
    m_livePreset.clear();
    emit livePreviewChanged();
}

void ShaderPresetManager::refreshPresets() {
    reload();
}

void ShaderPresetManager::stopLivePreview() {
    clearLivePreview();
}

bool ShaderPresetManager::launchEditor(const QString &presetId) const {
    const QString appDir = QCoreApplication::applicationDirPath();
#ifdef Q_OS_WIN
    const QString exe = QDir(appDir).filePath(QStringLiteral("sonora-viz-editor.exe"));
#else
    const QString exe = QDir(appDir).filePath(QStringLiteral("sonora-viz-editor"));
#endif
    if (!QFileInfo::exists(exe)) return false;
    QStringList args;
    if (!presetId.isEmpty() && presetId != QLatin1String("_live_preview")) {
        args << QStringLiteral("--preset") << presetId;
    }
    return QProcess::startDetached(exe, args, appDir);
}
