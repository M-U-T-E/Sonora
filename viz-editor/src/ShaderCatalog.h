#pragma once

#include <QString>
#include <QVariantList>
#include <QVector>

// Single source of truth for all Effects Library items and Starter Templates.
// Eliminates drift between EffectsLibraryPanel, TemplatePickerDialog, and ShaderBuilder.
namespace ShaderCatalog {

struct EffectEntry {
    QString id;
    QString category;   // "Audio Generators" | "3D & Particles" | "Post-Processing" | "HUD & Text"
    QString label;
    QString subtitle;
    QString icon;
    QString color;
    QString kind;       // "generator" | "postfx" | "hud" | "embers"
    QString recipeParamId;
    double recipeParamValue = 0.0;
    int postFxOverlayMode = -1; // 0=vhs, 1=scanlines, 2=vignette, 3=glow, 4=glitch, 5=rgb, 6=embers
};

struct TemplateEntry {
    QString id;
    QString name;
    QString tag;
    QString c1;
    QString c2;
    QString desc;
    QString cameraMode; // "2d" | "3d"
    bool openEditor = false;
    bool enableCircleMask = false;
};

const QVector<EffectEntry> &effects();
const EffectEntry *findEffect(const QString &id);

const QVector<TemplateEntry> &templates();
const TemplateEntry *findTemplate(const QString &id);
QVariantList templatesAsVariantList();

// Returns full GLSL fragment shader source for any template or generator id.
// Returns empty string only for unknown ids (verified by unit tests).
QString buildGlslForId(const QString &kHeader, const QString &id);

} // namespace ShaderCatalog
