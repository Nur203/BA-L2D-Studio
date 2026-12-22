#pragma once

#include "platform/IWallpaperHost.h"

#include <windows.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace ba {

enum class DesktopAttachMode {
    Detached,
    Win11_24H2_Progman,
    Legacy_WorkerW
};

struct WallpaperHostCallbacks {
    std::function<void(float x, float y)> onPointerDown;
    std::function<void(float x, float y, bool leftDown)> onPointerMove;
    std::function<void(float x, float y)> onPointerUp;
    std::function<void(float x, float y, double timestampSec)> onPointerDownTimed;
    std::function<void(float x, float y, bool leftDown, double timestampSec)> onPointerMoveTimed;
    std::function<void(float x, float y, double timestampSec)> onPointerUpTimed;
    std::function<void()> onPointerCancel;
    std::function<void(bool paused)> onEffectivePauseChanged;
    std::function<void(uint32_t w, uint32_t h)> onResize;
    std::function<void()> onQuit;
};

class WallpaperHost : public platform::IWallpaperHost {
public:
    WallpaperHost() = default;
    ~WallpaperHost() override;

    WallpaperHost(const WallpaperHost&) = delete;
    WallpaperHost& operator=(const WallpaperHost&) = delete;

    bool start(HINSTANCE hInstance,
               HWND studioHwnd,
               const WallpaperHostCallbacks& cbs,
               bool installMouseHook = true);
    void stop() override;

    void setManualPaused(bool paused) override;
    void setSessionLockedForTest(bool locked) override;
    void setTargetFpsHint(int fps) override;
    void setAutoPauseEnabled(bool enabled) override;
    void checkFullscreenAutoPause() override;

    static bool shouldAutoPauseForWindow(HWND fg, HWND selfHwnd, HWND studioHwnd, const RECT& monitorRect);
    static const char* attachModeToString(DesktopAttachMode mode);

    bool isRunning() const override { return m_running.load(std::memory_order_acquire); }
    bool isManualPaused() const override { return m_manualPaused; }
    bool isAutoPaused() const override { return m_autoPaused; }
    bool isSessionLocked() const override { return m_sessionLocked; }
    bool isEffectivelyPaused() const override { return m_manualPaused || m_autoPaused || m_sessionLocked; }
    bool hasMouseHook() const override { return m_hookActive.load(std::memory_order_acquire); }

    HWND hwnd() const { return m_hwnd; }
    HWND attachedParent() const { return m_attachedParent; }
    HWND defViewHwnd() const { return m_defView; }
    DesktopAttachMode attachMode() const { return m_attachMode; }
    const char* attachModeName() const override { return attachModeToString(m_attachMode); }
    const RECT& monitorRect() const { return m_monitorRect; }
    uint32_t width() const override { return m_monitorRect.right > m_monitorRect.left ? static_cast<uint32_t>(m_monitorRect.right - m_monitorRect.left) : 0u; }
    uint32_t height() const override { return m_monitorRect.bottom > m_monitorRect.top ? static_cast<uint32_t>(m_monitorRect.bottom - m_monitorRect.top) : 0u; }

private:
    struct QueuedMouseEvent {
        WPARAM wp = 0;
        int screenX = 0;
        int screenY = 0;
        double timestampSec = 0.0;
    };

    static LRESULT CALLBACK wndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK mouseHookProc(int nCode, WPARAM wp, LPARAM lp);

    bool attachToDesktop();
    void queryPrimaryMonitor();
    void applyEffectivePause();
    void drainMouseQueue();
    void handleMouseMessage(WPARAM wp, int screenX, int screenY, double timestampSec);
    bool isPointOnDesktop(POINT pt) const;
    double nowQpcSec() const;

    static WallpaperHost* s_activeInstance;

    WallpaperHostCallbacks m_cbs;
    std::atomic<bool> m_running{false};
    bool m_autoPauseEnabled = true;
    bool m_manualPaused = false;
    bool m_autoPaused = false;
    bool m_sessionLocked = false;
    bool m_lastEffectivePaused = false;
    std::atomic<bool> m_effectivePausedAtomic{false};
    bool m_draggingOnDesktop = false;
    ULONGLONG m_lastMoveTick = 0;
    std::atomic<ULONGLONG> m_moveThrottleMs{16};
    LARGE_INTEGER m_qpcFreq{};
    std::atomic<bool> m_hookButtonDown{false};
    std::atomic<bool> m_mouseWakePosted{false};
    std::atomic<bool> m_hookActive{false};
    std::thread m_hookThread;
    DWORD m_hookThreadId = 0;
    std::mutex m_mouseQueueMutex;
    std::vector<QueuedMouseEvent> m_mouseQueue;

    HWND m_hwnd = nullptr;
    HWND m_studioHwnd = nullptr;
    HWND m_attachedParent = nullptr;
    HWND m_defView = nullptr;
    DesktopAttachMode m_attachMode = DesktopAttachMode::Detached;
    RECT m_monitorRect{};
};

} // namespace ba
