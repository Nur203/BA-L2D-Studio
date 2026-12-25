<div align="center">

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/shittim-logo-plana.svg">
  <source media="(prefers-color-scheme: light)" srcset="docs/shittim-logo-arona.svg">
  <img src="docs/shittim-logo-arona.svg" alt="Shittim Chest Studio" width="84" height="84">
</picture>

# Shittim Chest Studio

**Native Blue Archive Memorial Lobby live wallpaper player and studio for Windows 11.**

[What it does](#what-it-does) · [Getting started](#getting-started) · [Build from source](#build-from-source) · [Architecture](#architecture)

</div>

Shittim Chest Studio runs interactive Spine 4.2 Blue Archive Memorial Lobbies natively on your desktop without needing a browser engine running in the background. It pairs a hardware-accelerated SDL3 GPU wallpaper player with an interactive **Arona & Plana** classroom manager for browsing, customizing, importing, and previewing your lobbies.

> [!NOTE]
> **`v0.1.1` targets Windows 11 (x64).** Native Linux support is planned for **`v0.2.0`**.

<p align="center">
  <h4><em>Arona (Daytime)</em></h4>
  <img src="docs/screenshots/hero-arona.png" alt="Shittim Chest Studio — Arona (Daytime)" width="100%">
</p>

<p align="center">
  <h4><em>Plana (Nighttime)</em></h4>
  <img src="docs/screenshots/hero-plana.png" alt="Shittim Chest Studio — Plana (Nighttime)" width="100%">
</p>

---

## What it does

### Shittim Chest classroom with Arona & Plana

Switch between **Arona (Daytime)** and **Plana (Nighttime)** live Spine 4.2 classroom themes. Both react to headpats and talks with Ogg Opus voice lines, lip-sync, hologram transitions, selectable BGM tracks, customizable speech bubbles (comic & pill styles), and native D3D11 **Blue Archive Click FX** across the Studio interface. Press **`H`** (or click the eye icon) for **Clean Classroom Mode**, which smoothly slides the UI away so only the classroom stays on screen.

https://github.com/user-attachments/assets/43c19aa3-15fa-40bd-b007-441432144060

### Native desktop wallpapers

Wallpapers render directly through **Direct3D 12** or **Vulkan** via SDL3 GPU with 4× MSAA HDR 16F, URP-parity post-processing (Panini, Chromatic Aberration, Depth of Field, Color Adjustments, Lift/Gamma/Gain), Bokeh & Glitter VFX, Blue Archive Click FX, and Spine 4.2 TouchPhysics (headpat, eye-tracking, talk lock). Parallel PNG atlas pre-decoding keeps character loading snappy, and **Eco Mode** lets you dial back post-processing on integrated GPUs.

https://github.com/user-attachments/assets/a7552786-1398-4ce1-aeff-ed988fb654d8

### Stays out of your way

Opening Shittim Chest in fullscreen (`F11`) automatically pauses the desktop wallpaper and resumes it the moment you hide back to the system tray (without overriding manual pauses). When hidden to the tray, Studio tears down its WebView2 UI (**Zero-RAM tray mode**) and restores it cleanly when reopened, while single-instance handling focuses the existing window instead of spawning duplicates. Built-in playback policies can pause, mute, or stop the wallpaper when other apps go fullscreen, maximize, play audio, when the display sleeps, or on laptop battery.

You can launch automatically at Windows logon (`--startup`) with three startup modes (*restore last wallpaper silently in tray*, *open Shittim Chest*, or *both*), plus an optional **High Priority** Task Scheduler mode to bypass Windows' default startup delay.

### One-click import & 66 Curated Presets

Import Memorial Lobbies directly inside Studio without manual config hunting:
- **One-click Download tools** automatically fetches the latest official `BAAD`, `BAAX`, and `AssetStudio.CLI` releases.
- **66 Curated Presets** come bundled with pre-tuned `info.json`, post-processing, Bokeh/Glitter masks, subtitles, and `preview.gif` thumbnails (no proprietary Spine `.skel`/`.atlas`/texture or voice files are bundled—assets are extracted locally via `BAAD` + `AssetStudio.CLI`).
- **Download all presets** lets you batch-import the entire curated library with a live progress bar, automatic skip for already-installed characters, and a **Stop** control.
- **In-app Updates & Preset Sync** (Settings → General → **Updates**): incrementally sync newly added curated presets via SHA-256 manifest, and check/install new app releases directly from GitHub with mandatory SHA-256 verification.
- Offline `.bundle` and raw Spine folder imports are also supported, along with Wallpaper Engine export (`web-fx/`) and batch engine updates via **Settings → General → Update all**.

### Hybrid DevTools

Preview and tune characters inside an embedded native SDL3 GPU viewport paired with a live Vue/Vite DevTools interface: 1:1 Capture Preview (JPG/GIF), 60 FPS timeline scrubbing, Bokeh & Glitter mask painting, hitbox and framing adjustments, slot isolation, and live JSON config editing.

![Hybrid DevTools](docs/screenshots/devtools.png)

---

## Getting started

### Windows 11 (x64 portable)

1. Download **`Shittim-Chest-Studio-portable.zip`** from the **Releases** page and extract it anywhere.
2. Run **`Shittim-Chest-Studio.exe`**.
3. Click **Import character** → **Download tools** to automatically fetch `BAAD`, `BAAX`, and `AssetStudio.CLI`.
4. Pick a character from **Curated preset** (or click **Download all presets**) and click **Extract and import**, then right-click the card and choose **Use as wallpaper**.

*(Optional: if you already have a Wallpaper Engine `myprojects` folder, add it under **Settings → General → Library Folders**.)*

<!-- Setup walkthrough video: drag & drop tutorial-setup-privacy-hd.mp4 here in the GitHub editor -->

### Useful shortcuts

- **`F11`** — Toggle fullscreen (automatically pauses desktop wallpaper while visible)
- **`H`** — Toggle Clean Classroom Mode (hide/show UI)
- **`Alt + D`** — Open Shittim Chest DevTools
- **`Esc`** — Exit Clean Classroom Mode or return to Lobbies

---

## Build from source

### Windows 11 (x64)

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

To assemble a standalone portable folder, ZIP, and SHA-256 checksum (`studio\release\Shittim-Chest-Studio-portable.zip` + `.sha256`):

```powershell
cd studio
.\scripts\package-portable.ps1 -CreateZip
```

*(Pass `-SkipEngineBuild` if `studio\engine\dist*` bundles are already up to date.)*

---

## Architecture

- **`player/`** — Native C++20 SDL3 GPU wallpaper player (`ba_l2d_windows`).
- **`studio/`** — Shittim Chest Studio desktop app (Win32 + WebView2).
- **`studio/engine/`** — Vue + Vite frontend bundles (`dist`, `dist-studio`, `dist-hybrid`) for the web engine and Hybrid DevTools.
- **`presets/`** — 66 curated character preset configs, VFX masks, subtitles, and `preview.gif` thumbnails (`index.json`).
- **`web-fx/`** — Spine 4.2 + Vue + Vite + PixiJS web template used for Wallpaper Engine export.

---

## Credits & Disclaimer

- **Original Memorial Lobby Foundation**: [Sonogami-Rinne/InteractiveBlueArchiveMemorialLobby](https://github.com/Sonogami-Rinne/InteractiveBlueArchiveMemorialLobby)
- **Blue Archive Click FX (`ba-click-fx`)**: [CialloKing/ba-click-fx](https://github.com/CialloKing/ba-click-fx) — native C++/D3D11 ports in `player/src/third_party/bafx/` and `studio/src/StudioClickFxOverlay.*` (licensed under **GNU GPL v2**, see `player/src/third_party/bafx/LICENSE`), plus Canvas2D integration in `web-fx/` and Studio.
- **Third-Party Extraction Tools**: Optional one-click setup downloads official upstream releases of `BAAD`, `BAAX`, and `AssetStudio.CLI` directly from their respective repositories.
- **Asset Disclaimer**: All *Blue Archive* characters, artwork, audio, and Spine data belong to **Nexon Games** and **Yostar**. This is a non-commercial fan project; curated presets do not redistribute proprietary Spine `.skel`/`.atlas`/texture or character voice files.

---

## Development note

Parts of this project were built with AI-assisted coding and debugging, with all features, builds, and behavior tested and curated manually on real hardware.
