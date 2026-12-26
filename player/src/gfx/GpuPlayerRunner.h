#pragma once

#include <cstdint>
#include <filesystem>
#include <string>

namespace ba {

namespace platform {
class IIpcServer;
}

struct GpuRunnerOptions {
    std::filesystem::path charDir;
    std::filesystem::path templateDir;
    std::string ipcPipeName;
    platform::IIpcServer* externalIpc = nullptr;
    uint64_t studioHwnd = 0;
    uint64_t parentHwnd = 0;
    int viewportX = 0;
    int viewportY = 0;

    int width = 1280;
    int height = 720;
    int targetFps = 60;
    bool preferDiscreteGpu = false;
    bool skipIntro = false;
    bool ecoMode = false;
    bool muted = false;
    bool showFps = false;
    bool wallpaperMode = false;
    bool studioViewport = false;
    bool externalPolicy = false;
    bool disableClickFx = false;
    bool smokeTest = false;
    std::string gpuDriver; // empty = platform default (Win32 wallpaper -> direct3d12, else vulkan)
    std::string subtitleDisplayMode = "memorial"; // "bubble" or "memorial"

    bool hasScale = false;
    float scale = 0.8f;
    bool hasOffsetX = false;
    float offsetX = 0.0f;
    bool hasOffsetY = false;
    float offsetY = 50.0f;
    bool hasParallax = false;
    bool enableParallax = false;
    float parallaxStrength = 0.0f;
};

int runGpuPlayer(const GpuRunnerOptions& opt);

} // namespace ba
