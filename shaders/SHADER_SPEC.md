# Sonora Shader Contract v2

Write a single **Vulkan-style GLSL 440** fragment shader (`.frag`) and bake it once with Qt Shader Baker (`qsb --qt6`) into a portable `.qsb` file that runs identically on **Windows (D3D11), Linux (Vulkan / OpenGL / GLES), macOS (Metal), x86_64, and ARM64**.

## Required Header & Uniform Buffer (`std140`, binding `0`)

```glsl
#version 440

layout(location = 0) in vec2 qt_TexCoord0; // (0,0) top-left .. (1,1) bottom-right
layout(location = 0) out vec4 fragColor;   // MUST output premultiplied RGBA

layout(std140, binding = 0) uniform buf {
    mat4  qt_Matrix;
    float qt_Opacity;
    float uTime;       // elapsed animation time (seconds)
    float uBeat;       // transient kick/beat energy (0..1)
    float uBass;       // low-band energy (0..1)
    float uMid;        // mid-band energy (0..1)
    float uTreble;     // high-band energy (0..1)
    vec2  uResolution; // viewport size in logical pixels
    vec4  uAccent;     // active Sonora theme accent color
    vec4  uSecondary;  // shifted secondary accent color
    vec4  uBgColor;    // theme window background color
    // Up to 32 live numeric / bool (0 or 1) / choice (0,1,2..) parameters:
    vec4  uP0;         // slots 0..3   (also aliased as uParams in v1 shaders)
    vec4  uP1;         // slots 4..7
    vec4  uP2;         // slots 8..11
    vec4  uP3;         // slots 12..15
    vec4  uP4;         // slots 16..19
    vec4  uP5;         // slots 20..23
    vec4  uP6;         // slots 24..27
    vec4  uP7;         // slots 28..31
    // Up to 4 live custom color pickers:
    vec4  uColor0;     // color slot 0
    vec4  uColor1;     // color slot 1
    vec4  uColor2;     // color slot 2
    vec4  uColor3;     // color slot 3
    // 32 smoothed FFT spectrum bands (0..1):
    vec4  uBands0;     // bands 0..3
    vec4  uBands1;     // bands 4..7
    vec4  uBands2;     // bands 8..11
    vec4  uBands3;     // bands 12..15
    vec4  uBands4;     // bands 16..19
    vec4  uBands5;     // bands 20..23
    vec4  uBands6;     // bands 24..27
    vec4  uBands7;     // bands 28..31
};
```

## Auto-Generated UI via `@param` Comments (Studio & SonoraApp!)
Add `@param` lines anywhere in your `.frag` file — **Sonora Visualizer Studio** automatically parses them and builds sliders, toggles, dropdowns, and color pickers (no manual JSON editing needed):

```glsl
// @param float  speed      "Speed"        0.2 3.0 1.0 0.05  "Scene"    slot=0
// @param bool   rgbSplit   "RGB Split"    0                 "Effects"  slot=4
// @param choice shape      "Shape"        "Circle|Square|Hex" 0 "Scene" slot=5
// @param color  primary    "Primary Glow" #8B5CF6           "Colors"   slot=0
```

## Portability Rules
- Avoid dynamic array indexing (`arr[i]`), bitwise operators, and `uint`.
- Use constant loop upper bounds and output `fragColor = vec4(col * qt_Opacity, qt_Opacity);`.
- Compile with: `qsb --qt6 -o shader.qsb my_shader.frag`

## Project Assets, Textures (`uTex0` / `uTex1`) & 3D Models
Presets may bundle arbitrary files under `assets/` and declare them in `assets[]` in `preset.json`:
- **Images (`.png`, `.jpg`, `.jpeg`, `.bmp`, `.webp`)** bind to `layout(binding = 1) uniform sampler2D uTex0;` and `layout(binding = 2) uniform sampler2D uTex1;`.
- **3D Models (`.obj`, uncompressed `.glb`, `.stl`)** render natively as a zero-dependency audio-reactive Scene Graph overlay configured by `modelConfig` (`renderMode`: `"hologram" | "solid" | "wireframe" | "points"`, `scale`, `spinSpeed`, `audioPulse`, `posX`, `posY`, `tiltX`, `opacity`, `primaryColor`, `secondaryColor`).
- **Custom File Properties** use `{ "type": "file", "fileKind": "image" | "model" | "any", "slot": 0, "default": "assets/file.ext", "exposed": true }` so users can swap files directly inside Sonora's quick dock when exposed.
- Saving a project in **Sonora // FX Studio** writes a self-contained **`.sonoraviz` ZIP archive** containing `project.json` (`schemaVersion: 1`), `shaders/`, `assets/`, `assets/masks/`, and `thumbnail.png`.

## `preset.json` Schema (v2 — backward compatible with v1)
```json
{
  "version": 2,
  "id": "my_shader",
  "name": "My 3D Visual",
  "author": "You",
  "description": "Short tagline",
  "icon": "sparkles",
  "shader": "shader.qsb",
  "params": [
    { "id": "speed",    "type": "float",  "label": "Speed",     "group": "Scene",   "slot": 0, "min": 0.2, "max": 3.0, "default": 1.0, "step": 0.05 },
    { "id": "rgbSplit", "type": "bool",   "label": "RGB Split", "group": "Effects", "slot": 4, "default": 0 },
    { "id": "shape",    "type": "choice", "label": "Shape",     "group": "Scene",   "slot": 5, "options": ["Circle", "Square", "Hex"], "default": 0 },
    { "id": "primary",  "type": "color",  "label": "Primary",   "group": "Colors",  "slot": 0, "default": "#8B5CF6" }
  ]
}
```
