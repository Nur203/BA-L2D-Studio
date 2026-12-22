#include "win/WallpaperHost.h"

#include <dwmapi.h>
#include <windowsx.h>
#include <wtsapi32.h>

#include <string>

namespace ba {

namespace {

constexpr UINT WM_APP_MOUSE = WM_APP + 1;
constexpr UINT_PTR kTimerAutoPause = 1;
constexpr wchar_t kWallpaperWndClass[] = L"BAL2DWindowsWallpaperWnd";

std::wstring getWndClass(HWND hwnd) {
    wchar_t cls[128]{};
    if (!hwnd || !GetClassNameW(hwnd, cls, 128)) return {};
    return cls;
}

HWND findLegacyWorkerW() {
    HWND worker = nullptr;
    EnumWindows(
        [](HWND top, LPARAM lp) -> BOOL {
            if (FindWindowExW(top, nullptr, L"SHELLDLL_DefView", nullptr)) {
                HWND w = FindWindowExW(nullptr, top, L"WorkerW", nullptr);
                if (w) {
                    *reinterpret_cast<HWND*>(lp) = w;
                    return FALSE;
                }
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&worker));
    return worker;
}

} // namespace

WallpaperHost* WallpaperHost::s_activeInstance = nullptr;

WallpaperHost::~WallpaperHost() {
    stop();
}

const char* WallpaperHost::attachModeToString(DesktopAttachMode mode) {
    switch (mode) {
    case DesktopAttachMode::Win11_24H2_Progman: return "Win11_24H2_Progman";
    case DesktopAttachMode::Legacy_WorkerW:     return "Legacy_WorkerW";
    case DesktopAttachMode::Detached:           return "Detached";
    }
    return "Detached";
}

void WallpaperHost::queryPrimaryMonitor() {
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    HMONITOR mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (GetMonitorInfoW(mon, &mi)) {
        m_monitorRect = mi.rcMonitor;
    } else {
        m_monitorRect = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
    }
}

bool WallpaperHost::start(HINSTANCE hInstance,
                          HWND studioHwnd,
                          const WallpaperHostCallbacks& cbs,
                          bool installMouseHook) {
    if (m_running.load(std::memory_order_acquire)) stop();

    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    QueryPerformanceFrequency(&m_qpcFreq);
    m_cbs = cbs;
    m_studioHwnd = studioHwnd;
    m_manualPaused = false;
    m_autoPaused = false;
    m_sessionLocked = false;
    m_lastEffectivePaused = false;
    m_effectivePausedAtomic.store(false, std::memory_order_release);
    m_draggingOnDesktop = false;
    m_hookButtonDown.store(false, std::memory_order_relaxed);
    m_mouseWakePosted.store(false, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(m_mouseQueueMutex);
        m_mouseQueue.clear();
    }
    m_attachMode = DesktopAttachMode::Detached;
    m_attachedParent = nullptr;
    m_defView = nullptr;

    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.hInstance = hInstance;
        wc.lpszClassName = kWallpaperWndClass;
        wc.lpfnWndProc = &WallpaperHost::wndProcStatic;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        RegisterClassExW(&wc);
        registered = true;
    }

    queryPrimaryMonitor();
    const int w = static_cast<int>(width());
    const int h = static_cast<int>(height());

    m_hwnd = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
        kWallpaperWndClass, L"",
        WS_POPUP,
        m_monitorRect.left, m_monitorRect.top, w, h,
        nullptr, nullptr, hInstance, this);
    if (!m_hwnd) return false;

    attachToDesktop();
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);

    WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);
    SetTimer(m_hwnd, kTimerAutoPause, 500, nullptr);

    s_activeInstance = this;
    m_running.store(true, std::memory_order_release);
    if (installMouseHook) {
        // Dedicated high-priority message-pump thread for WH_MOUSE_LL so OS mouse
        // polling is 100% decoupled from wallpaper FPS, Present(1), and paceFrame().
        HANDLE readyEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        m_hookThread = std::thread([this, hInstance, readyEvt]() {
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
            m_hookThreadId = GetCurrentThreadId();
            MSG msg{};
            PeekMessageW(&msg, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
            HHOOK hook = SetWindowsHookExW(WH_MOUSE_LL, &WallpaperHost::mouseHookProc, hInstance, 0);
            m_hookActive.store(hook != nullptr, std::memory_order_release);
            if (readyEvt) SetEvent(readyEvt);
            if (hook) {
                while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                    TranslateMessage(&msg);
                    DispatchMessageW(&msg);
                }
                UnhookWindowsHookEx(hook);
            }
            m_hookActive.store(false, std::memory_order_release);
        });
        if (readyEvt) {
            WaitForSingleObject(readyEvt, 2000);
            CloseHandle(readyEvt);
        }
    }

    checkFullscreenAutoPause();
    return true;
}

void WallpaperHost::stop() {
    if (!m_running.load(std::memory_order_acquire) && !m_hwnd && !m_hookThread.joinable()) return;
    m_running.store(false, std::memory_order_release);
    m_hookButtonDown.store(false, std::memory_order_relaxed);
    m_mouseWakePosted.store(false, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(m_mouseQueueMutex);
        m_mouseQueue.clear();
    }

    if (m_hookThread.joinable()) {
        if (m_hookThreadId != 0) {
            PostThreadMessageW(m_hookThreadId, WM_QUIT, 0, 0);
        }
        m_hookThread.join();
        m_hookThreadId = 0;
    }
    m_hookActive.store(false, std::memory_order_release);
    if (s_activeInstance == this) s_activeInstance = nullptr;

    HWND progmanToRefresh = nullptr;
    if (m_hwnd) {
        KillTimer(m_hwnd, kTimerAutoPause);
        WTSUnRegisterSessionNotification(m_hwnd);
        if (m_attachedParent) {
            progmanToRefresh = m_attachedParent;
            ShowWindow(m_hwnd, SW_HIDE);
            SetParent(m_hwnd, nullptr);
        }
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }

    if (progmanToRefresh && IsWindow(progmanToRefresh)) {
        InvalidateRect(progmanToRefresh, nullptr, TRUE);
        RedrawWindow(progmanToRefresh, nullptr, nullptr, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
    }

    m_attachedParent = nullptr;
    m_defView = nullptr;
    m_attachMode = DesktopAttachMode::Detached;
    m_draggingOnDesktop = false;
}

bool WallpaperHost::attachToDesktop() {
    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return false;

    DWORD_PTR result = 0;
    SendMessageTimeoutW(progman, 0x052C, 0x0D, 0x01, SMTO_NORMAL, 1000, &result);
    SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &result);

    const int w = static_cast<int>(width());
    const int h = static_cast<int>(height());

    // Win 11 24H2+: SHELLDLL_DefView is a direct child of Progman.
    HWND defView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    if (defView) {
        POINT origin{m_monitorRect.left, m_monitorRect.top};
        ScreenToClient(progman, &origin);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
        SetParent(m_hwnd, progman);
        SetWindowPos(m_hwnd, defView, origin.x, origin.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        HWND workerW = FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
        while (workerW) {
            if (workerW != m_hwnd) {
                SetWindowPos(workerW, m_hwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
            workerW = FindWindowExW(progman, workerW, L"WorkerW", nullptr);
        }
        m_attachedParent = progman;
        m_defView = defView;
        m_attachMode = DesktopAttachMode::Win11_24H2_Progman;
        return true;
    }

    // Legacy Win 10 / pre-24H2 Win 11: top-level WorkerW behind SHELLDLL_DefView.
    HWND worker = findLegacyWorkerW();
    if (worker) {
        POINT origin{m_monitorRect.left, m_monitorRect.top};
        ScreenToClient(worker, &origin);
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
        SetParent(m_hwnd, worker);
        SetWindowPos(m_hwnd, HWND_TOP, origin.x, origin.y, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        m_attachedParent = worker;
        m_defView = nullptr;
        m_attachMode = DesktopAttachMode::Legacy_WorkerW;
        return true;
    }

    return false;
}

void WallpaperHost::setManualPaused(bool paused) {
    m_manualPaused = paused;
    applyEffectivePause();
}

void WallpaperHost::setSessionLockedForTest(bool locked) {
    m_sessionLocked = locked;
    applyEffectivePause();
}

void WallpaperHost::setTargetFpsHint(int fps) {
    m_moveThrottleMs.store((fps > 60 || fps == 0) ? 7u : 16u, std::memory_order_relaxed);
}

void WallpaperHost::setAutoPauseEnabled(bool enabled) {
    m_autoPauseEnabled = enabled;
    if (!enabled) {
        m_autoPaused = false;
        applyEffectivePause();
    } else {
        checkFullscreenAutoPause();
    }
}

void WallpaperHost::applyEffectivePause() {
    const bool eff = isEffectivelyPaused();
    m_effectivePausedAtomic.store(eff, std::memory_order_release);
    if (eff == m_lastEffectivePaused) return;
    m_lastEffectivePaused = eff;
    if (eff && m_draggingOnDesktop) {
        m_draggingOnDesktop = false;
        if (m_cbs.onPointerCancel) m_cbs.onPointerCancel();
    }
    if (m_cbs.onEffectivePauseChanged) m_cbs.onEffectivePauseChanged(eff);
}

bool WallpaperHost::shouldAutoPauseForWindow(HWND fg, HWND selfHwnd, HWND studioHwnd, const RECT& monitorRect) {
    if (!fg || fg == selfHwnd || fg == studioHwnd || !IsWindowVisible(fg) || IsIconic(fg)) {
        return false;
    }
    DWORD cloaked = 0;
    if (SUCCEEDED(DwmGetWindowAttribute(fg, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0) {
        return false;
    }
    const std::wstring cls = getWndClass(fg);
    if (cls == L"Progman" || cls == L"WorkerW" || cls == L"Shell_TrayWnd" || cls == L"Shell_SecondaryTrayWnd") {
        return false;
    }
    HMONITOR fgMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    HMONITOR wpMon = MonitorFromPoint({monitorRect.left + 1, monitorRect.top + 1}, MONITOR_DEFAULTTONEAREST);
    if (fgMon != wpMon) return false;
    if (IsZoomed(fg)) return true;

    RECT r{};
    if (GetWindowRect(fg, &r)) {
        RECT inter{};
        if (IntersectRect(&inter, &r, &monitorRect)) {
            const double monArea = static_cast<double>(monitorRect.right - monitorRect.left) *
                                   static_cast<double>(monitorRect.bottom - monitorRect.top);
            const double intArea = static_cast<double>(inter.right - inter.left) *
                                   static_cast<double>(inter.bottom - inter.top);
            if (monArea > 0.0 && (intArea / monArea) >= 0.98) return true;
        }
    }
    return false;
}

void WallpaperHost::checkFullscreenAutoPause() {
    if (!m_autoPauseEnabled) {
        m_autoPaused = false;
        applyEffectivePause();
        return;
    }
    m_autoPaused = shouldAutoPauseForWindow(GetForegroundWindow(), m_hwnd, m_studioHwnd, m_monitorRect);
    applyEffectivePause();
}

bool WallpaperHost::isPointOnDesktop(POINT pt) const {
    HWND hit = WindowFromPoint(pt);
    if (!hit) return false;
    if (hit == m_hwnd || IsChild(m_hwnd, hit)) return true;
    const std::wstring cls = getWndClass(hit);
    return cls == L"SysListView32" || cls == L"SHELLDLL_DefView" ||
           cls == L"Progman" || cls == L"WorkerW";
}

double WallpaperHost::nowQpcSec() const {
    if (m_qpcFreq.QuadPart <= 0) return 0.0;
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart) / static_cast<double>(m_qpcFreq.QuadPart);
}

void WallpaperHost::drainMouseQueue() {
    std::vector<QueuedMouseEvent> batch;
    {
        std::lock_guard<std::mutex> lock(m_mouseQueueMutex);
        batch.swap(m_mouseQueue);
        m_mouseWakePosted.store(false, std::memory_order_release);
    }
    for (const auto& ev : batch) {
        handleMouseMessage(ev.wp, ev.screenX, ev.screenY, ev.timestampSec);
    }
}

void WallpaperHost::handleMouseMessage(WPARAM wp, int screenX, int screenY, double timestampSec) {
    if (isEffectivelyPaused()) return;
    const POINT pt{screenX, screenY};
    const float lx = static_cast<float>(screenX - m_monitorRect.left);
    const float ly = static_cast<float>(screenY - m_monitorRect.top);

    if (wp == WM_LBUTTONDOWN) {
        if (!isPointOnDesktop(pt)) return;
        m_draggingOnDesktop = true;
        if (m_cbs.onPointerDownTimed) m_cbs.onPointerDownTimed(lx, ly, timestampSec);
        else if (m_cbs.onPointerDown) m_cbs.onPointerDown(lx, ly);
    } else if (wp == WM_LBUTTONUP) {
        if (!m_draggingOnDesktop && !isPointOnDesktop(pt)) return;
        m_draggingOnDesktop = false;
        if (m_cbs.onPointerUpTimed) m_cbs.onPointerUpTimed(lx, ly, timestampSec);
        else if (m_cbs.onPointerUp) m_cbs.onPointerUp(lx, ly);
    } else if (wp == WM_MOUSEMOVE) {
        const bool leftDown = m_hookButtonDown.load(std::memory_order_relaxed) ||
                              ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0);
        if (m_draggingOnDesktop && !leftDown) {
            m_draggingOnDesktop = false;
            if (m_cbs.onPointerUpTimed) m_cbs.onPointerUpTimed(lx, ly, timestampSec);
            else if (m_cbs.onPointerUp) m_cbs.onPointerUp(lx, ly);
        }
        if (!m_draggingOnDesktop && !isPointOnDesktop(pt)) return;
        if (m_cbs.onPointerMoveTimed) m_cbs.onPointerMoveTimed(lx, ly, leftDown, timestampSec);
        else if (m_cbs.onPointerMove) m_cbs.onPointerMove(lx, ly, leftDown);
    }
}

LRESULT CALLBACK WallpaperHost::mouseHookProc(int nCode, WPARAM wp, LPARAM lp) {
    if (nCode == HC_ACTION && s_activeInstance &&
        s_activeInstance->m_running.load(std::memory_order_acquire) &&
        !s_activeInstance->m_effectivePausedAtomic.load(std::memory_order_acquire)) {
        if (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP || wp == WM_MOUSEMOVE) {
            const auto* ms = reinterpret_cast<MSLLHOOKSTRUCT*>(lp);
            if (wp == WM_LBUTTONDOWN) {
                s_activeInstance->m_hookButtonDown.store(true, std::memory_order_relaxed);
            } else if (wp == WM_LBUTTONUP) {
                s_activeInstance->m_hookButtonDown.store(false, std::memory_order_relaxed);
            }

            // Never throttle/drop raw pointer samples during left-button drags (ClickFX trail parity).
            // Only apply light hover throttling when the button is not held.
            bool enqueue = true;
            if (wp == WM_MOUSEMOVE && !s_activeInstance->m_hookButtonDown.load(std::memory_order_relaxed)) {
                const ULONGLONG now = GetTickCount64();
                const ULONGLONG throttle = s_activeInstance->m_moveThrottleMs.load(std::memory_order_relaxed);
                if (now - s_activeInstance->m_lastMoveTick < throttle) enqueue = false;
                else s_activeInstance->m_lastMoveTick = now;
            }

            if (enqueue && s_activeInstance->m_hwnd) {
                const double ts = s_activeInstance->nowQpcSec();
                {
                    std::lock_guard<std::mutex> lock(s_activeInstance->m_mouseQueueMutex);
                    if (s_activeInstance->m_mouseQueue.size() < 512) {
                        s_activeInstance->m_mouseQueue.push_back({wp, ms->pt.x, ms->pt.y, ts});
                    }
                }
                if (!s_activeInstance->m_mouseWakePosted.exchange(true, std::memory_order_acq_rel)) {
                    PostMessageW(s_activeInstance->m_hwnd, WM_APP_MOUSE, 0, 0);
                }
            }
        }
    }
    return CallNextHookEx(nullptr, nCode, wp, lp);
}

LRESULT CALLBACK WallpaperHost::wndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    WallpaperHost* self = nullptr;
    if (msg == WM_NCCREATE) {
        self = static_cast<WallpaperHost*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<WallpaperHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    return self ? self->wndProc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT WallpaperHost::wndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_APP_MOUSE:
        drainMouseQueue();
        return 0;

    case WM_TIMER:
        if (wp == kTimerAutoPause) checkFullscreenAutoPause();
        return 0;

    case WM_WTSSESSION_CHANGE:
        if (wp == WTS_SESSION_LOCK) {
            m_sessionLocked = true;
            applyEffectivePause();
        } else if (wp == WTS_SESSION_UNLOCK) {
            m_sessionLocked = false;
            applyEffectivePause();
        }
        return 0;

    case WM_DISPLAYCHANGE: {
        queryPrimaryMonitor();
        const int w = static_cast<int>(width());
        const int h = static_cast<int>(height());
        if (m_attachedParent) {
            POINT origin{m_monitorRect.left, m_monitorRect.top};
            ScreenToClient(m_attachedParent, &origin);
            HWND insertAfter = m_defView ? m_defView : HWND_TOP;
            SetWindowPos(hwnd, insertAfter, origin.x, origin.y, w, h,
                         SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        } else {
            SetWindowPos(hwnd, nullptr, m_monitorRect.left, m_monitorRect.top, w, h,
                         SWP_NOACTIVATE | SWP_NOZORDER);
        }
        if (m_cbs.onResize && w > 0 && h > 0) {
            m_cbs.onResize(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
        }
        return 0;
    }

    case WM_CLOSE:
    case WM_DESTROY:
        if (m_cbs.onQuit) m_cbs.onQuit();
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace ba
