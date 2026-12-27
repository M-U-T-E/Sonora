#include "ProjectModel.h"
#include "ZipArchive.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QJsonDocument>
#include <algorithm>

namespace {
QString isoNowUtc() {
    return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
}

QJsonObject maskToJson(const ProjectModel::LayerMask &m) {
    QJsonArray pathArr;
    for (const auto &p : m.paths) {
        pathArr.append(QJsonObject{
            { QStringLiteral("shape"), p.shape },
            { QStringLiteral("closed"), p.closed },
            { QStringLiteral("points"), p.points }
        });
    }
    return QJsonObject{
        { QStringLiteral("type"), m.type },
        { QStringLiteral("invert"), m.invert },
        { QStringLiteral("feather"), m.feather },
        { QStringLiteral("expansion"), m.expansion },
        { QStringLiteral("assetRef"), m.assetRef },
        { QStringLiteral("paths"), pathArr }
    };
}

ProjectModel::LayerMask maskFromJson(const QJsonObject &obj) {
    ProjectModel::LayerMask m;
    if (obj.isEmpty()) return m;
    m.type = obj.value(QStringLiteral("type")).toString(QStringLiteral("none")).toLower();
    m.invert = obj.value(QStringLiteral("invert")).toBool(false);
    m.feather = std::clamp(obj.value(QStringLiteral("feather")).toDouble(0.08), 0.0, 1.0);
    m.expansion = std::clamp(obj.value(QStringLiteral("expansion")).toDouble(0.0), -1.0, 1.0);
    m.assetRef = obj.value(QStringLiteral("assetRef")).toString();
    for (const QJsonValue &pv : obj.value(QStringLiteral("paths")).toArray()) {
        const QJsonObject po = pv.toObject();
        ProjectModel::VectorMaskPath vp;
        vp.shape = po.value(QStringLiteral("shape")).toString(QStringLiteral("circle")).toLower();
        vp.closed = po.value(QStringLiteral("closed")).toBool(true);
        vp.points = po.value(QStringLiteral("points")).toArray();
        m.paths.push_back(std::move(vp));
    }
    return m;
}
} // namespace

void ProjectModel::recomputeAssetRefCounts() {
    QHash<QString, int> counts;
    auto bump = [&counts](const QString &ref) {
        const QString norm = ZipArchive::normalizeEntryPath(ref);
        if (!norm.isEmpty()) counts[norm] += 1;
    };

    for (const Layer &l : layers) {
        bump(l.assetRef);
        bump(l.shaderRef);
        bump(l.mask.assetRef);
    }
    for (const Param &p : params) {
        if (p.type == QLatin1String("file")) bump(p.filePath);
    }
    for (AssetMeta &a : assets) {
        int c = counts.value(ZipArchive::normalizeEntryPath(a.file), 0);
        // Active texture/model slots count as active references even before a dedicated layer references them.
        if (a.kind == QLatin1String("image") && a.slot >= 0) ++c;
        if (a.kind == QLatin1String("model") && a.slot == 0) ++c;
        a.refCount = c;
    }
}

int ProjectModel::unusedAssetCount() const {
    int unused = 0;
    for (const AssetMeta &a : assets) {
        if (a.refCount <= 0) ++unused;
    }
    return unused;
}

int ProjectModel::purgeUnusedAssets(const QString &workingDir) {
    recomputeAssetRefCounts();
    int removed = 0;
    for (int i = assets.size() - 1; i >= 0; --i) {
        if (assets[i].refCount > 0) continue;
        if (!workingDir.isEmpty()) {
            const QString full = QDir(workingDir).filePath(assets[i].file);
            QFile::remove(full);
        }
        assets.removeAt(i);
        ++removed;
    }
    return removed;
}

QJsonObject ProjectModel::toJson() const {
    QJsonObject obj;
    obj.insert(QStringLiteral("schemaVersion"), kSchemaVersion);
    obj.insert(QStringLiteral("id"), id);
    obj.insert(QStringLiteral("name"), name);
    obj.insert(QStringLiteral("author"), author);
    obj.insert(QStringLiteral("description"), description);
    obj.insert(QStringLiteral("createdAt"), createdAt.isEmpty() ? isoNowUtc() : createdAt);
    obj.insert(QStringLiteral("updatedAt"), isoNowUtc());
    obj.insert(QStringLiteral("baseScene"), baseScene);
    obj.insert(QStringLiteral("useCustomCode"), useCustomCode);
    obj.insert(QStringLiteral("glslFile"), glslFile);
    obj.insert(QStringLiteral("qsbFile"), qsbFile);

    obj.insert(QStringLiteral("modConfig"), QJsonObject{
        { QStringLiteral("lfoRate"), modConfig.lfoRate },
        { QStringLiteral("lfoShape"), modConfig.lfoShape },
        { QStringLiteral("audioSens"), modConfig.audioSens }
    });

    obj.insert(QStringLiteral("camera"), QJsonObject{
        { QStringLiteral("mode"), camera.mode },
        { QStringLiteral("rig"), camera.rig },
        { QStringLiteral("orbit"), camera.orbit },
        { QStringLiteral("fov"), camera.fov },
        { QStringLiteral("scale"), camera.scale },
        { QStringLiteral("spinSpeed"), camera.spinSpeed },
        { QStringLiteral("audioPulse"), camera.audioPulse },
        { QStringLiteral("posX"), camera.posX },
        { QStringLiteral("posY"), camera.posY },
        { QStringLiteral("tiltX"), camera.tiltX },
        { QStringLiteral("opacity"), camera.opacity },
        { QStringLiteral("renderMode"), camera.renderMode },
        { QStringLiteral("primaryColor"), camera.primaryColor },
        { QStringLiteral("secondaryColor"), camera.secondaryColor }
    });

    QJsonArray layerArr;
    for (const Layer &l : layers) {
        layerArr.append(QJsonObject{
            { QStringLiteral("id"), l.id },
            { QStringLiteral("name"), l.name },
            { QStringLiteral("type"), l.type },
            { QStringLiteral("visible"), l.visible },
            { QStringLiteral("opacity"), l.opacity },
            { QStringLiteral("blendMode"), l.blendMode },
            { QStringLiteral("shaderRef"), l.shaderRef },
            { QStringLiteral("assetRef"), l.assetRef },
            { QStringLiteral("mask"), maskToJson(l.mask) },
            { QStringLiteral("properties"), l.properties }
        });
    }
    obj.insert(QStringLiteral("layers"), layerArr);

    QJsonArray paramArr;
    for (const Param &p : params) {
        QJsonObject po{
            { QStringLiteral("id"), p.id },
            { QStringLiteral("type"), p.type },
            { QStringLiteral("label"), p.label },
            { QStringLiteral("group"), p.group },
            { QStringLiteral("slot"), p.slot },
            { QStringLiteral("exposed"), p.exposed }
        };
        if (p.type == QLatin1String("color")) {
            po.insert(QStringLiteral("defaultColor"), p.defaultColor);
            po.insert(QStringLiteral("color"), p.color);
        } else if (p.type == QLatin1String("file")) {
            po.insert(QStringLiteral("fileKind"), p.fileKind);
            po.insert(QStringLiteral("filePath"), p.filePath);
        } else if (p.type == QLatin1String("choice")) {
            po.insert(QStringLiteral("options"), QJsonArray::fromStringList(p.options));
            po.insert(QStringLiteral("default"), p.defaultVal);
            po.insert(QStringLiteral("value"), p.value);
        } else if (p.type == QLatin1String("xy")) {
            po.insert(QStringLiteral("default"), p.defaultVal);
            po.insert(QStringLiteral("value"), p.value);
            po.insert(QStringLiteral("valueY"), p.valueY);
        } else {
            po.insert(QStringLiteral("min"), p.minVal);
            po.insert(QStringLiteral("max"), p.maxVal);
            po.insert(QStringLiteral("default"), p.defaultVal);
            po.insert(QStringLiteral("value"), p.value);
            po.insert(QStringLiteral("step"), p.step);
        }
        paramArr.append(po);
    }
    obj.insert(QStringLiteral("params"), paramArr);

    QJsonArray bindArr;
    for (const AudioBinding &b : audioBindings) {
        if (b.source.isEmpty() || b.source == QLatin1String("none")) continue;
        bindArr.append(QJsonObject{
            { QStringLiteral("paramId"), b.paramId },
            { QStringLiteral("source"), b.source },
            { QStringLiteral("amount"), b.amount },
            { QStringLiteral("threshold"), b.threshold },
            { QStringLiteral("smoothing"), b.smoothing }
        });
    }
    obj.insert(QStringLiteral("audioBindings"), bindArr);

    QJsonArray fxArr;
    for (const PostFxNode &fx : postFx) {
        fxArr.append(QJsonObject{
            { QStringLiteral("id"), fx.id },
            { QStringLiteral("type"), fx.type },
            { QStringLiteral("enabled"), fx.enabled },
            { QStringLiteral("params"), fx.params }
        });
    }
    obj.insert(QStringLiteral("postFx"), fxArr);

    QJsonArray assetArr;
    for (const AssetMeta &a : assets) {
        assetArr.append(QJsonObject{
            { QStringLiteral("id"), a.id },
            { QStringLiteral("name"), a.name },
            { QStringLiteral("file"), a.file },
            { QStringLiteral("kind"), a.kind },
            { QStringLiteral("slot"), a.slot },
            { QStringLiteral("size"), a.size },
            { QStringLiteral("exposed"), a.exposed },
            { QStringLiteral("wrapMode"), a.wrapMode },
            { QStringLiteral("filterMode"), a.filterMode },
            { QStringLiteral("mipmaps"), a.mipmaps },
            { QStringLiteral("refCount"), a.refCount }
        });
    }
    obj.insert(QStringLiteral("assets"), assetArr);
    return obj;
}

QByteArray ProjectModel::toCompactJson() const {
    return QJsonDocument(toJson()).toJson(QJsonDocument::Compact);
}

bool ProjectModel::fromJson(const QJsonObject &obj, QString *errorOut) {
    const int ver = obj.value(QStringLiteral("schemaVersion")).toInt(0);
    if (ver != kSchemaVersion) {
        if (errorOut) {
            *errorOut = QStringLiteral("Unsupported project schemaVersion: %1 (expected %2)")
                            .arg(ver).arg(kSchemaVersion);
        }
        return false;
    }

    id = obj.value(QStringLiteral("id")).toString(QStringLiteral("untitled"));
    name = obj.value(QStringLiteral("name")).toString(QStringLiteral("Untitled"));
    author = obj.value(QStringLiteral("author")).toString(QStringLiteral("You"));
    description = obj.value(QStringLiteral("description")).toString();
    createdAt = obj.value(QStringLiteral("createdAt")).toString();
    updatedAt = obj.value(QStringLiteral("updatedAt")).toString();
    baseScene = std::clamp(obj.value(QStringLiteral("baseScene")).toInt(0), 0, 5);
    useCustomCode = obj.value(QStringLiteral("useCustomCode")).toBool(false);
    glslFile = obj.value(QStringLiteral("glslFile")).toString(QStringLiteral("shaders/main.frag"));
    qsbFile = obj.value(QStringLiteral("qsbFile")).toString(QStringLiteral("shaders/main.qsb"));

    const QJsonObject mc = obj.value(QStringLiteral("modConfig")).toObject();
    modConfig.lfoRate = std::clamp(mc.value(QStringLiteral("lfoRate")).toDouble(1.2), 0.05, 8.0);
    modConfig.lfoShape = mc.value(QStringLiteral("lfoShape")).toString(QStringLiteral("sine"));
    modConfig.audioSens = std::clamp(mc.value(QStringLiteral("audioSens")).toDouble(1.0), 0.1, 3.0);

    const QJsonObject cam = obj.value(QStringLiteral("camera")).toObject();
    camera.mode = cam.value(QStringLiteral("mode")).toString(QStringLiteral("2d")).toLower();
    camera.rig = cam.value(QStringLiteral("rig")).toString(QStringLiteral("static")).toLower();
    camera.orbit = cam.value(QStringLiteral("orbit")).toBool(false);
    camera.fov = std::clamp(cam.value(QStringLiteral("fov")).toDouble(45.0), 15.0, 120.0);
    camera.scale = std::clamp(cam.value(QStringLiteral("scale")).toDouble(1.0), 0.1, 4.0);
    camera.spinSpeed = std::clamp(cam.value(QStringLiteral("spinSpeed")).toDouble(0.55), -4.0, 4.0);
    camera.audioPulse = std::clamp(cam.value(QStringLiteral("audioPulse")).toDouble(0.35), 0.0, 2.0);
    camera.posX = std::clamp(cam.value(QStringLiteral("posX")).toDouble(0.0), -1.0, 1.0);
    camera.posY = std::clamp(cam.value(QStringLiteral("posY")).toDouble(0.0), -1.0, 1.0);
    camera.tiltX = std::clamp(cam.value(QStringLiteral("tiltX")).toDouble(0.25), -1.5, 1.5);
    camera.opacity = std::clamp(cam.value(QStringLiteral("opacity")).toDouble(0.92), 0.05, 1.0);
    camera.renderMode = cam.value(QStringLiteral("renderMode")).toString(QStringLiteral("hologram")).toLower();
    camera.primaryColor = cam.value(QStringLiteral("primaryColor")).toString(QStringLiteral("#00F0FF"));
    camera.secondaryColor = cam.value(QStringLiteral("secondaryColor")).toString(QStringLiteral("#FF2A85"));

    layers.clear();
    for (const QJsonValue &lv : obj.value(QStringLiteral("layers")).toArray()) {
        const QJsonObject lo = lv.toObject();
        Layer l;
        l.id = lo.value(QStringLiteral("id")).toString();
        l.name = lo.value(QStringLiteral("name")).toString(QStringLiteral("Layer"));
        l.type = lo.value(QStringLiteral("type")).toString(QStringLiteral("shader")).toLower();
        l.visible = lo.value(QStringLiteral("visible")).toBool(true);
        l.opacity = std::clamp(lo.value(QStringLiteral("opacity")).toDouble(1.0), 0.0, 1.0);
        l.blendMode = lo.value(QStringLiteral("blendMode")).toString(QStringLiteral("normal")).toLower();
        l.shaderRef = lo.value(QStringLiteral("shaderRef")).toString();
        l.assetRef = lo.value(QStringLiteral("assetRef")).toString();
        l.mask = maskFromJson(lo.value(QStringLiteral("mask")).toObject());
        l.properties = lo.value(QStringLiteral("properties")).toObject();
        layers.push_back(std::move(l));
    }

    params.clear();
    for (const QJsonValue &pv : obj.value(QStringLiteral("params")).toArray()) {
        const QJsonObject po = pv.toObject();
        Param p;
        p.id = po.value(QStringLiteral("id")).toString();
        p.type = po.value(QStringLiteral("type")).toString(QStringLiteral("float")).toLower();
        p.label = po.value(QStringLiteral("label")).toString(p.id);
        p.group = po.value(QStringLiteral("group")).toString(QStringLiteral("Controls"));
        p.slot = po.value(QStringLiteral("slot")).toInt(0);
        p.exposed = po.value(QStringLiteral("exposed")).toBool(false);
        p.minVal = po.value(QStringLiteral("min")).toDouble(0.0);
        p.maxVal = po.value(QStringLiteral("max")).toDouble(2.0);
        p.defaultVal = po.value(QStringLiteral("default")).toDouble(1.0);
        p.value = po.contains(QStringLiteral("value")) ? po.value(QStringLiteral("value")).toDouble(p.defaultVal) : p.defaultVal;
        p.valueY = po.value(QStringLiteral("valueY")).toDouble(0.0);
        p.step = std::max(0.001, po.value(QStringLiteral("step")).toDouble(0.05));
        for (const QJsonValue &ov : po.value(QStringLiteral("options")).toArray()) p.options.append(ov.toString());
        p.defaultColor = po.value(QStringLiteral("defaultColor")).toString(QStringLiteral("#8B5CF6"));
        p.color = po.value(QStringLiteral("color")).toString(p.defaultColor);
        p.fileKind = po.value(QStringLiteral("fileKind")).toString(QStringLiteral("any")).toLower();
        p.filePath = po.value(QStringLiteral("filePath")).toString();
        params.push_back(std::move(p));
    }

    audioBindings.clear();
    for (const QJsonValue &bv : obj.value(QStringLiteral("audioBindings")).toArray()) {
        const QJsonObject bo = bv.toObject();
        AudioBinding b;
        b.paramId = bo.value(QStringLiteral("paramId")).toString();
        b.source = bo.value(QStringLiteral("source")).toString(QStringLiteral("none")).toLower();
        b.amount = std::clamp(bo.value(QStringLiteral("amount")).toDouble(0.5), 0.0, 2.0);
        b.threshold = std::clamp(bo.value(QStringLiteral("threshold")).toDouble(0.0), 0.0, 1.0);
        b.smoothing = std::clamp(bo.value(QStringLiteral("smoothing")).toDouble(0.25), 0.0, 1.0);
        if (!b.paramId.isEmpty() && b.source != QLatin1String("none")) audioBindings.push_back(std::move(b));
    }

    postFx.clear();
    for (const QJsonValue &fv : obj.value(QStringLiteral("postFx")).toArray()) {
        const QJsonObject fo = fv.toObject();
        PostFxNode fx;
        fx.id = fo.value(QStringLiteral("id")).toString();
        fx.type = fo.value(QStringLiteral("type")).toString();
        fx.enabled = fo.value(QStringLiteral("enabled")).toBool(false);
        fx.params = fo.value(QStringLiteral("params")).toObject();
        postFx.push_back(std::move(fx));
    }

    assets.clear();
    for (const QJsonValue &av : obj.value(QStringLiteral("assets")).toArray()) {
        const QJsonObject ao = av.toObject();
        AssetMeta a;
        a.id = ao.value(QStringLiteral("id")).toString();
        a.name = ao.value(QStringLiteral("name")).toString();
        a.file = ZipArchive::normalizeEntryPath(ao.value(QStringLiteral("file")).toString());
        a.kind = ao.value(QStringLiteral("kind")).toString(QStringLiteral("data")).toLower();
        a.slot = ao.value(QStringLiteral("slot")).toInt(-1);
        a.size = ao.value(QStringLiteral("size")).toVariant().toLongLong();
        a.exposed = ao.value(QStringLiteral("exposed")).toBool(false);
        a.wrapMode = ao.value(QStringLiteral("wrapMode")).toString(QStringLiteral("clamp")).toLower();
        a.filterMode = ao.value(QStringLiteral("filterMode")).toString(QStringLiteral("linear")).toLower();
        a.mipmaps = ao.value(QStringLiteral("mipmaps")).toBool(false);
        if (!a.file.isEmpty()) assets.push_back(std::move(a));
    }

    recomputeAssetRefCounts();
    return true;
}

bool ProjectModel::fromJsonBytes(const QByteArray &bytes, QString *errorOut) {
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(bytes, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        if (errorOut) *errorOut = QStringLiteral("Invalid project JSON: %1").arg(err.errorString());
        return false;
    }
    return fromJson(doc.object(), errorOut);
}

bool ProjectModel::saveArchive(const QString &zipPath, const QString &workingDir,
                               const QString &glslCode, const QString &compiledQsbPath,
                               const QByteArray &thumbnailPng, QString *errorOut) const {
    ZipArchive zip;

    ProjectModel copy = *this;
    copy.recomputeAssetRefCounts();
    zip.setFile(QStringLiteral("project.json"),
                QJsonDocument(copy.toJson()).toJson(QJsonDocument::Indented));

    zip.setFile(copy.glslFile.isEmpty() ? QStringLiteral("shaders/main.frag") : copy.glslFile,
                glslCode.toUtf8());

    if (!compiledQsbPath.isEmpty() && QFileInfo::exists(compiledQsbPath)) {
        QFile qsb(compiledQsbPath);
        if (qsb.open(QIODevice::ReadOnly)) {
            zip.setFile(copy.qsbFile.isEmpty() ? QStringLiteral("shaders/main.qsb") : copy.qsbFile,
                        qsb.readAll());
        }
    }

    for (const AssetMeta &a : copy.assets) {
        const QString full = QDir(workingDir).filePath(a.file);
        QFile af(full);
        if (af.exists() && af.open(QIODevice::ReadOnly)) {
            zip.setFile(a.file, af.readAll());
        }
    }

    // Include any painted mask PNGs living in assets/masks/ referenced by layers.
    for (const Layer &l : copy.layers) {
        if (!l.mask.assetRef.isEmpty() && !zip.contains(l.mask.assetRef)) {
            const QString full = QDir(workingDir).filePath(l.mask.assetRef);
            QFile mf(full);
            if (mf.exists() && mf.open(QIODevice::ReadOnly)) {
                zip.setFile(l.mask.assetRef, mf.readAll());
            }
        }
    }

    if (!thumbnailPng.isEmpty()) {
        zip.setFile(QStringLiteral("thumbnail.png"), thumbnailPng);
    }

    return zip.writeToFile(zipPath, errorOut);
}

bool ProjectModel::loadArchive(const QString &zipPath, const QString &workingDir,
                               QString *glslOut, QString *qsbExtractedPathOut,
                               QByteArray *thumbnailOut, QString *errorOut) {
    ZipArchive zip;
    if (!zip.readFromFile(zipPath, errorOut)) return false;
    if (!zip.contains(QStringLiteral("project.json"))) {
        if (errorOut) *errorOut = QStringLiteral("Archive is missing project.json");
        return false;
    }
    if (!fromJsonBytes(zip.readFile(QStringLiteral("project.json")), errorOut)) return false;

    if (!workingDir.isEmpty()) {
        QDir(QDir(workingDir).filePath(QStringLiteral("assets"))).removeRecursively();
        QDir().mkpath(QDir(workingDir).filePath(QStringLiteral("assets/masks")));

        for (const QString &entry : zip.listEntries()) {
            if (entry.startsWith(QLatin1String("assets/"))
                || entry.startsWith(QLatin1String("shaders/"))) {
                const QString dst = QDir(workingDir).filePath(entry);
                QDir().mkpath(QFileInfo(dst).absolutePath());
                QFile out(dst);
                if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
                    out.write(zip.readFile(entry));
                }
            }
        }
    }

    if (glslOut) {
        const QString gf = glslFile.isEmpty() ? QStringLiteral("shaders/main.frag") : glslFile;
        *glslOut = QString::fromUtf8(zip.readFile(gf));
    }
    if (qsbExtractedPathOut && !workingDir.isEmpty()) {
        const QString qf = qsbFile.isEmpty() ? QStringLiteral("shaders/main.qsb") : qsbFile;
        const QString full = QDir(workingDir).filePath(qf);
        *qsbExtractedPathOut = QFileInfo::exists(full) ? full : QString();
    }
    if (thumbnailOut) {
        *thumbnailOut = zip.readFile(QStringLiteral("thumbnail.png"));
    }
    return true;
}
