#include "gfx/GpuPlayerRunner.h"
#include "ipc/UnixSocketServer.h"

#include <SDL3/SDL_hints.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace {

ba::GpuRunnerOptions parseLinuxArgs(int argc, char** argv) {
    ba::GpuRunnerOptions opt;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i] ? argv[i] : "";
        if ((arg == "--char" || arg == "-c") && i + 1 < argc) {
            opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[++i]));
        } else if (arg == "--wallpaper") {
            opt.wallpaperMode = true;
            if (i + 1 < argc && argv[i + 1] && argv[i + 1][0] != '-') {
                opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(argv[++i]));
            }
        } else if (arg == "--studio-viewport") {
            opt.studioViewport = true;
            opt.wallpaperMode = false;
        } else if ((arg == "--pipe" || arg == "--ipc") && i + 1 < argc) {
            opt.ipcPipeName = argv[++i];
        } else if (arg == "--external-policy") {
            opt.externalPolicy = true;
        } else if (arg == "--smoke-test") {
            opt.smokeTest = true;
            if (i + 1 < argc && argv[i + 1] && argv[i + 1][0] != '-') {
                char* endPtr = nullptr;
                const float v = std::strtof(argv[i + 1], &endPtr);
                if (endPtr && *endPtr == '\0' && v > 0.0f) {
                    ++i;
                }
            }
        } else if (arg == "--fps" && i + 1 < argc) {
            opt.targetFps = std::clamp(std::stoi(argv[++i]), 0, 240);
        } else if (arg == "--muted" && i + 1 < argc) {
            const std::string val = argv[++i];
            opt.muted = (val == "1" || val == "true" || val == "TRUE");
        } else if (arg == "--show-fps") {
            opt.showFps = true;
        } else if (arg == "--skip-intro") {
            opt.skipIntro = true;
        } else if (arg == "--eco") {
            opt.ecoMode = true;
        } else if (arg == "--gpu" && i + 1 < argc) {
            const std::string val = argv[++i];
            opt.preferDiscreteGpu = (val == "high" || val == "dgpu");
        } else if (arg == "--width" && i + 1 < argc) {
            opt.width = std::max(320, std::stoi(argv[++i]));
        } else if (arg == "--height" && i + 1 < argc) {
            opt.height = std::max(240, std::stoi(argv[++i]));
        } else if (arg == "--scale" && i + 1 < argc) {
            opt.hasScale = true;
            opt.scale = std::stof(argv[++i]);
        } else if (arg == "--offset-x" && i + 1 < argc) {
            opt.hasOffsetX = true;
            opt.offsetX = std::stof(argv[++i]);
        } else if (arg == "--offset-y" && i + 1 < argc) {
            opt.hasOffsetY = true;
            opt.offsetY = std::stof(argv[++i]);
        } else if (arg == "--parallax") {
            opt.hasParallax = true;
            opt.enableParallax = true;
        } else if (arg == "--parallax-strength" && i + 1 < argc) {
            opt.parallaxStrength = std::stof(argv[++i]);
        } else if (arg == "--renderer" && i + 1 < argc) {
            ++i; // Linux always uses SDL3 GPU (Vulkan)
        } else if (!arg.empty() && arg[0] != '-') {
            opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(arg.c_str()));
        }
    }
    return opt;
}

} // namespace

int main(int argc, char** argv) {
    ba::GpuRunnerOptions opt = parseLinuxArgs(argc, argv);

    if (opt.studioViewport) {
        opt.wallpaperMode = false;
    }

    if (opt.wallpaperMode) {
        SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    }

    ba::UnixSocketServer ipc;
    if (!opt.smokeTest && (!opt.ipcPipeName.empty() || opt.wallpaperMode || opt.studioViewport)) {
        const std::string sockPath = ba::UnixSocketServer::normalizeSocketPath(opt.ipcPipeName);
        if (ipc.start(sockPath)) {
            opt.externalIpc = &ipc;
            std::printf("[LinuxPlayer] IPC listening on %s\n", ipc.pipeNameUtf8().c_str());
            std::fflush(stdout);
        } else {
            std::fprintf(stderr, "[LinuxPlayer] Warning: failed to start UnixSocketServer on %s\n",
                         sockPath.c_str());
        }
    }

    const int rc = ba::runGpuPlayer(opt);
    ipc.stop();
    return rc;
}
