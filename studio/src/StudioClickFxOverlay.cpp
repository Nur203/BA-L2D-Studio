#include "StudioClickFxOverlay.h"

#ifdef _WIN32

#include "gfx/ClickFxD3D11.h"

#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <condition_variable>

using Microsoft::WRL::ComPtr;

namespace {

constexpr wchar_t kOverlayWndClass[] = L"BAL2DClickFxOverlayWnd";
std::atomic<StudioClickFxOverlay*> g_hookOverlay{nullptr};

double QueryClockSeconds() {
  static const double kInvFreq = []() {
    LARGE_INTEGER freq{};
    QueryPerformanceFrequency(&freq);
    return freq.QuadPart > 0 ? (1.0 / static_cast<double>(freq.QuadPart)) : 0.0;
  }();
  LARGE_INTEGER now{};
  QueryPerformanceCounter(&now);
  return static_cast<double>(now.QuadPart) * kInvFreq;
}

bool ComputeOwnerClientScreenRect(HWND ownerHwnd, RECT& outRect) {
  outRect = {0, 0, 0, 0};
  if (!ownerHwnd || !IsWindow(ownerHwnd)) return false;
  RECT rc{};
  if (!GetClientRect(ownerHwnd, &rc)) return false;
  POINT tl{rc.left, rc.top};
  POINT br{rc.right, rc.bottom};
  if (!ClientToScreen(ownerHwnd, &tl) || !ClientToScreen(ownerHwnd, &br)) return false;
  outRect = {tl.x, tl.y, br.x, br.y};
  return (outRect.right > outRect.left) && (outRect.bottom > outRect.top);
}

bool CreateBackbufferRtv(ID3D11Device* device, IDXGISwapChain1* swapChain,
                         ComPtr<ID3D11RenderTargetView>& outRtv) {
  outRtv.Reset();
  ComPtr<ID3D11Texture2D> backBuffer;
  if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) {
    return false;
  }
  return SUCCEEDED(device->CreateRenderTargetView(backBuffer.Get(), nullptr, &outRtv)) && outRtv;
}

}  // namespace

StudioClickFxOverlay::~StudioClickFxOverlay() {
  Shutdown();
}

LRESULT CALLBACK StudioClickFxOverlay::OverlayWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_NCHITTEST:
      return HTTRANSPARENT;
    case WM_MOUSEACTIVATE:
      return MA_NOACTIVATE;
    case WM_ERASEBKGND:
      return 1;
    default:
      return DefWindowProcW(hwnd, msg, wp, lp);
  }
}

LRESULT CALLBACK StudioClickFxOverlay::LowLevelMouseProc(int code, WPARAM wp, LPARAM lp) {
  if (code == HC_ACTION && lp != 0) {
    if (auto* self = g_hookOverlay.load(std::memory_order_acquire)) {
      return self->HandleMouseHook(wp, reinterpret_cast<const MSLLHOOKSTRUCT*>(lp));
    }
  }
  return CallNextHookEx(nullptr, code, wp, lp);
}

LRESULT StudioClickFxOverlay::HandleMouseHook(WPARAM wp, const MSLLHOOKSTRUCT* ms) {
  if (!ms || !m_overlayVisible || !m_enabled || !m_modeActive) {
    return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
  }

  if (wp == WM_MOUSEMOVE) {
    if (!m_hookDragging) {
      return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
    }
    float x = 0.0f;
    float y = 0.0f;
    if (studio::clickfx::MapScreenToClientPoint(m_clientScreenRect, ms->pt, x, y)) {
      PushPointerEvent({PointerEvent::Kind::Move, x, y, QueryClockSeconds()});
    }
    return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
  }

  if (wp == WM_LBUTTONDOWN) {
    if (m_ownerHwnd && IsWindowVisible(m_ownerHwnd) && !IsIconic(m_ownerHwnd) &&
        IsWindowEnabled(m_ownerHwnd) &&
        studio::clickfx::IsScreenPointInClientRect(m_clientScreenRect, ms->pt)) {
      const HWND hit = WindowFromPoint(ms->pt);
      const HWND root = hit ? GetAncestor(hit, GA_ROOT) : nullptr;
      if (root == m_ownerHwnd || root == m_overlayHwnd) {
        float x = 0.0f;
        float y = 0.0f;
        if (studio::clickfx::MapScreenToClientPoint(m_clientScreenRect, ms->pt, x, y)) {
          m_hookDragging = true;
          PushPointerEvent({PointerEvent::Kind::Down, x, y, QueryClockSeconds()});
        }
      }
    }
    return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
  }

  if (wp == WM_LBUTTONUP) {
    if (m_hookDragging) {
      m_hookDragging = false;
      PushPointerEvent({PointerEvent::Kind::Up, 0.0f, 0.0f, QueryClockSeconds()});
    }
    return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
  }

  return CallNextHookEx(m_mouseHook, HC_ACTION, wp, reinterpret_cast<LPARAM>(ms));
}

bool StudioClickFxOverlay::Init(HWND ownerHwnd, const std::filesystem::path& shaderPath) {
  Shutdown();
  if (!ownerHwnd || !IsWindow(ownerHwnd)) return false;

  m_ownerHwnd = ownerHwnd;
  HINSTANCE hInst = GetModuleHandleW(nullptr);

  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.hInstance = hInst;
  wc.lpszClassName = kOverlayWndClass;
  wc.lpfnWndProc = &StudioClickFxOverlay::OverlayWndProc;
  RegisterClassExW(&wc);

  RECT screenRect{};
  const bool hasRect = ComputeOwnerClientScreenRect(ownerHwnd, screenRect);
  const int initX = hasRect ? screenRect.left : 0;
  const int initY = hasRect ? screenRect.top : 0;
  const uint32_t initW = hasRect
      ? static_cast<uint32_t>(std::clamp<LONG>(screenRect.right - screenRect.left, 1, 8192))
      : 1280u;
  const uint32_t initH = hasRect
      ? static_cast<uint32_t>(std::clamp<LONG>(screenRect.bottom - screenRect.top, 1, 8192))
      : 720u;

  constexpr DWORD kExStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP |
                             WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
  m_overlayHwnd = CreateWindowExW(
      kExStyle, kOverlayWndClass, L"", WS_POPUP,
      initX, initY, static_cast<int>(initW), static_cast<int>(initH),
      ownerHwnd, nullptr, hInst, nullptr);
  if (!m_overlayHwnd) {
    m_ownerHwnd = nullptr;
    return false;
  }

  m_wakeEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  if (!m_wakeEvent) {
    DestroyWindow(m_overlayHwnd);
    m_overlayHwnd = nullptr;
    m_ownerHwnd = nullptr;
    return false;
  }

  m_clientScreenRect = screenRect;
  m_lastClientW = initW;
  m_lastClientH = initH;
  m_overlayVisible = false;
  m_hookDragging = false;
  m_stopRequested.store(false, std::memory_order_release);
  {
    std::lock_guard<std::mutex> lk(m_initMutex);
    m_initDone = false;
    m_initOk = false;
  }
  {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    m_inputQueue.clear();
    m_pendingWidth = initW;
    m_pendingHeight = initH;
    m_resizeDirty = false;
    m_pendingEnabled = m_enabled;
    m_pendingEco = m_ecoMode;
    m_pendingVisible = false;
    m_pendingPauseClear = false;
    m_settingsDirty = true;
  }

  m_renderThread = std::thread(&StudioClickFxOverlay::RenderThreadMain, this, initW, initH, shaderPath);

  bool ok = false;
  {
    std::unique_lock<std::mutex> lk(m_initMutex);
    m_initCv.wait(lk, [this]() { return m_initDone; });
    ok = m_initOk;
  }

  if (!ok) {
    Shutdown();
    return false;
  }

  m_initialized.store(true, std::memory_order_release);
  SyncToOwner();
  return true;
}

void StudioClickFxOverlay::Shutdown() {
  UninstallMouseHook();
  m_initialized.store(false, std::memory_order_release);
  m_overlayVisible = false;
  m_hookDragging = false;

  m_stopRequested.store(true, std::memory_order_release);
  WakeRenderThread();
  if (m_renderThread.joinable()) {
    m_renderThread.join();
  }

  if (m_overlayHwnd) {
    if (IsWindow(m_overlayHwnd)) DestroyWindow(m_overlayHwnd);
    m_overlayHwnd = nullptr;
  }
  if (m_wakeEvent) {
    CloseHandle(m_wakeEvent);
    m_wakeEvent = nullptr;
  }
  m_ownerHwnd = nullptr;
}

void StudioClickFxOverlay::InstallMouseHook() {
  if (m_mouseHook) return;
  g_hookOverlay.store(this, std::memory_order_release);
  m_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, &StudioClickFxOverlay::LowLevelMouseProc,
                                  GetModuleHandleW(nullptr), 0);
  if (!m_mouseHook) {
    g_hookOverlay.store(nullptr, std::memory_order_release);
  }
}

void StudioClickFxOverlay::UninstallMouseHook() {
  if (m_mouseHook) {
    UnhookWindowsHookEx(m_mouseHook);
    m_mouseHook = nullptr;
  }
  StudioClickFxOverlay* expected = this;
  g_hookOverlay.compare_exchange_strong(expected, nullptr, std::memory_order_acq_rel);
  m_hookDragging = false;
}

void StudioClickFxOverlay::PushPointerEvent(const PointerEvent& ev) {
  if (!m_initialized.load(std::memory_order_acquire)) return;
  {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    // Cap backlog under heavy stall so input never lags behind live cursor
    if (m_inputQueue.size() >= 256) {
      if (ev.kind == PointerEvent::Kind::Move && !m_inputQueue.empty() &&
          m_inputQueue.back().kind == PointerEvent::Kind::Move) {
        m_inputQueue.back() = ev;
        WakeRenderThread();
        return;
      }
      m_inputQueue.pop_front();
    }
    m_inputQueue.push_back(ev);
  }
  WakeRenderThread();
}

void StudioClickFxOverlay::WakeRenderThread() {
  if (m_wakeEvent) SetEvent(m_wakeEvent);
}

void StudioClickFxOverlay::SetEnabled(bool enabled) {
  if (m_enabled == enabled) return;
  m_enabled = enabled;
  if (!m_initialized.load(std::memory_order_acquire)) return;
  {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    m_pendingEnabled = enabled;
    m_settingsDirty = true;
    if (!enabled) {
      m_inputQueue.clear();
      m_pendingPauseClear = true;
    }
  }
  SyncToOwner();
  WakeRenderThread();
}

void StudioClickFxOverlay::SetEcoMode(bool eco) {
  if (m_ecoMode == eco) return;
  m_ecoMode = eco;
  if (!m_initialized.load(std::memory_order_acquire)) return;
  {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    m_pendingEco = eco;
    m_settingsDirty = true;
  }
  WakeRenderThread();
}

void StudioClickFxOverlay::SetModeActive(bool active) {
  if (m_modeActive == active) return;
  m_modeActive = active;
  if (!m_initialized.load(std::memory_order_acquire)) return;
  if (!active) {
    OnOwnerHidden();
  } else {
    SyncToOwner();
  }
}

void StudioClickFxOverlay::CancelPointers() {
  if (!m_hookDragging) return;
  m_hookDragging = false;
  PushPointerEvent({PointerEvent::Kind::Cancel, 0.0f, 0.0f, QueryClockSeconds()});
}

void StudioClickFxOverlay::OnOwnerHidden() {
  if (!m_initialized.load(std::memory_order_acquire)) return;
  UninstallMouseHook();
  if (m_overlayVisible && m_overlayHwnd && IsWindow(m_overlayHwnd)) {
    ShowWindow(m_overlayHwnd, SW_HIDE);
  }
  m_overlayVisible = false;
  {
    std::lock_guard<std::mutex> lk(m_stateMutex);
    m_inputQueue.clear();
    m_pendingVisible = false;
    m_pendingPauseClear = true;
  }
  WakeRenderThread();
}

void StudioClickFxOverlay::SyncToOwner() {
  if (!m_initialized.load(std::memory_order_acquire) || !m_ownerHwnd || !m_overlayHwnd) return;

  const bool ownerVis = IsWindow(m_ownerHwnd) && IsWindowVisible(m_ownerHwnd) && !IsIconic(m_ownerHwnd);
  RECT screenRect{};
  const bool validRect = ownerVis && ComputeOwnerClientScreenRect(m_ownerHwnd, screenRect);
  const bool wantVisible = ownerVis && validRect && m_enabled && m_modeActive;

  if (!wantVisible) {
    if (m_overlayVisible) {
      OnOwnerHidden();
    } else {
      UninstallMouseHook();
    }
    return;
  }

  m_clientScreenRect = screenRect;
  const int x = screenRect.left;
  const int y = screenRect.top;
  const uint32_t w = static_cast<uint32_t>(std::clamp<LONG>(screenRect.right - screenRect.left, 1, 8192));
  const uint32_t h = static_cast<uint32_t>(std::clamp<LONG>(screenRect.bottom - screenRect.top, 1, 8192));

  UINT swpFlags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOOWNERZORDER;
  if (!m_overlayVisible) swpFlags |= SWP_SHOWWINDOW;
  SetWindowPos(m_overlayHwnd, nullptr, x, y, static_cast<int>(w), static_cast<int>(h), swpFlags);

  const bool becameVisible = !m_overlayVisible;
  m_overlayVisible = true;
  InstallMouseHook();

  const bool sizeChanged = (w != m_lastClientW || h != m_lastClientH);
  if (sizeChanged || becameVisible) {
    m_lastClientW = w;
    m_lastClientH = h;
    {
      std::lock_guard<std::mutex> lk(m_stateMutex);
      m_pendingVisible = true;
      if (sizeChanged) {
        m_pendingWidth = w;
        m_pendingHeight = h;
        m_resizeDirty = true;
      }
    }
    WakeRenderThread();
  }
}

void StudioClickFxOverlay::RenderThreadMain(uint32_t initialWidth, uint32_t initialHeight,
                                            std::filesystem::path shaderPath) {
  const HRESULT comHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
  const bool needCoUninit = (comHr == S_OK || comHr == S_FALSE);

  {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> ctx;
    ComPtr<IDXGIDevice> dxgiDevice;
    ComPtr<IDXGIDevice3> dxgiDevice3;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIFactory2> factory2;
    ComPtr<IDXGISwapChain1> swapChain;
    ComPtr<ID3D11RenderTargetView> backBufferRtv;
    ComPtr<IDCompositionDevice> dcompDevice;
    ComPtr<IDCompositionTarget> dcompTarget;
    ComPtr<IDCompositionVisual> dcompVisual;
    ba::ClickFxD3D11 clickFx;

    auto signalInit = [&](bool ok) {
      {
        std::lock_guard<std::mutex> lk(m_initMutex);
        m_initOk = ok;
        m_initDone = true;
      }
      m_initCv.notify_all();
    };

    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0};
    D3D_FEATURE_LEVEL chosenLevel = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels, static_cast<UINT>(std::size(levels)), D3D11_SDK_VERSION,
        &device, &chosenLevel, &ctx);
    if (hr == E_INVALIDARG) {
      hr = D3D11CreateDevice(
          nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
          &levels[1], 1, D3D11_SDK_VERSION, &device, &chosenLevel, &ctx);
    }
    if (FAILED(hr) || !device || !ctx) {
      signalInit(false);
    } else if (FAILED(device.As(&dxgiDevice)) || !dxgiDevice ||
               FAILED(dxgiDevice->GetAdapter(&adapter)) || !adapter ||
               FAILED(adapter->GetParent(IID_PPV_ARGS(&factory2))) || !factory2) {
      signalInit(false);
    } else {
      device.As(&dxgiDevice3);

      DXGI_SWAP_CHAIN_DESC1 scd{};
      scd.Width = initialWidth;
      scd.Height = initialHeight;
      scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
      scd.SampleDesc.Count = 1;
      scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
      scd.BufferCount = 2;
      scd.Scaling = DXGI_SCALING_STRETCH;
      scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
      scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

      if (FAILED(factory2->CreateSwapChainForComposition(device.Get(), &scd, nullptr, &swapChain)) ||
          !swapChain ||
          FAILED(DCompositionCreateDevice(dxgiDevice.Get(), IID_PPV_ARGS(&dcompDevice))) ||
          !dcompDevice ||
          FAILED(dcompDevice->CreateTargetForHwnd(m_overlayHwnd, TRUE, &dcompTarget)) ||
          !dcompTarget ||
          FAILED(dcompDevice->CreateVisual(&dcompVisual)) || !dcompVisual ||
          FAILED(dcompVisual->SetContent(swapChain.Get())) ||
          FAILED(dcompTarget->SetRoot(dcompVisual.Get())) ||
          FAILED(dcompDevice->Commit()) ||
          !CreateBackbufferRtv(device.Get(), swapChain.Get(), backBufferRtv) ||
          !clickFx.init(device.Get(), initialWidth, initialHeight, shaderPath)) {
        clickFx.shutdown();
        signalInit(false);
      } else {
        // Present an initial clean transparent frame so DComp never shows uninitialized pixels.
        const float kClearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        ctx->ClearRenderTargetView(backBufferRtv.Get(), kClearZero);
        swapChain->Present(0, 0);
        dcompDevice->Commit();

        signalInit(true);

        bool isVisible = false;
        bool isEnabled = true;
        bool hasPresentedCleanFrame = true;
        bool trimmedWhileIdle = false;
        bool deviceLost = false;
        double lastFrameSec = QueryClockSeconds();
        double idleStartSec = lastFrameSec;

        while (!m_stopRequested.load(std::memory_order_acquire)) {
          std::deque<PointerEvent> events;
          bool doResize = false;
          uint32_t newW = 0;
          uint32_t newH = 0;
          bool doSettings = false;
          bool nextEnabled = isEnabled;
          bool nextEco = false;
          bool nextVisible = isVisible;
          bool doPauseClear = false;

          {
            std::lock_guard<std::mutex> lk(m_stateMutex);
            events.swap(m_inputQueue);
            if (m_resizeDirty) {
              doResize = true;
              newW = m_pendingWidth;
              newH = m_pendingHeight;
              m_resizeDirty = false;
            }
            if (m_settingsDirty) {
              doSettings = true;
              nextEnabled = m_pendingEnabled;
              nextEco = m_pendingEco;
              m_settingsDirty = false;
            }
            nextVisible = m_pendingVisible;
            if (m_pendingPauseClear) {
              doPauseClear = true;
              m_pendingPauseClear = false;
            }
          }

          if (deviceLost) {
            WaitForSingleObject(m_wakeEvent, INFINITE);
            continue;
          }

          if (doSettings) {
            isEnabled = nextEnabled;
            clickFx.setEnabled(isEnabled);
            clickFx.setEcoMode(nextEco);
          }

          if (doResize && newW > 0 && newH > 0) {
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            backBufferRtv.Reset();
            ctx->Flush();
            const HRESULT rhr = swapChain->ResizeBuffers(0, newW, newH, DXGI_FORMAT_UNKNOWN, 0);
            if (rhr == DXGI_ERROR_DEVICE_REMOVED || rhr == DXGI_ERROR_DEVICE_RESET) {
              deviceLost = true;
              continue;
            }
            if (SUCCEEDED(rhr) && CreateBackbufferRtv(device.Get(), swapChain.Get(), backBufferRtv)) {
              clickFx.resize(newW, newH);
              dcompDevice->Commit();
              hasPresentedCleanFrame = false;
            }
          }

          if (doPauseClear || !nextVisible || !isEnabled) {
            isVisible = nextVisible;
            clickFx.clearPointers();
            clickFx.clear();
            if (!hasPresentedCleanFrame && backBufferRtv) {
              ctx->ClearRenderTargetView(backBufferRtv.Get(), kClearZero);
              const HRESULT phr = swapChain->Present(0, 0);
              if (phr == DXGI_ERROR_DEVICE_REMOVED || phr == DXGI_ERROR_DEVICE_RESET) {
                deviceLost = true;
                continue;
              }
              hasPresentedCleanFrame = true;
            }
            if (!nextVisible || !isEnabled) {
              // Flush internal lazy RTs (>3s idle threshold) and trim DXGI memory while hidden/disabled.
              clickFx.setPaused(false);
              clickFx.update(3.5f);
              clickFx.setPaused(true);
              if (dxgiDevice3) dxgiDevice3->Trim();
              trimmedWhileIdle = true;
              WaitForSingleObject(m_wakeEvent, INFINITE);
              lastFrameSec = QueryClockSeconds();
              continue;
            }
          }

          if (!isVisible && nextVisible) {
            isVisible = true;
            clickFx.setPaused(false);
            lastFrameSec = QueryClockSeconds();
          } else {
            clickFx.setPaused(false);
          }

          const bool hadEvents = !events.empty();
          double lastEvTimeSec = -1.0;
          for (const auto& ev : events) {
            lastEvTimeSec = ev.timeSec;
            switch (ev.kind) {
              case PointerEvent::Kind::Down:
                clickFx.onPointerDown(ev.x, ev.y, 1u, ev.timeSec);
                break;
              case PointerEvent::Kind::Move:
                clickFx.onPointerMove(ev.x, ev.y, 1u, ev.timeSec);
                break;
              case PointerEvent::Kind::Up:
                clickFx.onPointerUp(1u, ev.timeSec);
                break;
              case PointerEvent::Kind::Cancel:
                clickFx.clearPointers();
                break;
            }
          }

          const double nowSec = QueryClockSeconds();
          // Prevent double-advancing simulation time when pointer events already advanced m_simTime.
          const double baseSec = (hadEvents && lastEvTimeSec > lastFrameSec) ? lastEvTimeSec : lastFrameSec;
          float dtSec = static_cast<float>(nowSec - baseSec);
          if (hasPresentedCleanFrame && hadEvents) {
            // Avoid a 0.1s jump on the very first frame waking from idle sleep.
            dtSec = 0.0f;
          }
          dtSec = std::clamp(dtSec, 0.0f, 0.1f);
          lastFrameSec = nowSec;

          clickFx.update(dtSec);

          if (clickFx.hasVisibleEffects() && backBufferRtv) {
            ctx->ClearRenderTargetView(backBufferRtv.Get(), kClearZero);
            clickFx.draw(ctx.Get(), backBufferRtv.Get());
            const HRESULT phr = swapChain->Present(1, 0);
            if (phr == DXGI_ERROR_DEVICE_REMOVED || phr == DXGI_ERROR_DEVICE_RESET) {
              deviceLost = true;
              continue;
            }
            hasPresentedCleanFrame = false;
            trimmedWhileIdle = false;
            continue;
          }

          if (!hasPresentedCleanFrame && backBufferRtv) {
            ctx->ClearRenderTargetView(backBufferRtv.Get(), kClearZero);
            const HRESULT phr = swapChain->Present(0, 0);
            if (phr == DXGI_ERROR_DEVICE_REMOVED || phr == DXGI_ERROR_DEVICE_RESET) {
              deviceLost = true;
              continue;
            }
            hasPresentedCleanFrame = true;
            idleStartSec = nowSec;
          }

          if (!trimmedWhileIdle) {
            const double elapsedIdle = nowSec - idleStartSec;
            if (elapsedIdle >= 3.0) {
              clickFx.update(3.5f);
              if (dxgiDevice3) dxgiDevice3->Trim();
              trimmedWhileIdle = true;
            } else {
              const DWORD waitMs = static_cast<DWORD>(
                  std::clamp((3.0 - elapsedIdle) * 1000.0 + 16.0, 16.0, 3100.0));
              WaitForSingleObject(m_wakeEvent, waitMs);
              continue;
            }
          }

          WaitForSingleObject(m_wakeEvent, INFINITE);
          lastFrameSec = QueryClockSeconds();
        }

        clickFx.shutdown();
        if (ctx) {
          ctx->ClearState();
          ctx->Flush();
        }
      }
    }
  }
  if (needCoUninit) CoUninitialize();
}

#endif  // _WIN32
