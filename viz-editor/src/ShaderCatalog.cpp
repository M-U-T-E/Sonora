#include "ShaderCatalog.h"

#include <QVariantMap>

namespace ShaderCatalog {

const QVector<EffectEntry> &effects() {
    static const QVector<EffectEntry> kEffects = {
        // Audio Generators
        { "gen_bars",     "Audio Generators", "Mirrored Spectrum Bars", "Peak-hold bars + gradient",     "audio",   "#00e5ff", "generator", "", 0.0, -1 },
        { "gen_radial",   "Audio Generators", "Polar Audio Eclipse",    "Radial ring reactive shader",   "sparkle", "#8b5cf6", "generator", "", 0.0, -1 },
        { "gen_waveform", "Audio Generators", "Smooth Waveform",        "Multi-band oscilloscope wave",  "audio",   "#22d391", "generator", "", 0.0, -1 },
        { "gen_lissajous","Audio Generators", "VectorScope Lissajous",  "Stereo phase orbital display",  "sparkle", "#f59e0b", "generator", "", 0.0, -1 },

        // 3D & Particles
        { "gen_pillars",  "3D & Particles",   "Neon Pillar Ring (2.5D)","Perspective ring + floor refl.","cube",    "#00e5ff", "generator", "", 0.0, -1 },
        { "gen_terrain",  "3D & Particles",   "Synthwave Terrain",      "Raymarched heightfield + sun",  "cube",    "#ff2a85", "generator", "", 0.0, -1 },
        { "gen_nodes",    "3D & Particles",   "Connecting Node Net",    "Floating constellation mesh",   "sparkle", "#c084fc", "generator", "", 0.0, -1 },
        { "gen_tunnel",   "3D & Particles",   "Warp Tunnel",            "Hyper-drive geometric tunnel",  "cube",    "#38bdf8", "generator", "", 0.0, -1 },
        { "layer_particles","3D & Particles", "Starfield Embers",       "Floating audio particle overlay","sparkle","#fbbf24", "embers",    "", 0.0, 6  },

        // Post-Processing (adds a real GPU overlay layer so it works on EVERY shader, plus updates recipe param if present)
        { "fx_glow",      "Post-Processing",  "HDR Bloom / Glow",       "Threshold halo & luminance",    "bolt",    "#f59e0b", "postfx",    "glowBoost",    1.8, 3 },
        { "fx_beat_zoom", "Post-Processing",  "Bass Pulse Zoom",        "Impact zoom on kick drum",      "bolt",    "#00e5ff", "postfx",    "beatZoom",     1.0, 3 },
        { "fx_shake",     "Post-Processing",  "Audio Shake",            "Transient kinetic displacement","bolt",    "#ff2a85", "postfx",    "beatShake",    1.25, 4 },
        { "fx_rgb",       "Post-Processing",  "Chromatic RGB Shift",    "Lateral aberration fringe",     "bolt",    "#c084fc", "postfx",    "rgbSplit",     1.0, 5 },
        { "fx_vhs",       "Post-Processing",  "VHS / Glitch / CRT",     "Scanlines, tape noise & roll",  "bolt",    "#fb7185", "postfx",    "scanlines",    1.0, 0 },
        { "fx_scanlines", "Post-Processing",  "CRT Scanlines",          "Fine horizontal phosphor lines","bolt",    "#94a3b8", "postfx",    "scanlines",    1.0, 1 },
        { "fx_vignette",  "Post-Processing",  "Lens Vignette",          "Soft edge cinema darkening",    "bolt",    "#64748b", "postfx",    "vignette",     1.0, 2 },
        { "fx_kaleido",   "Post-Processing",  "Kaleidoscope Mirror 2×", "Radial geometric symmetry",     "bolt",    "#22d391", "postfx",    "kaleidoscope", 1.0, -1 },

        // HUD & Text
        { "layer_hud_title",    "HUD & Text", "Track Title & Artist",   "Live metadata overlay",         "font",    "#e2e8f0", "hud",       "", 0.0, -1 },
        { "layer_hud_progress", "HUD & Text", "Progress Bar",           "Bottom playback ribbon",        "sliders", "#00e5ff", "hud",       "", 0.0, -1 },
        { "layer_hud_clock",    "HUD & Text", "Digital Clock",          "Monospace corner clock",        "clock",   "#f59e0b", "hud",       "", 0.0, -1 },
    };
    return kEffects;
}

const EffectEntry *findEffect(const QString &id) {
    for (const auto &e : effects()) {
        if (e.id == id) return &e;
    }
    return nullptr;
}

const QVector<TemplateEntry> &templates() {
    static const QVector<TemplateEntry> kTemplates = {
        { "blank_2d",         "Blank 2D Canvas",            "2D",   "#1e2330", "#00f0ff", "Clean dark stage ready for layers & masks", "2d", false, false },
        { "blank_3d",         "Blank 3D Stage",             "3D",   "#0d1326", "#ff00a0", "3D Camera Rig enabled with horizon grid",   "3d", false, false },
        { "minimal_wave",     "Minimalist Line / Waveform", "2D",   "#00f0ff", "#7c5cff", "Smooth dual-band silk oscilloscope",        "2d", false, false },
        { "trap_radial",      "Trap Radial + Starfield",    "2.5D", "#ff00a0", "#00f0ff", "Audio eclipse spikes & outward starfield",  "2d", false, false },
        { "depth_sandwich",   "Depth Sandwich (Masked)",    "MASK", "#7c5cff", "#ff00a0", "Backdrop with starter feathered mask",      "2d", false, true  },
        { "pillar_ring",      "Neon Pillar Ring (2.5D)",    "2.5D", "#00f0ff", "#22c55e", "Perspective pillar array + floor reflect",  "3d", false, false },
        { "synthwave_glitch", "Synthwave / Glitch Tunnel",  "3D",   "#ff00a0", "#7c5cff", "Neon tunnel + RGB split + scanlines",       "3d", false, false },
        { "shader_playground","Shader Playground",          "GLSL", "#22c55e", "#00f0ff", "Opens GLSL Editor with noise starter",      "2d", true,  false },
    };
    return kTemplates;
}

const TemplateEntry *findTemplate(const QString &id) {
    for (const auto &t : templates()) {
        if (t.id == id) return &t;
    }
    return nullptr;
}

QVariantList templatesAsVariantList() {
    QVariantList out;
    for (const auto &t : templates()) {
        out.append(QVariantMap{
            { "id", t.id }, { "name", t.name }, { "tag", t.tag },
            { "c1", t.c1 }, { "c2", t.c2 }, { "desc", t.desc },
            { "cameraMode", t.cameraMode }
        });
    }
    return out;
}

QString buildGlslForId(const QString &kHeader, const QString &id) {
    QString s = kHeader;
    if (id == QLatin1String("blank_2d")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.9 + uAccent.rgb * exp(-length(uv) * 2.8) * (0.08 + uBass * 0.14);
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("blank_3d")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.7;
    if (uv.y < -0.02) {
        float z = 0.65 / max(0.02, -uv.y);
        vec2 g = abs(fract(vec2(uv.x * z * 1.4, z * 0.9 - uTime * 0.6) - 0.5) - 0.5);
        float line = exp(-min(g.x, g.y) * 18.0) * exp(-z * 0.08);
        col += mix(uAccent.rgb, uSecondary.rgb, 0.35) * line * (0.55 + uBeat * 0.45);
    }
    col += uAccent.rgb * exp(-abs(uv.y + 0.02) * 28.0) * (0.25 + uBass * 0.35);
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("minimal_wave") || id == QLatin1String("gen_waveform")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.85;
    float u = clamp(qt_TexCoord0.x, 0.0, 1.0);
    float env = sin(u * 3.14159265);
    float w1 = (specAt(u) - 0.25) * 0.55 * env + sin(u * 18.0 - uTime * 3.2) * 0.04 * (0.4 + uMid);
    float w2 = (specAt(1.0 - u) - 0.25) * 0.45 * env + cos(u * 14.0 + uTime * 2.4) * 0.03 * (0.4 + uBass);
    float l1 = exp(-abs(uv.y - w1) * 58.0);
    float l2 = exp(-abs(uv.y + w2) * 44.0);
    col += uAccent.rgb * (l1 * 1.1 + exp(-abs(uv.y - w1) * 12.0) * 0.35);
    col += uSecondary.rgb * (l2 * 0.85 + exp(-abs(uv.y + w2) * 10.0) * 0.22);
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("gen_bars")) {
        s += R"GLSL(
void main() {
    vec2 uv = qt_TexCoord0;
    vec3 col = uBgColor.rgb * 0.8;
    float n = 32.0;
    float cell = floor(uv.x * n);
    float fx = fract(uv.x * n);
    float bar = clamp(bandVal(int(clamp(cell, 0.0, 31.0))) * 0.72 + 0.03, 0.03, 0.85);
    float dy = abs(uv.y - 0.5) * 2.0;
    float mask = step(0.16, fx) * step(fx, 0.84) * smoothstep(bar + 0.015, bar - 0.015, dy);
    vec3 bc = mix(uAccent.rgb, uSecondary.rgb, cell / 31.0);
    float cap = step(0.16, fx) * step(fx, 0.84) * exp(-abs(dy - bar - 0.04) * 65.0);
    col += bc * (mask * (0.9 + uBeat * 0.35) + cap * 1.4);
    col += bc * exp(-abs(uv.y - 0.5) * 8.0) * 0.14 * bar;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("gen_lissajous")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.85;
    float glow = 0.0;
    for (int i = 0; i < 48; ++i) {
        float t = float(i) * 0.13 + uTime * 1.8;
        float b = specAt(float(i) / 48.0);
        vec2 p = vec2(sin(t * 2.0 + uBass * 2.4), sin(t * 3.0 + uMid * 2.1)) * (0.20 + b * 0.24);
        glow += exp(-length(uv - p) * 42.0) * (0.45 + b * 0.8);
    }
    col += mix(uAccent.rgb, uSecondary.rgb, 0.5 + 0.5 * uv.x) * glow * 0.35;
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("trap_radial") || id == QLatin1String("gen_radial")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.6;
    for (int i = 0; i < 36; ++i) {
        float fi = float(i);
        float ang = fi * 2.39996;
        float z = fract(fi * 0.173 - uTime * (0.14 + uBass * 0.18));
        vec2 sp = vec2(cos(ang), sin(ang)) * (0.05 + z * z * 1.15);
        col += mix(uAccent.rgb, uSecondary.rgb, fract(fi * 0.31)) * exp(-length(uv - sp) * 75.0) * (1.0 - z) * 0.8;
    }
    float r = length(uv);
    float a = abs(atan(uv.y, uv.x) / 3.14159265);
    float b = specAt(a);
    float baseR = 0.23 + uBeat * 0.04;
    float spikes = baseR + b * 0.18;
    float ring = exp(-abs(r - baseR) * 46.0) * (0.9 + uBeat * 0.6);
    float ray = step(baseR, r) * smoothstep(spikes + 0.012, spikes - 0.012, r) * smoothstep(0.25, 0.75, abs(sin(a * 96.0)));
    col += mix(uAccent.rgb, uSecondary.rgb, a) * (ring + ray * 1.15 + exp(-r * 6.5) * (0.28 + uBass * 0.4));
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("pillar_ring") || id == QLatin1String("gen_pillars")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.6;
    float horizon = -0.10;
    bool reflectPass = uv.y < horizon;
    float py = reflectPass ? (horizon - (uv.y - horizon)) : uv.y;
    for (int i = 0; i < 20; ++i) {
        float fi = float(i);
        float ang = fi * 0.31415926 + uTime * 0.32;
        float depth = 1.6 + sin(ang) * 0.55;
        float px = cos(ang) * 0.58 / (depth * 0.62);
        float b = specAt(fi / 19.0);
        float h = 0.10 + b * 0.42 + uBeat * 0.06;
        float w = 0.022 / (depth * 0.62);
        float pillar = smoothstep(w + 0.008, w, abs(uv.x - px)) * smoothstep(horizon - 0.01, horizon, py) * smoothstep(horizon + h + 0.01, horizon + h - 0.01, py);
        vec3 pc = mix(uAccent.rgb, uSecondary.rgb, fi / 19.0);
        col += pc * pillar * (reflectPass ? 0.38 : (0.95 / (depth * 0.52)));
    }
    if (reflectPass) {
        col += uAccent.rgb * exp(-abs(uv.y - horizon) * 14.0) * (0.25 + uBass * 0.3);
    }
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("gen_nodes")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 col = uBgColor.rgb * 0.85;
    for (int i = 0; i < 18; ++i) {
        float fi = float(i);
        vec2 p = vec2(sin(fi * 2.1 + uTime * 0.45), cos(fi * 1.7 - uTime * 0.38)) * 0.42;
        vec2 q = vec2(sin((fi + 1.0) * 2.1 + uTime * 0.45), cos((fi + 1.0) * 1.7 - uTime * 0.38)) * 0.42;
        float dotG = exp(-length(uv - p) * (42.0 - uBeat * 14.0));
        vec2 pa = uv - p, ba = q - p;
        float h = clamp(dot(pa, ba) / max(0.001, dot(ba, ba)), 0.0, 1.0);
        float seg = exp(-length(pa - ba * h) * 90.0) * (0.4 + specAt(fi / 17.0));
        col += mix(uAccent.rgb, uSecondary.rgb, fi / 17.0) * (dotG * 0.9 + seg * 0.65);
    }
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("gen_terrain")) {
        s += R"GLSL(
float terrainH(vec2 p) {
    float valley = smoothstep(1.1, 5.2, abs(p.x));
    float ridge = sin(p.x * 0.48) * cos(p.y * 0.36) * 1.1 + sin(p.x * 1.15 - p.y * 0.72) * 0.45;
    float audio = (0.45 + uBass * 1.1) * valley;
    return max(0.0, (0.85 + ridge) * audio);
}
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec3 sky = mix(vec3(0.04, 0.02, 0.08), vec3(0.28, 0.05, 0.24), smoothstep(-0.08, 0.32, uv.y));
    // Classic static Outrun sun with tapered lower cuts
    float sd = length(uv - vec2(0.0, 0.14));
    float sunDisc = smoothstep(0.244, 0.240, sd);
    float sy = (uv.y - (0.14 - 0.24)) / 0.48;
    float slices = 1.0;
    if (sy < 0.52) {
        float stripe = fract(sy * 10.5);
        float cut = mix(0.46, 0.12, clamp(sy / 0.52, 0.0, 1.0));
        slices = smoothstep(cut - 0.02, cut + 0.02, stripe);
    }
    vec3 sunCol = mix(vec3(1.0, 0.18, 0.55), vec3(1.0, 0.85, 0.22), clamp(sy, 0.0, 1.0));
    vec3 col = mix(sky, sunCol, sunDisc * slices);
    col += vec3(1.0, 0.22, 0.58) * exp(-sd * 5.2) * (0.28 + uBeat * 0.18);

    // Monotonic geometric heightfield march (zero see-through stalls)
    vec3 ro = vec3(0.0, 1.85, uTime * 3.8);
    vec3 rd = normalize(vec3(uv.x, uv.y - 0.08, 1.25));
    if (rd.y < 0.38) {
        float t = 0.25;
        bool hit = false;
        vec3 hp = ro;
        for (int i = 0; i < 96; ++i) {
            hp = ro + rd * t;
            float h = terrainH(hp.xz);
            if (hp.y <= h) { hit = true; break; }
            t += 0.09 + t * 0.028;
            if (t > 40.0) break;
        }
        if (hit || rd.y < 0.0) {
            if (!hit) { t = min(40.0, -ro.y / min(-0.001, rd.y)); hp = ro + rd * t; }
            vec2 g = abs(fract(hp.xz * 0.65 - 0.5) - 0.5) / max(vec2(0.015), vec2(t * 0.014));
            float wire = 1.0 - smoothstep(0.0, 1.0, min(g.x, g.y));
            vec3 ground = vec3(0.03, 0.02, 0.06) + mix(uAccent.rgb, uSecondary.rgb, clamp(hp.y * 0.4, 0.0, 1.0)) * wire * (0.95 + uBeat * 0.5);
            float fog = clamp(1.0 - exp(-t * 0.055), 0.0, 0.78);
            col = mix(ground, col, fog);
        }
    }
    col = col / (col + vec3(1.0)) * 1.3;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("gen_tunnel") || id == QLatin1String("synthwave_glitch")) {
        s += R"GLSL(
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    float r = max(0.02, length(uv));
    float a = atan(uv.y, uv.x);
    float z = 0.55 / r + uTime * (1.2 + uBass * 0.9);
    float u = a / 6.2831853 + sin(z * 0.25) * 0.08;
    vec2 cell = abs(fract(vec2(u * 12.0, z * 1.5) - 0.5) - 0.5);
    float ring = exp(-cell.y * 18.0);
    float rib = exp(-cell.x * 20.0);
    float spec = specAt(fract(a / 3.14159265));
    vec3 tc = mix(uAccent.rgb, uSecondary.rgb, 0.5 + 0.5 * sin(z * 0.45));
    vec3 col = uBgColor.rgb * 0.4 + tc * (ring * 1.0 + rib * 0.75) * (0.6 + spec * 0.9 + uBeat * 0.45) * smoothstep(0.0, 0.22, r);
    col += uAccent.rgb * exp(-r * 8.5) * (0.45 + uBass * 0.5);
    col = col / (col + vec3(1.0)) * 1.3;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    if (id == QLatin1String("depth_sandwich") || id == QLatin1String("shader_playground")) {
        s += R"GLSL(
// @param float warp  "Noise Warp" 0.2 3.0 1.4 0.05 "Shader" exposed
// @param float glow  "Ring Glow"  0.2 2.5 1.1 0.05 "Shader" exposed
void main() {
    vec2 uv = (qt_TexCoord0 - 0.5) * vec2(uResolution.x / max(1.0, uResolution.y), -1.0);
    vec2 p = rotate2D(uTime * 0.18) * uv;
    float n = simplexNoise(p * (3.0 + uBass * 2.0) + vec2(uTime * 0.35, -uTime * 0.2));
    float ring = exp(-abs(sdfCircle(uv, 0.32 + uBeat * 0.08 + n * 0.06)) * 22.0);
    vec3 rainbow = hsv2rgb(vec3(fract(uTime * 0.08 + n * 0.25 + length(uv) * 0.3), 0.82, 1.0));
    vec3 col = uBgColor.rgb * 0.55 + mix(uAccent.rgb, rainbow, 0.55) * (ring * 1.15 + max(0.0, n) * (0.22 + uMid * 0.35));
    col = col / (col + vec3(1.0)) * 1.25;
    fragColor = vec4(col * qt_Opacity, qt_Opacity);
}
)GLSL";
        return s;
    }
    return {};
}

} // namespace ShaderCatalog
