<div align="center">

<img src="assets/sonora-logo.png" alt="Sonora Logo" width="128" />

# Sonora

**A fast, lightweight, modern local music player built with C++20 and Qt 6.**

Adaptive ambient artwork UI, interactive waveform scrubbing, parametric EQ, and real-time 2D/3D audio visualizers — engineered to stay snappy and low on memory.

<p>
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white" />
  <img alt="Qt 6" src="https://img.shields.io/badge/Qt-6.5%2B-41CD52?style=flat-square&logo=qt&logoColor=white" />
  <img alt="CMake" src="https://img.shields.io/badge/CMake-3.21%2B-064F8C?style=flat-square&logo=cmake&logoColor=white" />
  <a href="https://github.com/M-U-T-E/Sonora/releases/latest"><img alt="Release" src="https://img.shields.io/badge/Release-v1.0.0-00b8d4?style=flat-square" /></a>
  <img alt="License: MIT" src="https://img.shields.io/badge/License-MIT-ff2a85?style=flat-square" />
</p>

<br />

<img src="docs/media/screenshot.jpg" alt="Sonora Music Player Screenshot" width="100%" />

<br />

<a href="docs/media/showcase.mp4">
  <img src="docs/media/showcase.webp" alt="Sonora Showcase Demo" width="100%" />
</a>

<p><sub>Animated preview — click to open the full-resolution <a href="docs/media/showcase.mp4">showcase.mp4</a>.</sub></p>

</div>

---

## Highlights

- **Low-Overhead Audio Engine** — Built-in zero-dependency decoders (`dr_libs`) handle **MP3, FLAC, and WAV** natively in-process for minimal RAM usage and fast startup.
- **On-Demand Extended Formats** — **OGG, M4A, AAC, OPUS, WMA, and AIFF** are decoded through a disposable out-of-process helper (`sonora-ffmpeg-helper`) that exits automatically when playback stops or returns to core formats, letting the OS immediately reclaim FFmpeg memory and DLLs.
- **Adaptive, Polished UI** — Dynamic ambient artwork-tinted backdrop, smooth dark theme, interactive **waveform seekbar**, collapsible **Up Next** queue, and a compact **Mini Player** mode.
- **Full Library Management** — Fast SQLite-backed library (`All Songs`, `Liked Songs`, `Recently Played`), custom **Playlists** with cover art, live search, multi-field sorting (Title, Artist, Album, Length, Recent), and an in-app **Track Details** viewer & metadata editor.
- **Parametric Equalizer** — Built-in multi-band EQ with live frequency-response curve preview.
- **Real-Time 2D & 3D Visualizers** — Smooth audio-reactive rendering powered by Qt Scene Graph and portable Qt Shader Baker (`.qsb`) shaders:
  - **Canvas Visualizers:** `Neon Bars`, `Wave Ribbon`, `Solar Ring`, `Starburst`, `Synthwave`, `Orbital`, `Aurora`, `Pulse Grid`
  - **3D GPU Shaders:** `3D Tunnel`, `3D Liquid Orb`, `3D Terrain` (plus support for custom `.qsb` shader packs)
- **Desktop Integration & Choice of Renderer** — System tray icon & minimize-to-tray playback, global media key support, OS media controls, single-instance guard, and a toggle between **Hardware Acceleration** and **Software Rendering**.

---

## Supported Formats

| Tier | Formats | Backend |
|---|---|---|
| **Core (always loaded)** | `MP3`, `FLAC`, `WAV` | Built-in `dr_libs` (lightweight, zero extra DLLs) |
| **Extended (on-demand)** | `OGG`, `M4A`, `AAC`, `OPUS`, `WMA`, `AIFF` | Disposable `sonora-ffmpeg-helper` process |

---

## Building from Source

### Requirements

- **CMake** 3.21+
- **C++20** compiler (MinGW-w64 GCC, MSVC, or Clang)
- **Qt 6.5+** with modules: `Core`, `Gui`, `Qml`, `Quick`, `QuickControls2`, `Multimedia`, `Sql`, `Svg`
- **Ninja** (recommended)

### Configure & Build

```bash
git clone https://github.com/M-U-T-E/Sonora.git
cd Sonora

cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

On Windows, run the trimmed deployment target to gather the required runtime files alongside `SonoraApp.exe`:

```bash
cmake --build build --target deploy
```

### Run

```bash
./build/SonoraApp        # Linux / macOS
.\build\SonoraApp.exe    # Windows
```

---

## Project Layout

```text
Sonora/
├── assets/        # App logo, icon, and Windows resource file
├── docs/media/    # README screenshot and showcase video
├── qml/           # Qt Quick UI views and reusable components
├── shaders/       # Built-in portable GLSL 440 / .qsb shaders & contract spec
├── src/           # C++20 audio engine, library DB, visualizer, tray & models
│   └── helper/    # Disposable out-of-process FFmpeg decoder helper
├── third_party/   # Bundled header-only dr_libs decoders
└── CMakeLists.txt
```

---

## Custom Shaders

Sonora supports drop-in cross-platform **`.qsb`** fragment shaders (compiled from GLSL 440 with Qt's `qsb --qt6`) so visuals work consistently across D3D11, Vulkan, OpenGL, and Metal. See [`shaders/SHADER_SPEC.md`](shaders/SHADER_SPEC.md) for the uniform buffer contract and preset JSON schema.

---

## TODO / Roadmap

- [x] **Release CI/CD automation** — Automated Windows x64 builds, trimmed portable packaging, checksums, and tagged GitHub Releases via GitHub Actions.
- [ ] **Lyrics support** — Possibly adding synced `.lrc` / embedded lyrics display in the player UI.

---

## License

Sonora is licensed under the **[MIT License](LICENSE)**.  
Third-party header-only libraries inside `third_party/dr_libs/` remain under their original licenses.
