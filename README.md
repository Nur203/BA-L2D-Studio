# BA-L2D Studio

Cross-platform (**Windows 11 & Linux**) native Memorial Lobby Live2D / Spine 4.2 wallpaper player and studio manager.

## Architecture

- **`player/`** — Native C++20 Spine 4.2 wallpaper player built on **SDL3 GPU**:
  - **Windows**: `direct3d12` (23 DXIL shaders) for desktop wallpaper mode + `vulkan` (23 SPIR-V shaders) support.
  - **Linux**: `vulkan` (23 SPIR-V shaders) via `ba_l2d_linux`.
  - Features: 4× MSAA HDR 16F scene rendering, URP-parity post-processing (Panini, Chromatic Aberration, Depth of Field, Color Adjustments, Lift/Gamma/Gain), Bokeh & Glitter VFX layers, BA Click FX, Spine 4.2 TouchPhysics (headpat, eye-tracking, talk lock), Ogg Opus voice/BGM audio with lip-sync & subtitles, Eco Mode, and embedded Hybrid DevTools viewport mode (live IPC, slot isolation, 1:1 capture).
- **`studio/`** — **Shittim Chest Studio** library manager (Arona & Plana themes), character importer, Wallpaper Engine exporter, settings UI, live wallpaper host controller, and **Hybrid DevTools** (`studio/engine/` Vue + Vite UI paired with the native SDL3 GPU viewport for 1:1 Capture Preview JPG/GIF, 60 FPS timeline scrubbing, slot Isolate mode, and live config editing):
  - **Windows**: C++20 Win32 + WebView2 + Named Pipe IPC + portable build packager (`studio/scripts/package-portable.ps1`).
  - **Linux**: C++20 GTK4 + WebKitGTK 6.0 + Unix Domain Socket IPC + native `GtkFileDialog`.
- **`web-fx/`** — Spine 4.2 + Vue + Vite + PixiJS web template used for Wallpaper Engine export.

---

## Quick Start — Windows 11 (x64)

Requirements: Visual Studio 2022 (MSVC C++20), CMake 3.28+, Node.js 18+.

```powershell
# 1. Build Studio web engine (prod, studio & hybrid DevTools)
cd studio\engine
npm ci
npm run build
npm run build:studio
npm run build:hybrid

# 2. Build Native Player (Release x64)
cd ..\..\player
cmake --preset release
cmake --build --preset release

# 3. Build Shittim Chest Studio & run unit tests (Release x64)
cd ..\studio
cmake --preset release
cmake --build --preset release
.\build\Release\studio_tests.exe
```

Launch Studio:
```powershell
.\build\Release\BA-L2D-Studio.exe
```

### Portable Build (Windows)

To assemble a standalone portable folder and ZIP archive (`studio\release\BA-L2D-Studio-portable.zip`) bundling Studio, the native SDL3 GPU player, shaders, and web engine assets:

```powershell
cd studio
.\scripts\package-portable.ps1 -CreateZip
```

*(Pass `-SkipEngineBuild` if `studio\engine\dist*` bundles are already up to date.)*

---

## Quick Start — Linux (Ubuntu / Debian)

> **Note:** Native Linux hardware with Vulkan drivers (Intel, AMD, or NVIDIA) is recommended for full FPS testing.

1. Clone the repository and run the automated setup & build script:

```bash
git clone https://github.com/Nur203/BA-L2D-Studio.git
cd BA-L2D-Studio
bash scripts/setup_and_build_linux.sh
```

The script automatically:
- Installs build dependencies (`cmake`, `ninja-build`, `libgtk-4-dev`, `libwebkitgtk-6.0-dev`, `libvulkan-dev`, GStreamer audio plugins, `nodejs`, `npm`).
- Builds the Studio web engine (`studio/engine/dist`, `dist-studio`, and `dist-hybrid`).
- Downloads Linux DXC (`v1.8.2407`) to compile the 23 SPIR-V shaders.
- Compiles `ba_l2d_linux`, `BA-L2D-Studio`, and runs `studio_tests` + a Vulkan GPU smoke test.

2. Launch **Shittim Chest Studio**:

```bash
./studio/build-linux/BA-L2D-Studio
```

3. Or run the native Vulkan player directly on one of the included test wallpapers:

```bash
./player/build-linux/ba_l2d_linux --show-fps --char ./test-wallpapers/akaneunil2d
# or
./player/build-linux/ba_l2d_linux --show-fps --char ./test-wallpapers/maritrackl2d
```

Useful CLI flags for `ba_l2d_linux`:
- `--show-fps` — Show live FPS / frame-time HUD
- `--gpu dgpu` — Prefer discrete GPU (high performance)
- `--eco` — Enable Eco Mode (disables HDR 16F / 4× MSAA / CA / DOF)
- `--fps <N>` — Cap FPS (`0` = uncapped)
- `--smoke-test` — Run headless/windowed 30-frame Vulkan verification

---

## Setting Up Characters

Two ready-to-test sample wallpapers are included in **`test-wallpapers/`** (`akaneunil2d` and `maritrackl2d`).

In **Shittim Chest Studio → Settings → Projects folder**, select `./test-wallpapers` (or your own directory containing Blue Archive Memorial Lobby character folders compatible with Wallpaper Engine's `myprojects` layout).

---

## CI

GitHub Actions (`.github/workflows/linux-build.yml`) automatically verifies the Linux build (`ba_l2d_linux`, `BA-L2D-Studio`, and `studio_tests`) on every push.
