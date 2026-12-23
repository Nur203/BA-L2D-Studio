#include "linux/LinuxWallpaperHost.h"

#ifndef _WIN32
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>

#ifdef BA_HAVE_WLR_LAYER_SHELL
#include <wayland-client.h>
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#endif
#endif

namespace ba {

LinuxWallpaperHost::~LinuxWallpaperHost() {
    shutdown();
}

bool LinuxWallpaperHost::attach(SDL_Window* window) {
    shutdown();
    if (!window) return false;
#ifndef _WIN32
    const char* driver = SDL_GetCurrentVideoDriver();
    if (!driver) return false;
    if (std::strcmp(driver, "x11") == 0) {
        return attachX11(window);
    }
    if (std::strcmp(driver, "wayland") == 0) {
        return attachWayland(window);
    }
    std::fprintf(stderr, "[LinuxWallpaperHost] Unsupported video driver '%s'; using windowed fallback.\n", driver);
#else
    (void)window;
#endif
    return false;
}

void LinuxWallpaperHost::shutdown() {
#ifndef _WIN32
#ifdef BA_HAVE_WLR_LAYER_SHELL
    if (m_wlLayerSurface) {
        zwlr_layer_surface_v1_destroy(static_cast<zwlr_layer_surface_v1*>(m_wlLayerSurface));
        m_wlLayerSurface = nullptr;
    }
    if (m_wlLayerShell) {
        zwlr_layer_shell_v1_destroy(static_cast<zwlr_layer_shell_v1*>(m_wlLayerShell));
        m_wlLayerShell = nullptr;
    }
    if (m_wlRegistry) {
        wl_registry_destroy(static_cast<wl_registry*>(m_wlRegistry));
        m_wlRegistry = nullptr;
    }
#endif
    if (m_x11Lib) {
        ::dlclose(m_x11Lib);
        m_x11Lib = nullptr;
    }
#endif
    m_attached = false;
    m_attachModeName = "Detached";
}

#ifndef _WIN32
bool LinuxWallpaperHost::attachX11(SDL_Window* window) {
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    void* display = SDL_GetPointerProperty(props, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr);
    const unsigned long xwin = static_cast<unsigned long>(
        SDL_GetNumberProperty(props, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
    if (!display || xwin == 0) {
        std::fprintf(stderr, "[LinuxWallpaperHost] X11 display/window handle unavailable.\n");
        return false;
    }

    m_x11Lib = ::dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (!m_x11Lib) {
        std::fprintf(stderr, "[LinuxWallpaperHost] dlopen(libX11.so.6) failed: %s\n", ::dlerror());
        return false;
    }

    using Atom = unsigned long;
    using Window = unsigned long;
    using XInternAtomFn = Atom (*)(void*, const char*, int);
    using XChangePropertyFn = int (*)(void*, Window, Atom, Atom, int, int, const unsigned char*, int);
    using XDefaultRootWindowFn = Window (*)(void*);
    using XLowerWindowFn = int (*)(void*, Window);
    using XFlushFn = int (*)(void*);

    struct XClientMessageEventCompat {
        int type;
        unsigned long serial;
        int send_event;
        void* display;
        Window window;
        Atom message_type;
        int format;
        long data[5];
    };
    using XSendEventFn = int (*)(void*, Window, int, long, void*);

    auto pXInternAtom = reinterpret_cast<XInternAtomFn>(::dlsym(m_x11Lib, "XInternAtom"));
    auto pXChangeProperty = reinterpret_cast<XChangePropertyFn>(::dlsym(m_x11Lib, "XChangeProperty"));
    auto pXDefaultRootWindow = reinterpret_cast<XDefaultRootWindowFn>(::dlsym(m_x11Lib, "XDefaultRootWindow"));
    auto pXSendEvent = reinterpret_cast<XSendEventFn>(::dlsym(m_x11Lib, "XSendEvent"));
    auto pXLowerWindow = reinterpret_cast<XLowerWindowFn>(::dlsym(m_x11Lib, "XLowerWindow"));
    auto pXFlush = reinterpret_cast<XFlushFn>(::dlsym(m_x11Lib, "XFlush"));

    if (!pXInternAtom || !pXChangeProperty || !pXDefaultRootWindow || !pXSendEvent || !pXLowerWindow || !pXFlush) {
        std::fprintf(stderr, "[LinuxWallpaperHost] Failed to resolve libX11 symbols.\n");
        shutdown();
        return false;
    }

    constexpr Atom kXaAtom = 4;
    constexpr int kPropModeReplace = 0;
    constexpr int kClientMessage = 33;
    constexpr long kSubstructureRedirectMask = (1L << 20);
    constexpr long kSubstructureNotifyMask = (1L << 19);

    const Atom wmType = pXInternAtom(display, "_NET_WM_WINDOW_TYPE", 0);
    const Atom wmTypeDesktop = pXInternAtom(display, "_NET_WM_WINDOW_TYPE_DESKTOP", 0);
    pXChangeProperty(display, xwin, wmType, kXaAtom, 32, kPropModeReplace,
                     reinterpret_cast<const unsigned char*>(&wmTypeDesktop), 1);

    const Atom wmState = pXInternAtom(display, "_NET_WM_STATE", 0);
    const Atom states[4] = {
        pXInternAtom(display, "_NET_WM_STATE_BELOW", 0),
        pXInternAtom(display, "_NET_WM_STATE_STICKY", 0),
        pXInternAtom(display, "_NET_WM_STATE_SKIP_TASKBAR", 0),
        pXInternAtom(display, "_NET_WM_STATE_SKIP_PAGER", 0),
    };
    pXChangeProperty(display, xwin, wmState, kXaAtom, 32, kPropModeReplace,
                     reinterpret_cast<const unsigned char*>(states), 4);

    const Window root = pXDefaultRootWindow(display);
    for (int i = 0; i < 4; i += 2) {
        XClientMessageEventCompat ev{};
        ev.type = kClientMessage;
        ev.window = xwin;
        ev.message_type = wmState;
        ev.format = 32;
        ev.data[0] = 1; // _NET_WM_STATE_ADD
        ev.data[1] = static_cast<long>(states[i]);
        ev.data[2] = static_cast<long>(states[i + 1]);
        ev.data[3] = 1;
        pXSendEvent(display, root, 0, kSubstructureRedirectMask | kSubstructureNotifyMask, &ev);
    }

    SDL_SetWindowBordered(window, false);
    SDL_Rect bounds{};
    if (SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &bounds) && bounds.w > 0 && bounds.h > 0) {
        SDL_SetWindowPosition(window, bounds.x, bounds.y);
        SDL_SetWindowSize(window, bounds.w, bounds.h);
    }
    pXLowerWindow(display, xwin);
    pXFlush(display);

    m_attached = true;
    m_attachModeName = "X11_Desktop";
    return true;
}

bool LinuxWallpaperHost::attachWayland(SDL_Window* window) {
#ifdef BA_HAVE_WLR_LAYER_SHELL
    const SDL_PropertiesID props = SDL_GetWindowProperties(window);
    auto* display = static_cast<wl_display*>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER, nullptr));
    auto* surface = static_cast<wl_surface*>(
        SDL_GetPointerProperty(props, SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));

    if (display && surface) {
        struct BindCtx {
            zwlr_layer_shell_v1* shell = nullptr;
        } ctx;

        static const wl_registry_listener kRegListener = {
            [](void* data, wl_registry* reg, uint32_t name, const char* iface, uint32_t version) {
                auto* c = static_cast<BindCtx*>(data);
                if (std::strcmp(iface, zwlr_layer_shell_v1_interface.name) == 0) {
                    const uint32_t bindVer = version < 4u ? version : 4u;
                    c->shell = static_cast<zwlr_layer_shell_v1*>(
                        wl_registry_bind(reg, name, &zwlr_layer_shell_v1_interface, bindVer));
                }
            },
            [](void*, wl_registry*, uint32_t) {}
        };

        wl_registry* registry = wl_display_get_registry(display);
        if (registry) {
            wl_registry_add_listener(registry, &kRegListener, &ctx);
            wl_display_roundtrip(display);
            wl_registry_destroy(registry);
        }

        if (ctx.shell) {
            m_wlLayerShell = ctx.shell;
            zwlr_layer_surface_v1* layerSurf = zwlr_layer_shell_v1_get_layer_surface(
                ctx.shell, surface, nullptr, ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, "ba-l2d-wallpaper");
            if (layerSurf) {
                static const zwlr_layer_surface_v1_listener kSurfListener = {
                    [](void*, zwlr_layer_surface_v1* ls, uint32_t serial, uint32_t, uint32_t) {
                        zwlr_layer_surface_v1_ack_configure(ls, serial);
                    },
                    [](void*, zwlr_layer_surface_v1*) {}
                };
                zwlr_layer_surface_v1_set_anchor(
                    layerSurf,
                    ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
                    ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
                    ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
                    ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
                zwlr_layer_surface_v1_set_exclusive_zone(layerSurf, -1);
                zwlr_layer_surface_v1_set_keyboard_interactivity(
                    layerSurf, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_NONE);
                zwlr_layer_surface_v1_add_listener(layerSurf, &kSurfListener, nullptr);
                wl_surface_commit(surface);
                wl_display_roundtrip(display);

                m_wlLayerSurface = layerSurf;
                m_attached = true;
                m_attachModeName = "Wayland_LayerShell";
                return true;
            }
        }
    }
#endif
    std::fprintf(stderr,
                 "[LinuxWallpaperHost] Wayland wlr-layer-shell unavailable; falling back to borderless fullscreen.\n");
    SDL_SetWindowBordered(window, false);
    SDL_SetWindowFullscreen(window, true);
    m_attached = true;
    m_attachModeName = "Wayland_Borderless";
    return true;
}
#endif

} // namespace ba
