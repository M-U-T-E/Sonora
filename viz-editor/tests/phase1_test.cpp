#include "AudioPipeline.h"
#include "HistoryManager.h"
#include "LayoutManager.h"
#include "MaskPainter.h"
#include "ProjectModel.h"
#include "ZipArchive.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QTemporaryDir>
#include <cstdio>

namespace {
int g_failures = 0;

void check(bool cond, const char *label) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", label);
        ++g_failures;
    } else {
        std::printf("PASS: %s\n", label);
    }
}
} // namespace

int main(int argc, char *argv[]) {
    QCoreApplication app(argc, argv);

    QTemporaryDir tmp;
    check(tmp.isValid(), "QTemporaryDir valid");

    // 1. ProjectModel schemaVersion: 1 + vector mask + asset metadata + purge unused
    ProjectModel pm;
    pm.id = QStringLiteral("phase1_demo");
    pm.name = QStringLiteral("Phase 1 Demo");
    pm.author = QStringLiteral("Sonora");
    pm.camera.mode = QStringLiteral("3d");
    pm.camera.fov = 55.0;

    ProjectModel::Layer layer;
    layer.id = QStringLiteral("layer_0");
    layer.name = QStringLiteral("Main Shader");
    layer.type = QStringLiteral("shader");
    layer.blendMode = QStringLiteral("additive");
    layer.shaderRef = QStringLiteral("shaders/main.frag");
    layer.mask.type = QStringLiteral("vector");
    layer.mask.invert = true;
    layer.mask.feather = 0.25;
    layer.mask.assetRef = QStringLiteral("assets/masks/m1.png");
    ProjectModel::VectorMaskPath vmp;
    vmp.shape = QStringLiteral("polygon");
    vmp.closed = true;
    vmp.points = QJsonArray{
        QJsonObject{ { "x", 0.1 }, { "y", 0.2 } },
        QJsonObject{ { "x", 0.9 }, { "y", 0.2 } },
        QJsonObject{ { "x", 0.5 }, { "y", 0.9 } }
    };
    layer.mask.paths.push_back(vmp);
    pm.layers.push_back(layer);

    ProjectModel::AssetMeta aUsed;
    aUsed.id = QStringLiteral("tex0");
    aUsed.name = QStringLiteral("tex.png");
    aUsed.file = QStringLiteral("assets/tex.png");
    aUsed.kind = QStringLiteral("image");
    aUsed.slot = 0;
    aUsed.wrapMode = QStringLiteral("repeat");
    aUsed.filterMode = QStringLiteral("nearest");
    aUsed.mipmaps = true;
    pm.assets.push_back(aUsed);

    ProjectModel::AssetMeta aMask;
    aMask.id = QStringLiteral("mask0");
    aMask.name = QStringLiteral("m1.png");
    aMask.file = QStringLiteral("assets/masks/m1.png");
    aMask.kind = QStringLiteral("mask");
    pm.assets.push_back(aMask);

    ProjectModel::AssetMeta aUnused;
    aUnused.id = QStringLiteral("junk0");
    aUnused.name = QStringLiteral("unused.bin");
    aUnused.file = QStringLiteral("assets/unused.bin");
    aUnused.kind = QStringLiteral("data");
    pm.assets.push_back(aUnused);

    pm.recomputeAssetRefCounts();
    check(pm.assets[0].refCount == 1, "bound image asset refCount == 1");
    check(pm.assets[1].refCount == 1, "mask asset refCount == 1");
    check(pm.assets[2].refCount == 0, "unused asset refCount == 0");
    check(pm.unusedAssetCount() == 1, "unusedAssetCount == 1");

    const QString workDir = QDir(tmp.path()).filePath(QStringLiteral("work"));
    QDir().mkpath(QDir(workDir).filePath(QStringLiteral("assets/masks")));
    auto writeFile = [](const QString &path, const QByteArray &data) {
        QFile f(path);
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate)) f.write(data);
    };
    const QByteArray pngStub = QByteArray::fromBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNk+M9QDwADhgGAWjR9awAAAABJRU5ErkJggg==");
    writeFile(QDir(workDir).filePath(QStringLiteral("assets/tex.png")), pngStub);
    writeFile(QDir(workDir).filePath(QStringLiteral("assets/masks/m1.png")), pngStub);
    writeFile(QDir(workDir).filePath(QStringLiteral("assets/unused.bin")), QByteArray("unused-data-123"));
    writeFile(QDir(workDir).filePath(QStringLiteral("dummy.qsb")), QByteArray("QSB-FAKE-PAYLOAD"));

    const int purged = pm.purgeUnusedAssets(workDir);
    check(purged == 1, "purgeUnusedAssets removes 1 asset");
    check(!QFileInfo::exists(QDir(workDir).filePath(QStringLiteral("assets/unused.bin"))), "unused file deleted from disk");
    check(pm.assets.size() == 2, "2 referenced assets remain");

    // 2. Reject invalid schemaVersion
    ProjectModel bad;
    QString badErr;
    check(!bad.fromJsonBytes(QByteArray(R"({"schemaVersion":99})"), &badErr), "rejects unknown schemaVersion");

    // 3. .sonoraviz ZIP archive save & load round-trip
    const QString zipPath = QDir(tmp.path()).filePath(QStringLiteral("demo.sonoraviz"));
    const QString glslCode = QStringLiteral("#version 440\nvoid main() {}\n");
    QString err;
    check(pm.saveArchive(zipPath, workDir, glslCode, QDir(workDir).filePath(QStringLiteral("dummy.qsb")), pngStub, &err),
          "saveArchive creates .sonoraviz ZIP");

    // Inspect entries & verify zip-slip rejection
    ZipArchive rawZip;
    check(rawZip.readFromFile(zipPath, &err), "ZipArchive reads saved .sonoraviz");
    check(rawZip.contains(QStringLiteral("project.json")), "ZIP contains project.json");
    check(rawZip.contains(QStringLiteral("shaders/main.frag")), "ZIP contains shaders/main.frag");
    check(rawZip.contains(QStringLiteral("shaders/main.qsb")), "ZIP contains shaders/main.qsb");
    check(rawZip.contains(QStringLiteral("assets/tex.png")), "ZIP contains assets/tex.png");
    check(rawZip.contains(QStringLiteral("assets/masks/m1.png")), "ZIP contains assets/masks/m1.png");
    check(rawZip.contains(QStringLiteral("thumbnail.png")), "ZIP contains thumbnail.png");
    check(!ZipArchive::isSafeEntryPath(ZipArchive::normalizeEntryPath(QStringLiteral("../evil.txt"))),
          "Zip-slip relative path rejected");
    check(!ZipArchive::isSafeEntryPath(QStringLiteral("C:/Windows/evil.dll")),
          "Zip-slip drive path rejected");

    const QString restoreDir = QDir(tmp.path()).filePath(QStringLiteral("restore"));
    ProjectModel loaded;
    QString loadedGlsl, loadedQsb;
    QByteArray loadedThumb;
    check(loaded.loadArchive(zipPath, restoreDir, &loadedGlsl, &loadedQsb, &loadedThumb, &err),
          "loadArchive extracts .sonoraviz");
    check(loaded.name == QStringLiteral("Phase 1 Demo"), "project name round-tripped");
    check(loaded.camera.mode == QStringLiteral("3d") && qFuzzyCompare(loaded.camera.fov, 55.0), "camera round-tripped");
    check(loaded.layers.size() == 1 && loaded.layers[0].mask.invert && loaded.layers[0].mask.paths.size() == 1,
          "layer + vector mask round-tripped");
    check(loaded.assets.size() == 2 && loaded.assets[0].wrapMode == QStringLiteral("repeat")
          && loaded.assets[0].filterMode == QStringLiteral("nearest") && loaded.assets[0].mipmaps,
          "asset metadata (wrap/filter/mipmaps) round-tripped");
    check(loadedGlsl == glslCode, "shader code round-tripped");
    check(QFileInfo::exists(loadedQsb), "compiled .qsb extracted");
    check(loadedThumb == pngStub, "thumbnail.png round-tripped");

    // Print zip path option if caller wants external verification
    if (qEnvironmentVariableIsSet("PHASE1_KEEP_ZIP")) {
        const QString out = qEnvironmentVariable("PHASE1_KEEP_ZIP");
        QFile::remove(out);
        QFile::copy(zipPath, out);
    }

    // 4. HistoryManager Undo/Redo, Gesture Coalescing, Dirty Baseline & Recovery
    const QString autosaveDir = QDir(tmp.path()).filePath(QStringLiteral("autosave"));
    HistoryManager hist(autosaveDir);
    hist.reset(QByteArray(R"({"v":0})"));
    check(!hist.isDirty() && !hist.canUndo() && !hist.canRedo(), "fresh history is clean");

    hist.pushSnapshot(QStringLiteral("Step 1"), QByteArray(R"({"v":1})"));
    check(hist.isDirty() && hist.canUndo() && hist.undoCount() == 1, "discrete edit sets dirty & pushes undo");

    // 25 continuous slider updates coalesced into ONE undo step!
    hist.beginGesture(QStringLiteral("Drag Slider"), hist.currentSnapshot());
    for (int i = 2; i <= 26; ++i) {
        hist.updateGesture(QStringLiteral("{\"v\":%1}").arg(i).toUtf8());
    }
    hist.endGesture(QByteArray(R"({"v":26})"));
    check(hist.undoCount() == 2, "25 continuous slider updates coalesced into 1 Undo step");
    check(hist.undoLabel() == QStringLiteral("Drag Slider"), "coalesced undo label preserved");

    const QByteArray afterUndo1 = hist.undo();
    check(afterUndo1 == QByteArray(R"({"v":1})"), "single Undo reverses entire drag");
    check(hist.canRedo() && hist.redoLabel() == QStringLiteral("Drag Slider"), "Redo ready after Undo");

    const QByteArray afterRedo1 = hist.redo();
    check(afterRedo1 == QByteArray(R"({"v":26})"), "Redo reapplies entire drag");

    hist.undo();
    hist.undo();
    check(!hist.isDirty(), "Undoing back to saved baseline clears isDirty");

    hist.redo();
    hist.pushSnapshot(QStringLiteral("Branch"), QByteArray(R"({"v":99})"));
    check(!hist.canRedo(), "new edit clears redo branch");

    hist.writeRecoveryNow();
    check(hist.hasRecoverySnapshot(), "autosave writes recovery snapshot");
    check(hist.loadRecoverySnapshot() == QByteArray(R"({"v":99})"), "recovery snapshot content exact");
    hist.endCleanSession();
    check(!hist.hasRecoverySnapshot(), "endCleanSession removes recovery snapshot");

    // 5. LayoutManager JSON round-trip, workspace presets & Reset Layout
    LayoutManager lm;
    lm.applyPreset(QStringLiteral("Shader Coding"));
    check(lm.activePreset() == QStringLiteral("Shader Coding") && lm.bottomOpen() && lm.bottomTab() == 0 && !lm.showLayers(),
          "Shader Coding preset applied");
    lm.setRightWidth(420);
    lm.setCleanOutput(true);
    const QString savedLayout = lm.toJson();

    LayoutManager lm2;
    check(lm2.fromJson(savedLayout), "LayoutManager fromJson succeeds");
    check(lm2.rightWidth() == 420 && lm2.cleanOutput() && lm2.bottomOpen(), "LayoutManager state round-tripped");

    lm2.applyPreset(QStringLiteral("Dual-Monitor"));
    check(lm2.detachedViewport() && lm2.bottomTab() == 1, "Dual-Monitor preset detaches viewport");

    lm2.resetLayout();
    check(lm2.activePreset() == QStringLiteral("Standard") && !lm2.detachedViewport() && lm2.showLayers() && lm2.showEffects() && lm2.showInspector(),
          "resetLayout restores Standard 6-zone layout");

    // 6. AudioPipeline (4-stage AGC, nonlinear scaling, asymmetric attack > decay)
    AudioPipeline ap;
    std::array<float, AudioPipeline::kBandCount> loud {};
    loud.fill(0.9f);
    ap.processFrame(0.05, loud, 0.9, 0.9, 0.8, 0.7);
    const double afterAttack = ap.bass();
    check(afterAttack > 0.35, "AudioPipeline fast attack responds rapidly");

    std::array<float, AudioPipeline::kBandCount> silent {};
    ap.processFrame(0.05, silent, 0.0, 0.0, 0.0, 0.0);
    const double afterShortDecay = ap.bass();
    check(afterShortDecay > afterAttack * 0.6 && afterShortDecay < afterAttack,
          "AudioPipeline smooth decay drops slower than attack");

    ap.processFrame(0.05, silent, 0.0, 0.0, 0.0, 0.0, true, 1.2);
    check(ap.volume() > 0.01, "AudioPipeline keeps subtle idle animation alive");

    // 7. MaskPainter (Brush, Eraser, Vector Circle, Save PNG to assets/masks/)
    MaskPainter mp;
    mp.clearMask(0);
    check(mp.pixelValueAt(256, 256) == 0, "clearMask(0) blacks out mask");
    mp.setEraserMode(false);
    mp.setBrushOpacity(1.0);
    mp.setBrushHardness(0.9);
    mp.paintAt(0.5, 0.5);
    check(mp.pixelValueAt(256, 256) > 220, "brush paintAt fills mask center");
    mp.setEraserMode(true);
    mp.paintAt(0.5, 0.5);
    check(mp.pixelValueAt(256, 256) < 40, "eraser paintAt clears mask center");
    mp.applyVectorShape(QStringLiteral("circle"));
    check(mp.pixelValueAt(256, 256) == 255 && mp.pixelValueAt(4, 4) == 0, "vector circle mask renders crisp center & corner");
    const QString maskOut = QDir(tmp.path()).filePath(QStringLiteral("assets/masks/test_mask.png"));
    check(mp.saveMaskPng(maskOut) && QFileInfo::exists(maskOut), "MaskPainter saves PNG to assets/masks/");

    return g_failures == 0 ? 0 : 1;
}
