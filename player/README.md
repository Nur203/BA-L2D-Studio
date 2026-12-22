# BA-L2D-Windows

Native Windows Blue Archive Memorial Lobby engine built with **C++20**, official **`spine-cpp` 4.2**, **SDL3**, **DirectX 11**, **Dear ImGui**, **nlohmann/json**, **stb**, and **miniaudio**.

Designed to read the exact same character folder format (`info.json`, `playRule.json`, `*.skel`, `*.atlas`, `*.png`, `bgm/`) used by `BA-MemorialLobby-FX` while preferring the integrated GPU (`DXGI_GPU_PREFERENCE_MINIMUM_POWER`) so the discrete GPU stays at 0%.

## Prerequisites (Windows x64)
- **Visual Studio 2022 Build Tools** (Desktop development with C++ / MSVC)
- **CMake 3.24+**
- **Git** (used by CMake `FetchContent` on first configure)

Install CMake + VS 2022 Build Tools automatically via `winget`:
```powershell
.\scripts\setup-toolchain.ps1
```
Restart your terminal after installation.

## Build (Milestone 1 — POC Viewer)
```powershell
cmake --preset release
cmake --build --preset release
```

## Run
By default, the viewer loads `C:\Users\nanaf\OneDrive\Dokumente\BA-MemorialLobby-FX\public` if `--char` is omitted:
```powershell
.\build\release\Release\ba_l2d_windows.exe
```

Specify a custom character folder or options:
```powershell
.\build\release\Release\ba_l2d_windows.exe --char "C:\Users\nanaf\OneDrive\Dokumente\BA-MemorialLobby-FX\public" --gpu igpu --vsync 1
```

### CLI Flags
- `--char <path>` / `-c <path>`: Path to a character folder containing `info.json`, `*.skel`, `*.atlas`, `*.png`, and `bgm/`.
- `--gpu igpu|dgpu`: `igpu` (default, `DXGI_GPU_PREFERENCE_MINIMUM_POWER`) or `dgpu` (`DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE`).
- `--vsync 1|0`: Enable or disable VSync (default `1`).
- `--skip-intro`: Start directly on `Idle_01` instead of `Start_Idle_01`.

### Controls
- **F1**: Toggle Benchmark / Debug HUD
- **Space**: Pause / Resume animation
- **Right / Middle Mouse Drag**: Pan camera
- **Mouse Wheel**: Zoom camera
- **R**: Reset camera fit
