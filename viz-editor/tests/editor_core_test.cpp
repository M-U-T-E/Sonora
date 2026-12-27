#include "AudioPipeline.h"
#include "LiveBridge.h"
#include "MaskPainter.h"
#include "Mesh3DData.h"
#include "ShaderBuilder.h"
#include "ShaderCatalog.h"
#include "dialogs/TemplatePickerDialog.h"
#include "panels/EffectsLibraryPanel.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QPushButton>
#include <QTemporaryDir>
#include <cmath>
#include <cstdio>

namespace {
int g_pass = 0;
int g_fail = 0;

void check(bool cond, const char *name) {
    if (cond) {
        ++g_pass;
        std::printf("PASS: %s\n", name);
    } else {
        ++g_fail;
        std::printf("FAIL: %s\n", name);
    }
}
} // namespace

int main(int argc, char *argv[]) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QApplication app(argc, argv);
    app.setOrganizationName(QStringLiteral("SonoraTest"));
    app.setApplicationName(QStringLiteral("SonoraVizEditorCoreTest"));

    LiveBridge bridge;
    MaskPainter mask;
    ShaderBuilder builder(&bridge);
    builder.setMaskPainter(&mask);
    builder.setAutoCompile(false);

    // 1. Registry & template completeness
    const QString hdr = QStringLiteral("#version 440\nlayout(location=0) out vec4 fragColor;\n");
    const auto &tpls = ShaderCatalog::templates();
    check(tpls.size() == 8, "ShaderCatalog exposes exactly 8 templates");
    for (const auto &t : tpls) {
        const QString glsl = ShaderCatalog::buildGlslForId(hdr, t.id);
        check(!glsl.isEmpty() && glsl.contains(QLatin1String("void main()")),
              qPrintable(QStringLiteral("Template GLSL valid: %1").arg(t.id)));
        check(!t.tag.isEmpty() && !t.c1.isEmpty() && !t.c2.isEmpty(),
              qPrintable(QStringLiteral("Template metadata tag/colors set: %1").arg(t.id)));
    }
    const QString terrainGlsl = ShaderCatalog::buildGlslForId(hdr, QStringLiteral("gen_terrain"));
    const QString tunnelGlsl = ShaderCatalog::buildGlslForId(hdr, QStringLiteral("gen_tunnel"));
    const QString fallbackGlsl = ShaderCatalog::buildGlslForId(hdr, QStringLiteral("shader_playground"));
    check(terrainGlsl.contains(QLatin1String("terrainH")) && terrainGlsl != fallbackGlsl,
          "gen_terrain uses real heightfield raymarch, not fallback");
    check(tunnelGlsl.contains(QLatin1String("0.55 / r")) && tunnelGlsl != fallbackGlsl,
          "gen_tunnel uses real warp tunnel shader, not fallback");

    for (const auto &fx : ShaderCatalog::effects()) {
        if (fx.kind == QLatin1String("generator")) {
            const QString g = ShaderCatalog::buildGlslForId(hdr, fx.id);
            check(!g.isEmpty() && g != fallbackGlsl,
                  qPrintable(QStringLiteral("Generator %1 has dedicated GLSL").arg(fx.id)));
        } else if (fx.kind == QLatin1String("postfx") || fx.kind == QLatin1String("embers")) {
            check(fx.postFxOverlayMode >= 0 || !fx.recipeParamId.isEmpty(),
                  qPrintable(QStringLiteral("PostFX %1 has real overlay or recipe param").arg(fx.id)));
        }
    }

    // 2. setGlslCode flips useCustomCode & coalesces typing burst into 1 Undo step
    builder.newProject(false);
    check(!builder.useCustomCode(), "Fresh project starts in recipe mode (useCustomCode=false)");
    const QString origCode = builder.glslCode();
    builder.setGlslCode(origCode + QStringLiteral("\n// edit 1"));
    check(builder.useCustomCode(), "setGlslCode automatically flips useCustomCode=true");
    for (int i = 2; i <= 10; ++i) {
        builder.setGlslCode(origCode + QStringLiteral("\n// edit %1").arg(i));
    }
    builder.flushPendingGlslHistory();
    check(builder.canUndo(), "Typing burst produces undo entry");
    builder.undo();
    check(!builder.glslCode().contains(QLatin1String("// edit 10")) && !builder.glslCode().contains(QLatin1String("// edit 1")),
          "10 rapid GLSL edits coalesce into a single Undo step");

    // 3. fx_vhs adds real overlay layer; fx_kaleido sets index 1 (2x)
    builder.newProject(false);
    const int baseLayers = builder.layerDefs().size();
    builder.addEffectPreset(QStringLiteral("fx_vhs"));
    check(builder.layerDefs().size() == baseLayers + 1, "fx_vhs adds a real fx overlay layer");
    check(builder.layerDefs().last().properties.value(QStringLiteral("overlayMode")).toInt(-1) == 0,
          "fx_vhs overlayMode == 0 (VHS/CRT)");

    builder.addEffectPreset(QStringLiteral("fx_kaleido"));
    double kaleidoVal = -1.0;
    for (const auto &p : builder.paramDefs()) {
        if (p.id == QLatin1String("kaleidoscope")) kaleidoVal = p.value;
    }
    check(std::abs(kaleidoVal - 1.0) < 1e-4, "fx_kaleido selects index 1 (2x), not 4x");

    // 4. Annotation parser: all types + value preservation + slot collision guard
    const QString annotated = QStringLiteral(
        "#version 440\n"
        "// @param float  autoA   \"Auto A\"  0.0 2.0 0.5 0.05 \"Test\" exposed\n"
        "// @param float  pinned0 \"Pinned0\" 0.0 5.0 2.0 0.1  \"Test\" slot=0\n"
        "// @param bool   flagB   \"Flag B\"  1 \"Test\"\n"
        "// @param choice modeC   \"Mode C\"  \"One|Two|Three\" 1 \"Test\"\n"
        "// @param color  tintD   \"Tint D\"  #FF00AA \"Colors\"\n"
        "// @param xy     posE    \"Pos E\"   0.25 -0.5 \"Test\"\n"
        "// @param file   imgF    \"Img F\"   image \"Assets\" slot=1\n"
        "void main() {}\n");
    builder.setGlslCode(annotated);
    const int count = builder.parseAnnotationsFromCode();
    check(count == 7, "parseAnnotationsFromCode parses float, bool, choice, color, xy, file");
    int slotAutoA = -1, slotPinned0 = -1, slotPosE = -1;
    bool hasFile = false;
    for (const auto &p : builder.paramDefs()) {
        if (p.id == QLatin1String("autoA")) slotAutoA = p.slot;
        if (p.id == QLatin1String("pinned0")) slotPinned0 = p.slot;
        if (p.id == QLatin1String("posE")) slotPosE = p.slot;
        if (p.id == QLatin1String("imgF") && p.type == QLatin1String("file") && p.slot == 1) hasFile = true;
    }
    check(slotPinned0 == 0 && slotAutoA != 0 && slotPosE >= 0 && slotPosE != slotPinned0,
          "Explicit slot=0 does not collide with auto-assigned float/xy params");
    check(hasFile, "Parsed @param file with slot=1");
    builder.setParamValue(QStringLiteral("autoA"), 1.75);
    builder.parseAnnotationsFromCode();
    double preserved = 0.0;
    for (const auto &p : builder.paramDefs()) if (p.id == QLatin1String("autoA")) preserved = p.value;
    check(std::abs(preserved - 1.75) < 1e-4, "Hot-reload preserves existing param value");

    // 5. Math helper injection & error line offset remap
    const QString userShader = QStringLiteral("#version 440\nlayout(std140, binding=0) uniform buf {\n    float uTime;\n};\nvoid main() {\n    bad();\n}\n");
    int afterLine = 0, addedLines = 0;
    const QString injected = ShaderBuilder::injectMathHelpers(userShader, &afterLine, &addedLines);
    check(addedLines > 5 && injected.contains(QLatin1String("simplexNoise")), "injectMathHelpers inserts helper block");
    const QVariantList errs = ShaderBuilder::parseCompilerErrors(
        QStringLiteral("ERROR: 0:%1: 'bad' : no matching overloaded function").arg(6 + addedLines),
        afterLine, addedLines);
    check(!errs.isEmpty() && errs.first().toMap().value(QStringLiteral("line")).toInt() == 6,
          "parseCompilerErrors maps injected line back to user line 6");
    const QString skipped = ShaderBuilder::injectMathHelpers(QStringLiteral("// @no-helpers\n") + userShader, &afterLine, &addedLines);
    check(addedLines == 0 && !skipped.contains(QLatin1String("float simplexNoise(")), "@no-helpers skips helper injection");

    // 6. Full save/open .sonoraviz round-trip + camera mode + Undo/Redo mask pixels
    builder.newProject(false);
    builder.setCameraMode(QStringLiteral("3d"));
    builder.setCameraRig(QStringLiteral("slow_orbit"));
    builder.setLayerProp(builder.selectedLayerId(), QStringLiteral("maskType"), QStringLiteral("paint"));
    mask.clearMask(255);
    mask.setPaintMode(true);
    mask.setEraserMode(true);
    mask.setBrushSize(0.22);
    mask.setBrushOpacity(1.0);
    builder.beginEditGesture(QStringLiteral("Erase Mask"));
    mask.paintAt(0.5, 0.5);
    builder.syncActiveMaskBufferToLayer();
    builder.endEditGesture();
    check(mask.pixelValueAt(256, 256) < 40, "Mask painted center dark before undo");

    builder.undo();
    check(mask.pixelValueAt(256, 256) > 200, "Undo restores painted mask pixels to white");
    builder.redo();
    check(mask.pixelValueAt(256, 256) < 40, "Redo re-applies painted mask pixels");

    QTemporaryDir tmp;
    const QString zipPath = QDir(tmp.path()).filePath(QStringLiteral("roundtrip.sonoraviz"));
    check(builder.saveProjectToFile(zipPath), "ShaderBuilder::saveProjectToFile writes .sonoraviz ZIP");

    builder.newProject(false);
    check(builder.cameraMode() == QLatin1String("2d") && mask.pixelValueAt(256, 256) > 200,
          "newProject resets cameraMode=2d and mask pixels");

    check(builder.loadProjectFile(zipPath), "ShaderBuilder::loadProjectFile reopens .sonoraviz ZIP");
    check(builder.cameraMode() == QLatin1String("3d") && builder.cameraRig() == QLatin1String("slow_orbit"),
          "Round-trip restores cameraMode=3d and cameraRig=slow_orbit");
    check(mask.pixelValueAt(256, 256) < 40, "Round-trip restores painted mask pixels into MaskPainter");

    // 7. Mesh3DData OBJ / STL / malformed
    const QString objPath = QDir(tmp.path()).filePath(QStringLiteral("tetra.obj"));
    {
        QFile f(objPath);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("v 0 1 0\nv -1 -1 1\nv 1 -1 1\nv 0 -1 -1\nf 1 2 3\nf 1 3 4\nf 1 4 2\nf 2 4 3\n");
        }
    }
    Mesh3DData mesh;
    check(mesh.loadFromFile(objPath) && mesh.triangleCount == 4, "Mesh3DData loads valid OBJ tetrahedron");

    const QString stlPath = QDir(tmp.path()).filePath(QStringLiteral("tri.stl"));
    {
        QFile f(stlPath);
        if (f.open(QIODevice::WriteOnly)) {
            f.write("solid t\nfacet normal 0 0 1\nouter loop\nvertex 0 0 0\nvertex 1 0 0\nvertex 0 1 0\nendloop\nendfacet\nendsolid t\n");
        }
    }
    check(mesh.loadFromFile(stlPath) && mesh.triangleCount == 1, "Mesh3DData loads ASCII STL triangle");
    check(!mesh.loadFromFile(QDir(tmp.path()).filePath(QStringLiteral("missing.obj"))), "Mesh3DData rejects missing file");

    // 8. Offscreen Qt Widgets UI checks
    TemplatePickerDialog dlg(&builder);
    check(dlg.findChildren<QPushButton *>().size() >= 10, "TemplatePickerDialog creates 8 template cards + buttons");
    EffectsLibraryPanel fxPanel(&builder);
    check(fxPanel.findChildren<QPushButton *>().size() >= ShaderCatalog::effects().size(),
          "EffectsLibraryPanel renders all ShaderCatalog entries");

    std::printf("\nSUMMARY: %d passed, %d failed\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
