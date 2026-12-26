#pragma once

#include "gfx/D3D11Context.h"

#include <cstdint>
#include <filesystem>
#include <string>

namespace ba {

struct ShittimRunnerOptions {
    std::string theme = "arona";
    std::filesystem::path shittimDir;
    std::filesystem::path devtoolsJsonPath;
    bool wallpaperMode = false;
    int width = 1280;
    int height = 720;
    int targetFps = 30;
    bool vsync = true;
    bool muted = false;
    GpuPreference gpuPref = GpuPreference::MinimumPower;
    std::string ipcPipeName;
    uintptr_t studioHwnd = 0;
    bool externalPolicy = false;
    bool showSubtitles = true;
    bool clickFxEnabled = true;
    std::string subtitleDisplayMode = "bubble";
    std::string subtitleStyle = "comic";
    bool bgmEnabled = true;
    float bgmVolume = 0.35f;
    std::string bgmTrack = "aoharu";
};

int RunShittimWallpaper(const ShittimRunnerOptions& opts);

}  // namespace ba
