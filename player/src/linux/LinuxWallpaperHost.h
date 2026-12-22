#pragma once

#include <SDL3/SDL_video.h>

namespace ba {

class LinuxWallpaperHost {
public:
    LinuxWallpaperHost() = default;
    ~LinuxWallpaperHost();

    LinuxWallpaperHost(const LinuxWallpaperHost&) = delete;
    LinuxWallpaperHost& operator=(const LinuxWallpaperHost&) = delete;

    bool attach(SDL_Window* window);
    void shutdown();

    bool isAttached() const { return m_attached; }
    const char* attachModeName() const { return m_attachModeName; }

private:
#ifndef _WIN32
    bool attachX11(SDL_Window* window);
    bool attachWayland(SDL_Window* window);
#endif

    bool m_attached = false;
    const char* m_attachModeName = "Detached";

    void* m_x11Lib = nullptr;
    void* m_wlRegistry = nullptr;
    void* m_wlLayerShell = nullptr;
    void* m_wlLayerSurface = nullptr;
};

} // namespace ba
