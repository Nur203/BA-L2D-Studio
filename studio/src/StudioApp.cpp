#include "StudioApp.h"
#include "DevSaveBridge.h"
#include "ProjectProperties.h"
#include "PropertiesDialog.h"
#include "StudioUiHtml.h"
#include "WallpaperExporter.h"

#include <WebView2EnvironmentOptions.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <wtsapi32.h>

#include <algorithm>
#include <fstream>
#include <string_view>
#include <unordered_map>

#include <nlohmann/json.hpp>

namespace fs = std::filesystem;
using json = nlohmann::json;
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {

constexpr UINT WM_APP_TRAY = WM_APP + 10;
constexpr UINT WM_APP_IMPORT_LOG = WM_APP + 11;
constexpr UINT WM_APP_IMPORT_DONE = WM_APP + 12;
constexpr UINT WM_APP_HIDE_TO_TRAY = WM_APP + 13;
constexpr UINT_PTR kTimerPlaybackPolicy = 501;
constexpr int kTrayOpen = 301;
constexpr int kTrayPause = 302;
constexpr int kTrayMute = 303;
constexpr int kTrayFps30 = 304;
constexpr int kTrayFps60 = 305;
constexpr int kTrayFpsUnlimited = 306;
constexpr int kTrayStop = 307;
constexpr int kTrayExit = 308;
constexpr int kTraySettings = 309;
constexpr int kTrayShittimSettings = 310;
constexpr int kMinClientWidthDip = 1040;
constexpr int kMinClientHeightDip = 640;

constexpr COLORREF kColBg = RGB(17, 19, 24);

constexpr wchar_t kOriginUrl[] = L"https://ba-studio.local/";
constexpr wchar_t kLibraryUrl[] = L"https://ba-studio.local/__ui/index.html";
constexpr wchar_t kEntryUrl[] = L"https://ba-studio.local/index.html";

constexpr wchar_t kDevSaveShimScript[] = LR"JS(
(() => {
  if (window.__baStudioShimInstalled) return;
  window.__baStudioShimInstalled = true;
  const origFetch = window.fetch.bind(window);
  const pending = new Map();
  let nextId = 1;

  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener("message", (ev) => {
      const msg = ev && ev.data;
      if (!msg) return;
      if (msg.type === "devSaveResult") {
        const resolve = pending.get(msg.id);
        if (!resolve) return;
        pending.delete(msg.id);
        const body = JSON.stringify({ ok: !!msg.ok, path: msg.path || "", error: msg.error || "" });
        resolve(new Response(body, {
          status: msg.ok ? 200 : 400,
          headers: { "Content-Type": "application/json" }
        }));
      } else if (msg.type === "studioOverlayState") {
        const sel = document.getElementById("__baStudioBarSelect");
        const wpBtn = document.getElementById("__baStudioBarWp");
        if (sel && Array.isArray(msg.chars)) {
          sel.innerHTML = "";
          for (const c of msg.chars) {
            const opt = document.createElement("option");
            opt.value = String(c.index);
            opt.textContent = c.title;
            if (c.index === msg.selectedIndex) opt.selected = true;
            sel.appendChild(opt);
          }
        }
        if (wpBtn) {
          wpBtn.textContent = msg.isLive ? "Stop Wallpaper" : "Set Wallpaper";
          wpBtn.style.background = msg.isLive ? "#059669" : "#2563eb";
        }
      }
    });
  }

  window.fetch = function(input, init) {
    try {
      const rawUrl = typeof input === "string" ? input : (input && input.url) || "";
      const parsed = new URL(rawUrl, location.href);
      if (parsed.pathname === "/__dev/save" && window.chrome && window.chrome.webview) {
        const rawBody = init && init.body ? String(init.body) : "{}";
        const body = JSON.parse(rawBody);
        const id = nextId++;
        return new Promise((resolve) => {
          pending.set(id, resolve);
          window.chrome.webview.postMessage({
            type: "devSave",
            id,
            path: body.path,
            content: body.content,
            dataUrl: body.dataUrl
          });
        });
      }
    } catch (_) {}
    return origFetch(input, init);
  };

  // Floating Studio Mode Navigation Pill (injected only on engine pages, not __ui)
  if (!location.pathname.startsWith("/__ui/")) {
    let hidden = false;
    const showHint = (text) => {
      let h = document.getElementById("__baStudioBarHint");
      if (!h) {
        h = document.createElement("div");
        h.id = "__baStudioBarHint";
        h.style.cssText = [
          "position:fixed", "top:12px", "left:50%", "transform:translateX(-50%)",
          "z-index:2147483641", "padding:5px 12px", "border-radius:999px",
          "background:rgba(17,19,24,0.92)", "color:#cbd5e1", "font-size:11.5px",
          "font-family:'Segoe UI',system-ui,sans-serif", "border:1px solid rgba(255,255,255,0.14)",
          "pointer-events:none", "transition:opacity 0.25s ease"
        ].join(";");
        document.body.appendChild(h);
      }
      h.textContent = text;
      h.style.opacity = "1";
      clearTimeout(h.__t);
      h.__t = setTimeout(() => { h.style.opacity = "0"; }, 2200);
    };

    const toggleBar = () => {
      const bar = document.getElementById("__baStudioBar");
      if (!bar) return;
      hidden = !hidden;
      bar.style.display = hidden ? "none" : "flex";
      if (hidden) showHint("Studio bar hidden \u2014 press Alt+H to show");
    };

    const mountBar = () => {
      if (document.getElementById("__baStudioBar")) return;
      const bar = document.createElement("div");
      bar.id = "__baStudioBar";
      bar.style.cssText = [
        "position:fixed", "top:10px", "left:50%", "transform:translateX(-50%)",
        "z-index:2147483640", "display:flex", "align-items:center", "gap:6px",
        "padding:4px 8px", "border-radius:999px",
        "background:rgba(17,19,24,0.88)", "backdrop-filter:blur(10px)",
        "border:1px solid rgba(255,255,255,0.14)", "box-shadow:0 6px 20px rgba(0,0,0,0.45)",
        "font-family:'Segoe UI',system-ui,sans-serif", "font-size:12px", "color:#eef1f7",
        "opacity:0.38", "transition:opacity 0.18s ease"
      ].join(";");
      bar.addEventListener("mouseenter", () => { bar.style.opacity = "1"; });
      bar.addEventListener("mouseleave", () => { bar.style.opacity = "0.38"; });

      const mkBtn = (label, onClick, bg, title) => {
        const b = document.createElement("button");
        b.textContent = label;
        if (title) b.title = title;
        b.style.cssText = [
          "height:24px", "padding:0 10px", "border-radius:999px",
          "border:1px solid rgba(255,255,255,0.14)",
          "background:" + (bg || "rgba(255,255,255,0.08)"),
          "color:#fff", "font-size:11.5px", "font-weight:600", "cursor:pointer", "white-space:nowrap"
        ].join(";");
        b.addEventListener("click", (e) => { e.stopPropagation(); onClick(); });
        return b;
      };

      const post = (m) => window.chrome && window.chrome.webview && window.chrome.webview.postMessage(m);

      const backBtn = mkBtn("\u2190 Library", () => post({ type: "backToLibrary" }), null, "Back to Library (Alt+Left)");

      const sel = document.createElement("select");
      sel.id = "__baStudioBarSelect";
      sel.title = "Switch character";
      sel.style.cssText = [
        "height:24px", "max-width:210px", "padding:0 8px", "border-radius:999px",
        "border:1px solid rgba(255,255,255,0.14)", "background:rgba(30,34,43,0.95)",
        "color:#eef1f7", "font-size:11.5px", "font-weight:600", "outline:none", "cursor:pointer"
      ].join(";");
      sel.addEventListener("change", (e) => {
        e.stopPropagation();
        const idx = Number(sel.value);
        if (!isNaN(idx)) post({ type: "switchStudioChar", index: idx });
      });

      const wpBtn = mkBtn("Set Wallpaper", () => post({ type: "toggleStudioWallpaper" }), "#2563eb");
      wpBtn.id = "__baStudioBarWp";
      const expBtn = mkBtn("Export WE", () => post({ type: "exportActiveWE" }));
      const relBtn = mkBtn("Reload", () => post({ type: "reloadStudio" }));
      const hideBtn = mkBtn("\u00d7", toggleBar, "transparent", "Hide bar (Alt+H)");
      hideBtn.style.padding = "0 7px";

      bar.append(backBtn, sel, wpBtn, expBtn, relBtn, hideBtn);
      document.body.appendChild(bar);
      post({ type: "studioOverlayReady" });
    };

    window.addEventListener("keydown", (e) => {
      if (e.altKey && e.key === "ArrowLeft") {
        e.preventDefault();
        window.chrome && window.chrome.webview && window.chrome.webview.postMessage({ type: "backToLibrary" });
      } else if (e.altKey && (e.key === "h" || e.key === "H")) {
        e.preventDefault();
        toggleBar();
      }
    });

    if (document.body) mountBar();
    else window.addEventListener("DOMContentLoaded", mountBar, { once: true });
  }
})();
)JS";

int HexVal(wchar_t c) {
  if (c >= L'0' && c <= L'9') return c - L'0';
  if (c >= L'a' && c <= L'f') return c - L'a' + 10;
  if (c >= L'A' && c <= L'F') return c - L'A' + 10;
  return -1;
}

std::wstring UrlDecodeToWide(std::wstring_view encoded) {
  std::string utf8;
  utf8.reserve(encoded.size());
  for (size_t i = 0; i < encoded.size(); ++i) {
    if (encoded[i] == L'%' && i + 2 < encoded.size()) {
      const int hi = HexVal(encoded[i + 1]);
      const int lo = HexVal(encoded[i + 2]);
      if (hi >= 0 && lo >= 0) {
        utf8.push_back(static_cast<char>((hi << 4) | lo));
        i += 2;
        continue;
      }
    }
    utf8.push_back(static_cast<char>(encoded[i]));
  }
  return Utf8ToWide(utf8);
}

const wchar_t* MimeForPath(const fs::path& p) {
  static const std::unordered_map<std::wstring, const wchar_t*> kMime = {
      {L".html", L"text/html; charset=utf-8"},
      {L".htm", L"text/html; charset=utf-8"},
      {L".js", L"application/javascript; charset=utf-8"},
      {L".mjs", L"application/javascript; charset=utf-8"},
      {L".css", L"text/css; charset=utf-8"},
      {L".json", L"application/json; charset=utf-8"},
      {L".png", L"image/png"},
      {L".jpg", L"image/jpeg"},
      {L".jpeg", L"image/jpeg"},
      {L".webp", L"image/webp"},
      {L".gif", L"image/gif"},
      {L".svg", L"image/svg+xml"},
      {L".ico", L"image/x-icon"},
      {L".wasm", L"application/wasm"},
      {L".ogg", L"audio/ogg"},
      {L".mp3", L"audio/mpeg"},
      {L".wav", L"audio/wav"},
      {L".mp4", L"video/mp4"},
      {L".webm", L"video/webm"},
      {L".woff2", L"font/woff2"},
      {L".woff", L"font/woff"},
      {L".ttf", L"font/ttf"},
      {L".atlas", L"text/plain; charset=utf-8"},
      {L".txt", L"text/plain; charset=utf-8"},
      {L".skel", L"application/octet-stream"},
  };
  const auto ext = ToLowerWide(p.extension().wstring());
  const auto it = kMime.find(ext);
  return it != kMime.end() ? it->second : L"application/octet-stream";
}

bool IsEngineAsset(const std::wstring& rel) {
  const std::wstring lower = ToLowerWide(rel);
  return lower == L"index.html" || lower.starts_with(L"assets/") ||
         lower.starts_with(L"css/") || lower.starts_with(L"js/");
}

std::wstring GetWebViewUserDataDir(bool preferDiscreteGpu) {
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local) {
    return {};
  }
  fs::path p = fs::path(local) / L"BA-L2D-Studio" / (preferDiscreteGpu ? L"WebView2_dgpu" : L"WebView2_igpu");
  CoTaskMemFree(local);
  return p.wstring();
}

std::wstring BrowsePreviewFile(HWND owner) {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = owner;
  ofn.lpstrFilter = L"Image Files\0*.jpg;*.jpeg;*.png;*.webp;*.gif\0All Files\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  return GetOpenFileNameW(&ofn) ? std::wstring(file) : std::wstring();
}

std::wstring BrowseExeFile(HWND owner, const wchar_t* title) {
  wchar_t file[MAX_PATH]{};
  OPENFILENAMEW ofn{};
  ofn.lStructSize = sizeof(ofn);
  ofn.hwndOwner = owner;
  ofn.lpstrTitle = title;
  ofn.lpstrFilter = L"Executable Files (*.exe)\0*.exe\0All Files (*.*)\0*.*\0";
  ofn.lpstrFile = file;
  ofn.nMaxFile = MAX_PATH;
  ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
  return GetOpenFileNameW(&ofn) ? std::wstring(file) : std::wstring();
}

std::wstring PickFolderDialog(HWND owner, const wchar_t* title) {
  ComPtr<IFileOpenDialog> dlg;
  if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                              IID_PPV_ARGS(&dlg))) || !dlg) {
    return {};
  }
  DWORD opts = 0;
  dlg->GetOptions(&opts);
  dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_PATHMUSTEXIST | FOS_FORCEFILESYSTEM);
  dlg->SetTitle(title);
  if (FAILED(dlg->Show(owner))) return {};

  ComPtr<IShellItem> item;
  if (FAILED(dlg->GetResult(&item)) || !item) return {};
  PWSTR path = nullptr;
  if (FAILED(item->GetDisplayName(SIGDN_FILESYSPATH, &path)) || !path) return {};
  std::wstring out(path);
  CoTaskMemFree(path);
  return out;
}

}  // namespace

StudioApp::~StudioApp() {
  if (m_importThread.joinable()) m_importThread.join();
  if (m_bgBrush) DeleteObject(m_bgBrush);
}

int StudioApp::Run(HINSTANCE hInstance, int nCmdShow) {
  m_config = LoadConfig();
  m_bgBrush = CreateSolidBrush(kColBg);

  constexpr WORD kAppIconId = 101;
  WNDCLASSEXW wc{};
  wc.cbSize = sizeof(wc);
  wc.hInstance = hInstance;
  wc.lpszClassName = L"BAL2DStudioWnd";
  wc.lpfnWndProc = &StudioApp::WndProcStatic;
  wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  wc.hIcon = static_cast<HICON>(LoadImageW(
      hInstance, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
      GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
  wc.hIconSm = static_cast<HICON>(LoadImageW(
      hInstance, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
  wc.hbrBackground = m_bgBrush;
  RegisterClassExW(&wc);

  m_hwnd = CreateWindowExW(
      0, wc.lpszClassName, L"Shittim Chest Studio",
      WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
      CW_USEDEFAULT, CW_USEDEFAULT, 1440, 860,
      nullptr, nullptr, hInstance, this);
  if (!m_hwnd) return 1;

  BOOL dark = TRUE;
  DwmSetWindowAttribute(m_hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));

  ShowWindow(m_hwnd, nCmdShow);
  UpdateWindow(m_hwnd);
  if (m_config.startFullscreen) {
    ApplyFullscreen(true);
  }

  RefreshLibrary();
  SelectInitialCharacter();
  SyncPlaybackPolicyToHost();
  WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);
  m_powerNotify = RegisterPowerSettingNotification(m_hwnd, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
  SetTimer(m_hwnd, kTimerPlaybackPolicy, 500, nullptr);
  InitTrayIcon();
  InitWebView();

  MSG msg;
  while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  return static_cast<int>(msg.wParam);
}

LRESULT CALLBACK StudioApp::WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  StudioApp* self = nullptr;
  if (msg == WM_NCCREATE) {
    auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
    self = static_cast<StudioApp*>(cs->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->m_hwnd = hwnd;
  } else {
    self = reinterpret_cast<StudioApp*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  return self ? self->WndProc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT StudioApp::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_GETMINMAXINFO: {
      auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
      const UINT dpi = hwnd ? GetDpiForWindow(hwnd) : USER_DEFAULT_SCREEN_DPI;
      const UINT effDpi = dpi ? dpi : USER_DEFAULT_SCREEN_DPI;
      RECT rc = {0, 0,
                 MulDiv(kMinClientWidthDip, static_cast<int>(effDpi), USER_DEFAULT_SCREEN_DPI),
                 MulDiv(kMinClientHeightDip, static_cast<int>(effDpi), USER_DEFAULT_SCREEN_DPI)};
      const DWORD style = hwnd ? static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE))
                               : (WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN);
      const DWORD exStyle = hwnd ? static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE)) : 0;
      if (!AdjustWindowRectExForDpi(&rc, style, FALSE, exStyle, effDpi)) {
        AdjustWindowRectEx(&rc, style, FALSE, exStyle);
      }
      int minW = rc.right - rc.left;
      int minH = rc.bottom - rc.top;
      HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
      MONITORINFO mi{};
      mi.cbSize = sizeof(mi);
      if (mon && GetMonitorInfoW(mon, &mi)) {
        const int workW = mi.rcWork.right - mi.rcWork.left;
        const int workH = mi.rcWork.bottom - mi.rcWork.top;
        if (workW > 0) minW = (std::min)(minW, workW);
        if (workH > 0) minH = (std::min)(minH, workH);
      }
      mmi->ptMinTrackSize.x = minW;
      mmi->ptMinTrackSize.y = minH;
      return 0;
    }

    case WM_SIZE:
      if (wp == SIZE_MINIMIZED) {
        if (m_webview && m_controller && !m_webviewSuspended) {
          m_controller->put_IsVisible(FALSE);
          Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
          if (SUCCEEDED(m_webview.As(&wv3)) && wv3) {
            wv3->TrySuspend(nullptr);
            m_webviewSuspended = true;
          }
        }
      } else if (wp == SIZE_RESTORED || wp == SIZE_MAXIMIZED) {
        if (m_webviewSuspended && m_webview && m_controller) {
          Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
          if (SUCCEEDED(m_webview.As(&wv3)) && wv3) {
            wv3->Resume();
          }
          m_controller->put_IsVisible(TRUE);
          m_webviewSuspended = false;
        }
        Layout();
      } else {
        Layout();
      }
      return 0;

    case WM_APP_TRAY:
      if (lp == WM_LBUTTONDBLCLK) {
        ShowStudioWindow();
      } else if (lp == WM_RBUTTONUP) {
        ShowTrayMenu();
      }
      return 0;

    case WM_APP_IMPORT_LOG: {
      std::unique_ptr<std::string> line(reinterpret_cast<std::string*>(lp));
      if (line && m_webview && m_viewMode == ViewMode::Library) {
        json ev = {{"type", "importLog"}, {"line", *line}};
        m_webview->PostWebMessageAsJson(Utf8ToWide(ev.dump()).c_str());
      }
      return 0;
    }

    case WM_APP_IMPORT_DONE: {
      std::unique_ptr<ImportResult> res(reinterpret_cast<ImportResult*>(lp));
      if (m_importThread.joinable()) m_importThread.join();
      m_importRunning = false;
      if (res && m_webview && m_viewMode == ViewMode::Library) {
        if (!res->ok) {
          json err = {{"type", "modalError"}, {"modal", "import"}, {"error", res->error}};
          m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
        } else {
          RefreshLibrary();
          SelectCharacterByPath(res->targetDir.wstring());
          json ok = {
              {"type", "modalSuccess"},
              {"modal", "import"},
              {"message", "Extracted & imported " + WideToUtf8(res->targetDir.filename().wstring())},
              {"actionPath", WideToUtf8(res->targetDir.wstring())},
          };
          m_webview->PostWebMessageAsJson(Utf8ToWide(ok.dump()).c_str());
        }
      }
      return 0;
    }

    case WM_APP_HIDE_TO_TRAY:
      ShowWindow(m_hwnd, SW_HIDE);
      DestroyStudioWebView();
      return 0;

    case WM_CLOSE:
      if (m_wallpaperHost.IsRunning() && !m_exiting) {
        ShowWindow(m_hwnd, SW_HIDE);
        DestroyStudioWebView();
        return 0;
      }
      ExitApp();
      return 0;

    case WM_TIMER:
      if (wp == kTimerPlaybackPolicy) {
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
        return 0;
      }
      break;

    case WM_WTSSESSION_CHANGE:
      if (wp == WTS_SESSION_LOCK) {
        m_sessionLocked = true;
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
      } else if (wp == WTS_SESSION_UNLOCK) {
        m_sessionLocked = false;
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
      }
      return 0;

    case WM_POWERBROADCAST:
      if (wp == PBT_POWERSETTINGCHANGE && lp != 0) {
        const auto* ps = reinterpret_cast<const POWERBROADCAST_SETTING*>(lp);
        if (IsEqualGUID(ps->PowerSetting, GUID_CONSOLE_DISPLAY_STATE) && ps->DataLength >= sizeof(DWORD)) {
          const DWORD displayState = *reinterpret_cast<const DWORD*>(ps->Data);
          m_displayAsleep = (displayState == 0);
          m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
        }
      } else if (wp == PBT_APMSUSPEND) {
        m_displayAsleep = true;
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
      } else if (wp == PBT_APMRESUMEAUTOMATIC || wp == PBT_APMRESUMESUSPEND) {
        m_displayAsleep = false;
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
      } else if (wp == PBT_APMPOWERSTATUSCHANGE) {
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
      }
      return TRUE;

    case WM_DESTROY:
      KillTimer(m_hwnd, kTimerPlaybackPolicy);
      if (m_powerNotify) {
        UnregisterPowerSettingNotification(m_powerNotify);
        m_powerNotify = nullptr;
      }
      WTSUnRegisterSessionNotification(m_hwnd);
      m_wallpaperHost.Stop();
      RemoveTrayIcon();
      DestroyStudioWebView();
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

void StudioApp::Layout() {
  if (!m_hwnd || !m_controller) return;
  RECT rc{};
  GetClientRect(m_hwnd, &rc);
  m_controller->put_Bounds(rc);
}

void StudioApp::SyncPlaybackPolicyToHost() {
  WallpaperPlaybackPolicy pol;
  pol.otherFocused = m_config.playbackOtherFocused;
  pol.otherMaximized = m_config.playbackOtherMaximized;
  pol.otherFullscreen = m_config.playbackOtherFullscreen;
  pol.otherPlayingAudio = m_config.playbackOtherPlayingAudio;
  pol.displayAsleep = m_config.playbackDisplayAsleep;
  pol.onBattery = m_config.playbackOnBattery;
  m_wallpaperHost.SetPlaybackPolicy(pol);
  m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
}

fs::path StudioApp::FindCharacterPreviewFile(const CharacterEntry& ch) const {
  std::error_code ec;
  const fs::path dir(ch.fullPath);
  if (!ch.preview.empty()) {
    const fs::path p = (dir / ch.preview).lexically_normal();
    if (fs::is_regular_file(p, ec) && !ec) return p;
    ec.clear();
  }
  for (const wchar_t* name : {L"preview.jpg", L"preview.png", L"preview.webp", L"preview.gif"}) {
    const fs::path p = dir / name;
    if (fs::is_regular_file(p, ec) && !ec) return p;
    ec.clear();
  }
  return {};
}

void StudioApp::RefreshLibrary() {
  std::vector<std::wstring> roots;
  if (!m_config.weMyProjectsDir.empty()) roots.push_back(m_config.weMyProjectsDir);
  if (!m_config.weWorkshopDir.empty()) roots.push_back(m_config.weWorkshopDir);
  for (const auto& extra : m_config.extraFolders) roots.push_back(extra);

  const std::wstring prevPath = ToLowerWide(m_activeCharDir.wstring());
  m_allChars = ScanLibrary(roots);

  m_selectedIndex = -1;
  if (!prevPath.empty()) {
    for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
      if (ToLowerWide(m_allChars[i].fullPath) == prevPath) {
        m_selectedIndex = i;
        break;
      }
    }
  }
  if (m_selectedIndex < 0 && !m_allChars.empty()) {
    m_selectedIndex = 0;
    m_activeCharDir = fs::path(m_allChars[0].fullPath);
  }
  PushLibraryData();
  if (m_selectedIndex >= 0) PushCharProperties(m_selectedIndex);
}

void StudioApp::SelectInitialCharacter() {
  if (m_allChars.empty()) return;
  int pick = 0;
  if (!m_config.lastCharacterDir.empty()) {
    const std::wstring target = ToLowerWide(m_config.lastCharacterDir);
    for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
      if (ToLowerWide(m_allChars[i].fullPath) == target) {
        pick = i;
        break;
      }
    }
  }
  SelectCharacter(pick);
}

void StudioApp::SelectCharacter(int charIdx) {
  if (charIdx < 0 || charIdx >= static_cast<int>(m_allChars.size())) return;
  const auto& ch = m_allChars[charIdx];
  m_selectedIndex = charIdx;
  m_activeCharDir = fs::path(ch.fullPath);

  m_config.lastCharacterDir = ch.fullPath;
  SaveConfig(m_config);

  const std::wstring title = L"Shittim Chest Studio — " + ch.title;
  SetWindowTextW(m_hwnd, title.c_str());

  if (m_viewMode == ViewMode::Library) {
    PushCharProperties(charIdx);
  } else {
    UpdateStudioOverlayState();
  }
}

void StudioApp::SelectCharacterByPath(const std::wstring& fullPath) {
  const std::wstring target = ToLowerWide(fullPath);
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    if (ToLowerWide(m_allChars[i].fullPath) == target) {
      SelectCharacter(i);
      PushLibraryData();
      return;
    }
  }
}

void StudioApp::SwitchToLibrary() {
  m_viewMode = ViewMode::Library;
  if (m_webview) {
    m_webview->Navigate(kLibraryUrl);
  }
}

void StudioApp::SwitchToStudio(int charIdx) {
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    SelectCharacter(charIdx);
  }
  if (m_activeCharDir.empty()) return;

  // Prefer Native D3D11 Studio (ba_l2d_windows.exe --studio) when available.
  const fs::path nativeExe = ResolveNativePlayerExe();
  if (!nativeExe.empty() && fs::exists(nativeExe)) {
    std::wstring cmd = L"\"" + nativeExe.wstring() + L"\" --studio --char \"" + m_activeCharDir.wstring() + L"\"";
    if (UseDiscreteGpuForStudio(m_config.gpuPreference)) {
      cmd += L" --gpu dgpu";
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
    cmdBuf.push_back(L'\0');
    if (CreateProcessW(nativeExe.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW, nullptr, nativeExe.parent_path().c_str(), &si, &pi)) {
      CloseHandle(pi.hThread);
      CloseHandle(pi.hProcess);
      std::string title = WideToUtf8(m_activeCharDir.filename().wstring());
      if (m_selectedIndex >= 0 && m_selectedIndex < static_cast<int>(m_allChars.size())) {
        title = WideToUtf8(m_allChars[m_selectedIndex].title);
      }
      SendToast("Opened " + title + " in Native D3D11 Studio", "ok");
      return;
    }
  }

  // Fallback to bundled WebView2 dist-studio/ if native executable is unavailable.
  m_viewMode = ViewMode::Studio;
  if (m_webview) {
    m_webview->Navigate(kEntryUrl);
  }
}

void StudioApp::ReloadViewport() {
  if (!m_webview) return;
  m_webview->Navigate(m_viewMode == ViewMode::Studio ? kEntryUrl : kLibraryUrl);
}

void StudioApp::SendToast(const std::string& message, const std::string& kind) {
  if (!m_webview || m_viewMode != ViewMode::Library) return;
  json msg = {{"type", "toast"}, {"kind", kind}, {"message", message}};
  m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::PushLibraryData() {
  if (!m_webview || m_viewMode != ViewMode::Library) return;

  json arr = json::array();
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    const auto& ch = m_allChars[i];
    arr.push_back({
        {"index", i},
        {"title", WideToUtf8(ch.title)},
        {"folderName", WideToUtf8(ch.folderName)},
        {"fullPath", WideToUtf8(ch.fullPath)},
        {"sid", WideToUtf8(ch.sid)},
        {"workshopId", WideToUtf8(ch.workshopId)},
        {"hasPreview", !FindCharacterPreviewFile(ch).empty()},
    });
  }
  const bool openExport = m_openExportOnLibraryReady;
  m_openExportOnLibraryReady = false;
  const bool openShittimSettings = m_openSettingsOnLibraryReady;
  m_openSettingsOnLibraryReady = false;
  json msg = {
      {"type", "libraryData"},
      {"selectedIndex", m_selectedIndex},
      {"gpuPreference", m_config.gpuPreference},
      {"weMyProjectsDir", WideToUtf8(m_config.weMyProjectsDir)},
      {"weWorkshopDir", WideToUtf8(m_config.weWorkshopDir)},
      {"startFullscreen", m_config.startFullscreen},
      {"isFullscreen", m_isFullscreen},
      {"launchOnStartup", IsLaunchOnStartupEnabled()},
      {"playbackOtherFocused", m_config.playbackOtherFocused},
      {"playbackOtherMaximized", m_config.playbackOtherMaximized},
      {"playbackOtherFullscreen", m_config.playbackOtherFullscreen},
      {"playbackOtherPlayingAudio", m_config.playbackOtherPlayingAudio},
      {"playbackDisplayAsleep", m_config.playbackDisplayAsleep},
      {"playbackOnBattery", m_config.playbackOnBattery},
      {"baadDir", WideToUtf8(m_config.baadDir)},
      {"assetStudioCliPath", WideToUtf8(m_config.assetStudioCliPath)},
      {"openExportModal", openExport},
      {"openShittimSettings", openShittimSettings},
      {"chars", std::move(arr)},
  };
  m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::PushWallpaperState() {
  if (!m_webview) return;

  const bool running = m_wallpaperHost.IsRunning();
  const fs::path wpDir = running ? m_wallpaperHost.GetCharacterDir() : fs::path{};
  std::wstring wpTitle = wpDir.filename().wstring();
  if (running) {
    const std::wstring key = ToLowerWide(wpDir.wstring());
    for (const auto& ch : m_allChars) {
      if (ToLowerWide(ch.fullPath) == key) {
        wpTitle = ch.title;
        break;
      }
    }
  }

  if (m_viewMode == ViewMode::Library) {
    json msg = {
        {"type", "wallpaperState"},
        {"state",
         {
             {"running", running},
             {"paused", running && m_wallpaperHost.IsManualPaused()},
             {"muted", m_config.wallpaperMuted},
             {"fps", m_config.wallpaperFps},
             {"charDir", WideToUtf8(wpDir.wstring())},
             {"title", WideToUtf8(wpTitle)},
         }},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
  } else {
    UpdateStudioOverlayState();
  }
}

void StudioApp::PushCharProperties(int charIdx) {
  if (!m_webview || m_viewMode != ViewMode::Library) return;
  if (charIdx < 0 || charIdx >= static_cast<int>(m_allChars.size())) return;

  const fs::path charDir(m_allChars[charIdx].fullPath);
  const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  const auto props = LoadProjectProperties(charDir, tplDir);

  json arr = json::array();
  for (const auto& p : props) {
    arr.push_back({
        {"key", p.key},
        {"text", p.text},
        {"type", p.type},
        {"condition", p.condition},
        {"minVal", p.minVal},
        {"maxVal", p.maxVal},
        {"step", p.step},
        {"defaultValue", p.defaultValue},
        {"currentValue", p.currentValue},
    });
  }

  json msg = {
      {"type", "charProperties"},
      {"index", charIdx},
      {"props", std::move(arr)},
  };
  m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::UpdateStudioOverlayState() {
  if (!m_webview || m_viewMode != ViewMode::Studio) return;

  json chars = json::array();
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    chars.push_back({
        {"index", i},
        {"title", WideToUtf8(m_allChars[i].title)},
    });
  }
  const bool isLive = m_wallpaperHost.IsRunning() && !m_activeCharDir.empty() &&
                      MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(m_activeCharDir);

  json msg = {
      {"type", "studioOverlayState"},
      {"selectedIndex", m_selectedIndex},
      {"isLive", isLive},
      {"chars", std::move(chars)},
  };
  m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::OpenCharacterFolder(int charIdx) {
  std::wstring dir;
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    dir = m_allChars[charIdx].fullPath;
  } else if (!m_activeCharDir.empty()) {
    dir = m_activeCharDir.wstring();
  } else {
    dir = m_config.weMyProjectsDir.empty() ? kDefaultLibraryRoot : m_config.weMyProjectsDir;
  }
  ShellExecuteW(m_hwnd, L"explore", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void StudioApp::StartWallpaperForIndex(int charIdx) {
  fs::path charDir;
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    charDir = m_allChars[charIdx].fullPath;
  } else if (!m_activeCharDir.empty()) {
    charDir = m_activeCharDir;
  } else if (!m_config.lastWallpaperDir.empty()) {
    charDir = m_config.lastWallpaperDir;
  }

  std::error_code ec;
  if (charDir.empty() || !fs::is_directory(charDir, ec)) {
    SendToast("Select a character first.", "error");
    return;
  }

  const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
  const fs::path prodDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
  const fs::path tplDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
  if (!m_wallpaperHost.Start(GetModuleHandleW(nullptr), prodDir, tplDir, charDir,
                             m_config.wallpaperFps, m_config.wallpaperMuted,
                             UseDiscreteGpuForWallpaper(m_config.gpuPreference), m_hwnd)) {
    SendToast("Failed to start desktop wallpaper host.", "error");
    return;
  }

  m_config.lastWallpaperDir = charDir.wstring();
  SaveConfig(m_config);
  PushWallpaperState();
}

void StudioApp::StopWallpaper() {
  m_wallpaperHost.Stop();
  PushWallpaperState();
}

void StudioApp::ApplyPropertiesToViews(const fs::path& charDir, const std::string& jsonPayload) {
  const std::string key = MakeCharacterKey(charDir);
  if (m_webview && m_viewMode == ViewMode::Studio && !m_activeCharDir.empty() &&
      MakeCharacterKey(m_activeCharDir) == key) {
    const std::wstring js = L"window.wallpaperPropertyListener && window.wallpaperPropertyListener.applyUserProperties && "
                            L"window.wallpaperPropertyListener.applyUserProperties(" +
                            Utf8ToWide(jsonPayload) + L");";
    m_webview->ExecuteScript(js.c_str(), nullptr);
  }
  if (m_wallpaperHost.IsRunning() && MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == key) {
    m_wallpaperHost.applyUserProperties(jsonPayload);
  }
}

void StudioApp::OnOpenSettings(const fs::path& charDirOverride) {
  fs::path target = charDirOverride;
  if (target.empty()) target = m_activeCharDir;
  if (target.empty() && m_wallpaperHost.IsRunning()) target = m_wallpaperHost.GetCharacterDir();
  if (target.empty() && !m_config.lastWallpaperDir.empty()) target = m_config.lastWallpaperDir;

  std::error_code ec;
  if (target.empty() || !fs::is_directory(target, ec)) {
    MessageBoxW(m_hwnd, L"Select a character first.", L"Settings", MB_OK | MB_ICONINFORMATION);
    return;
  }

  const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  std::wstring charTitle;
  const std::wstring targetKey = ToLowerWide(target.lexically_normal().wstring());
  for (const auto& ch : m_allChars) {
    if (ToLowerWide(fs::path(ch.fullPath).lexically_normal().wstring()) == targetKey && !ch.title.empty()) {
      charTitle = ch.title;
      break;
    }
  }
  if (charTitle.empty()) {
    std::ifstream pf(target / L"project.json", std::ios::binary);
    if (pf) {
      try {
        json pj = json::parse(pf);
        if (pj.is_object() && pj.contains("title") && pj["title"].is_string()) {
          charTitle = Utf8ToWide(pj["title"].get<std::string>());
        }
      } catch (...) {}
    }
  }
  if (charTitle.empty()) charTitle = target.filename().wstring();
  ShowPropertiesDialog(m_hwnd, target, tplDir, charTitle,
                       [this, target](const std::string& payload) {
                         ApplyPropertiesToViews(target, payload);
                       });
  if (m_selectedIndex >= 0 && m_viewMode == ViewMode::Library) {
    PushCharProperties(m_selectedIndex);
  }
}

void StudioApp::InitTrayIcon() {
  if (m_trayAdded) return;
  m_trayIcon = {};
  m_trayIcon.cbSize = sizeof(m_trayIcon);
  m_trayIcon.hWnd = m_hwnd;
  m_trayIcon.uID = 1;
  m_trayIcon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
  m_trayIcon.uCallbackMessage = WM_APP_TRAY;
  HICON trayIcon = static_cast<HICON>(LoadImageW(
      GetModuleHandleW(nullptr), MAKEINTRESOURCEW(101), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
  m_trayIcon.hIcon = trayIcon ? trayIcon : LoadIconW(nullptr, IDI_APPLICATION);
  wcscpy_s(m_trayIcon.szTip, L"Shittim Chest Studio");
  m_trayAdded = Shell_NotifyIconW(NIM_ADD, &m_trayIcon) == TRUE;
}

void StudioApp::RemoveTrayIcon() {
  if (!m_trayAdded) return;
  Shell_NotifyIconW(NIM_DELETE, &m_trayIcon);
  m_trayAdded = false;
}

void StudioApp::ShowTrayMenu() {
  HMENU menu = CreatePopupMenu();
  if (!menu) return;

  const bool running = m_wallpaperHost.IsRunning();
  const UINT wpFlags = MF_STRING | (running ? 0 : MF_GRAYED);

  AppendMenuW(menu, MF_STRING, kTrayOpen, L"Open Shittim Chest");
  AppendMenuW(menu, MF_STRING, kTrayShittimSettings, L"Shittim Chest Settings...");
  AppendMenuW(menu, (running || !m_activeCharDir.empty() || !m_config.lastWallpaperDir.empty()) ? MF_STRING : (MF_STRING | MF_GRAYED),
              kTraySettings, L"Wallpaper Settings...");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, wpFlags, kTrayPause,
              m_wallpaperHost.IsManualPaused() ? L"Resume Wallpaper" : L"Pause Wallpaper");
  AppendMenuW(menu, MF_STRING | (m_config.wallpaperMuted ? MF_CHECKED : 0), kTrayMute,
              m_config.wallpaperMuted ? L"Unmute Audio" : L"Mute Audio");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, MF_STRING | (m_config.wallpaperFps == 30 ? MF_CHECKED : 0), kTrayFps30, L"FPS: 30");
  AppendMenuW(menu, MF_STRING | (m_config.wallpaperFps == 60 ? MF_CHECKED : 0), kTrayFps60, L"FPS: 60");
  AppendMenuW(menu, MF_STRING | (m_config.wallpaperFps == 0 ? MF_CHECKED : 0), kTrayFpsUnlimited, L"FPS: Unlimited");
  AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
  AppendMenuW(menu, wpFlags, kTrayStop, L"Stop Wallpaper");
  AppendMenuW(menu, MF_STRING, kTrayExit, L"Exit");

  POINT pt{};
  GetCursorPos(&pt);
  SetForegroundWindow(m_hwnd);
  const UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, m_hwnd, nullptr);
  DestroyMenu(menu);

  switch (cmd) {
    case kTrayOpen:
      ShowStudioWindow();
      break;
    case kTrayShittimSettings:
      if (m_webview) {
        ShowStudioWindow();
        json msg = {{"type", "openShittimSettings"}};
        m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
      } else {
        m_openSettingsOnLibraryReady = true;
        ShowStudioWindow();
      }
      break;
    case kTraySettings:
      OnOpenSettings(m_wallpaperHost.IsRunning() ? m_wallpaperHost.GetCharacterDir() : fs::path{});
      break;
    case kTrayPause:
      m_wallpaperHost.SetManualPaused(!m_wallpaperHost.IsManualPaused());
      PushWallpaperState();
      break;
    case kTrayMute:
      m_config.wallpaperMuted = !m_config.wallpaperMuted;
      SaveConfig(m_config);
      m_wallpaperHost.SetMuted(m_config.wallpaperMuted);
      PushWallpaperState();
      break;
    case kTrayFps30:
      m_config.wallpaperFps = 30;
      SaveConfig(m_config);
      m_wallpaperHost.SetFps(30);
      PushWallpaperState();
      break;
    case kTrayFps60:
      m_config.wallpaperFps = 60;
      SaveConfig(m_config);
      m_wallpaperHost.SetFps(60);
      PushWallpaperState();
      break;
    case kTrayFpsUnlimited:
      m_config.wallpaperFps = 0;
      SaveConfig(m_config);
      m_wallpaperHost.SetFps(0);
      PushWallpaperState();
      break;
    case kTrayStop:
      StopWallpaper();
      break;
    case kTrayExit:
      ExitApp();
      break;
  }
}

void StudioApp::ShowStudioWindow() {
  ShowWindow(m_hwnd, SW_SHOW);
  if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
  SetForegroundWindow(m_hwnd);
  if (!m_controller) InitWebView();
}

void StudioApp::ApplyFullscreen(bool enabled) {
  if (!m_hwnd || enabled == m_isFullscreen) return;
  DWORD style = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
  if (enabled) {
    MONITORINFO mi{sizeof(MONITORINFO)};
    if (GetWindowPlacement(m_hwnd, &m_savedPlacement) &&
        GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
      SetWindowLongPtrW(m_hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
      SetWindowPos(m_hwnd, HWND_TOP,
                   mi.rcMonitor.left, mi.rcMonitor.top,
                   mi.rcMonitor.right - mi.rcMonitor.left,
                   mi.rcMonitor.bottom - mi.rcMonitor.top,
                   SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
      m_isFullscreen = true;
    }
  } else {
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, (style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
    SetWindowPlacement(m_hwnd, &m_savedPlacement);
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    m_isFullscreen = false;
  }
  Layout();
  if (m_webview) {
    json msg = {{"type", "fullscreenState"}, {"isFullscreen", m_isFullscreen}};
    m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
  }
}

void StudioApp::DestroyStudioWebView() {
  m_webviewSuspended = false;
  if (m_controller) {
    m_controller->Close();
    m_controller.Reset();
  }
  m_webview.Reset();
  m_env.Reset();
}

void StudioApp::ExitApp() {
  if (m_exiting) return;
  m_exiting = true;
  m_wallpaperHost.Stop();
  RemoveTrayIcon();
  DestroyStudioWebView();
  DestroyWindow(m_hwnd);
}

void StudioApp::InitWebView() {
  const bool useDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
  const std::wstring userDataDir = GetWebViewUserDataDir(useDgpu);
  ComPtr<ICoreWebView2EnvironmentOptions> envOpts;
  if (useDgpu) {
    auto opts = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
    opts->put_AdditionalBrowserArguments(L"--force_high_performance_gpu");
    envOpts = opts;
  }
  CreateCoreWebView2EnvironmentWithOptions(
      nullptr,
      userDataDir.empty() ? nullptr : userDataDir.c_str(),
      envOpts.Get(),
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [this](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env) return hr;
            m_env = env;
            return env->CreateCoreWebView2Controller(
                m_hwnd,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [this](HRESULT chr, ICoreWebView2Controller* controller) -> HRESULT {
                      if (FAILED(chr) || !controller) return chr;
                      m_controller = controller;
                      controller->get_CoreWebView2(&m_webview);
                      ConfigureWebView();
                      Layout();
                      ReloadViewport();
                      return S_OK;
                    })
                    .Get());
          })
          .Get());
}

void StudioApp::ConfigureWebView() {
  if (!m_webview) return;

  m_webview->AddWebResourceRequestedFilter(L"https://ba-studio.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

  EventRegistrationToken tok{};
  m_webview->add_WebResourceRequested(
      Callback<ICoreWebView2WebResourceRequestedEventHandler>(
          [this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
            HandleWebResourceRequested(args);
            return S_OK;
          })
          .Get(),
      &tok);

  const wchar_t* gpuScript = UseDiscreteGpuForStudio(m_config.gpuPreference)
                                 ? L"window.__baGpuPreference = 'high-performance';"
                                 : L"window.__baGpuPreference = 'low-power';";
  m_webview->AddScriptToExecuteOnDocumentCreated(gpuScript, nullptr);
  m_webview->AddScriptToExecuteOnDocumentCreated(kDevSaveShimScript, nullptr);

  m_webview->add_WebMessageReceived(
      Callback<ICoreWebView2WebMessageReceivedEventHandler>(
          [this](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
            HandleWebMessage(args);
            return S_OK;
          })
          .Get(),
      &tok);
}

void StudioApp::HandleWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args) {
  ComPtr<ICoreWebView2WebResourceRequest> req;
  if (FAILED(args->get_Request(&req)) || !req) return;

  LPWSTR rawUri = nullptr;
  if (FAILED(req->get_Uri(&rawUri)) || !rawUri) return;
  std::wstring uri(rawUri);
  CoTaskMemFree(rawUri);

  auto respondStatus = [&](int code, const wchar_t* reason) {
    ComPtr<ICoreWebView2WebResourceResponse> resp;
    if (SUCCEEDED(m_env->CreateWebResourceResponse(
            nullptr, code, reason, L"Access-Control-Allow-Origin: *\r\nCache-Control: no-store", &resp))) {
      args->put_Response(resp.Get());
    }
  };

  if (!uri.starts_with(kOriginUrl)) return;
  std::wstring_view tail(uri);
  tail.remove_prefix(wcslen(kOriginUrl));

  const size_t cut = tail.find_first_of(L"?#");
  if (cut != std::wstring_view::npos) tail = tail.substr(0, cut);

  std::wstring rel = UrlDecodeToWide(tail);
  if (rel.empty() || rel == L"/") rel = L"index.html";
  if (rel.front() == L'/') rel.erase(0, 1);

  if (rel.find(L"..") != std::wstring::npos || rel.find(L'\\') != std::wstring::npos) {
    respondStatus(400, L"Bad Request");
    return;
  }

  auto serveFile = [&](const fs::path& filePath, const wchar_t* extraHeaders) {
    std::error_code ec;
    if (filePath.empty() || !fs::is_regular_file(filePath, ec)) {
      respondStatus(404, L"Not Found");
      return;
    }
    ComPtr<IStream> stream;
    if (FAILED(SHCreateStreamOnFileEx(filePath.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
                                      FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream))) {
      respondStatus(404, L"Not Found");
      return;
    }
    const std::wstring headers = std::wstring(L"Content-Type: ") + MimeForPath(filePath) + extraHeaders;
    ComPtr<ICoreWebView2WebResourceResponse> resp;
    if (SUCCEEDED(m_env->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &resp))) {
      args->put_Response(resp.Get());
    }
  };

  // Built-in Shittim Chest OS Library UI
  if (rel == L"__ui/index.html") {
    const std::string html = GetStudioUiHtml();
    ComPtr<IStream> stream;
    stream.Attach(SHCreateMemStream(reinterpret_cast<const BYTE*>(html.data()),
                                    static_cast<UINT>(html.size())));
    if (!stream) {
      respondStatus(500, L"Internal Server Error");
      return;
    }
    ComPtr<ICoreWebView2WebResourceResponse> resp;
    if (SUCCEEDED(m_env->CreateWebResourceResponse(
            stream.Get(), 200, L"OK",
            L"Content-Type: text/html; charset=utf-8\r\nCache-Control: no-store", &resp))) {
      args->put_Response(resp.Get());
    }
    return;
  }

  // Shittim Chest static, Spine 4.2, and voice assets: /__ui/shittim/<relpath>
  if (rel.starts_with(L"__ui/shittim/")) {
    const std::wstring subPath = rel.substr(13);
    if (subPath.empty() || subPath.front() == L'/' ||
        subPath.find(L"..") != std::wstring::npos ||
        subPath.find(L'\\') != std::wstring::npos ||
        subPath.find(L':') != std::wstring::npos) {
      respondStatus(400, L"Bad Request");
      return;
    }
    const fs::path shittimDir(m_config.shittimAssetsDir.empty()
                                  ? ResolveDefaultEnginePaths().shittimAssetsDir
                                  : m_config.shittimAssetsDir);
    serveFile(shittimDir.empty() ? fs::path{} : (shittimDir / fs::path(subPath)).lexically_normal(),
              L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: private, max-age=3600");
    return;
  }

  // Spine 4.2 WebGL runtime served directly from engineProdDir (zero duplicate bundle)
  if (rel == L"__ui/js/spine-webgl-4.2.js") {
    const fs::path prodDir(m_config.engineProdDir.empty()
                               ? ResolveDefaultEnginePaths().engineProdDir
                               : m_config.engineProdDir);
    serveFile(prodDir.empty() ? fs::path{} : (prodDir / L"js" / L"spine-webgl-4.2.js").lexically_normal(),
              L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: private, max-age=3600");
    return;
  }

  // Character thumbnail endpoint: /__thumb/<index>
  if (rel.starts_with(L"__thumb/")) {
    int idx = -1;
    try {
      idx = std::stoi(rel.substr(8));
    } catch (...) {
      respondStatus(400, L"Bad Request");
      return;
    }
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      respondStatus(404, L"Not Found");
      return;
    }
    serveFile(FindCharacterPreviewFile(m_allChars[idx]),
              L"\r\nCache-Control: private, max-age=300");
    return;
  }

  const fs::path baseDir = IsEngineAsset(rel) ? fs::path(m_config.engineDistDir) : m_activeCharDir;
  if (baseDir.empty()) {
    respondStatus(404, L"Not Found");
    return;
  }

  serveFile((baseDir / fs::path(rel)).lexically_normal(),
            L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store");
}

void StudioApp::HandleWebMessage(ICoreWebView2WebMessageReceivedEventArgs* args) {
  LPWSTR rawJson = nullptr;
  if (FAILED(args->get_WebMessageAsJson(&rawJson)) || !rawJson) return;
  const std::string utf8 = WideToUtf8(rawJson);
  CoTaskMemFree(rawJson);

  json msg;
  try {
    msg = json::parse(utf8);
  } catch (...) {
    return;
  }
  if (!msg.is_object()) return;

  const std::string type = msg.value("type", "");

  if (type == "devSave") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const SaveResult res = HandleDevSave(m_activeCharDir, msg);
    json reply = {
        {"type", "devSaveResult"},
        {"id", idVal},
        {"ok", res.ok},
        {"path", res.path},
        {"error", res.error},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
    return;
  }

  if (type == "uiReady") {
    PushLibraryData();
    PushWallpaperState();
    if (m_selectedIndex >= 0) PushCharProperties(m_selectedIndex);
  } else if (type == "studioOverlayReady") {
    UpdateStudioOverlayState();
  } else if (type == "selectChar") {
    SelectCharacter(msg.value("index", -1));
  } else if (type == "openStudio" || type == "switchStudioChar") {
    SwitchToStudio(msg.value("index", m_selectedIndex));
  } else if (type == "backToLibrary") {
    SwitchToLibrary();
  } else if (type == "reloadStudio") {
    ReloadViewport();
  } else if (type == "refreshLibrary") {
    RefreshLibrary();
    PushWallpaperState();
  } else if (type == "openFolder") {
    OpenCharacterFolder(msg.value("index", m_selectedIndex));
  } else if (type == "openPath") {
    const std::wstring p = Utf8ToWide(msg.value("path", ""));
    if (!p.empty()) ShellExecuteW(m_hwnd, L"explore", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  } else if (type == "exportActiveWE") {
    m_openExportOnLibraryReady = true;
    SwitchToLibrary();
  } else if (type == "browsePreview") {
    const std::wstring chosen = BrowsePreviewFile(m_hwnd);
    json reply = {{"type", "previewPicked"}, {"path", WideToUtf8(chosen)}};
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
  } else if (type == "browseRawFolder") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select Raw Extracted Character Folder");
    const std::wstring baseName = chosen.empty() ? L"" : fs::path(chosen).filename().wstring();
    json reply = {
        {"type", "rawFolderPicked"},
        {"path", WideToUtf8(chosen)},
        {"folderName", WideToUtf8(baseName)},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
  } else if (type == "browseBaadDir") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select BAAD Folder (containing baad.exe & baax.exe)");
    if (!chosen.empty()) {
      m_config.baadDir = chosen;
      SaveConfig(m_config);
    }
    json reply = {{"type", "toolPathPicked"}, {"target", "baadDir"}, {"path", WideToUtf8(chosen)}};
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
  } else if (type == "browseAssetStudioCli") {
    const std::wstring chosen = BrowseExeFile(m_hwnd, L"Locate AssetStudio.CLI.exe");
    if (!chosen.empty()) {
      m_config.assetStudioCliPath = chosen;
      SaveConfig(m_config);
    }
    json reply = {{"type", "toolPathPicked"}, {"target", "assetStudioCli"}, {"path", WideToUtf8(chosen)}};
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
  } else if (type == "browseBundleFolder") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select Local .bundle Folder (optional)");
    const std::wstring baseName = chosen.empty() ? L"" : fs::path(chosen).filename().wstring();
    json reply = {
        {"type", "toolPathPicked"},
        {"target", "bundleDir"},
        {"path", WideToUtf8(chosen)},
        {"folderName", WideToUtf8(baseName)},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
  } else if (type == "exportWESubmit") {
    const int idx = msg.value("index", m_selectedIndex);
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      json err = {{"type", "modalError"}, {"modal", "export"}, {"error", "Select a character first."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      json err = {{"type", "modalError"}, {"modal", "export"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    ExportOptions opts;
    opts.sourceCharDir = m_allChars[idx].fullPath;
    opts.weMyProjectsDir = m_config.weMyProjectsDir.empty() ? kDefaultLibraryRoot : m_config.weMyProjectsDir;
    opts.engineProdDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    opts.templateDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
    opts.targetFolderName = folderName;
    opts.title = msg.value("title", "");
    const std::wstring prev = Utf8ToWide(msg.value("previewPath", ""));
    if (!prev.empty()) opts.optionalPreviewFile = prev;
    opts.preserveWorkshopId = msg.value("preserveWorkshopId", true);

    const ExportResult res = exportToWallpaperEngine(opts);
    if (!res.ok) {
      json err = {{"type", "modalError"}, {"modal", "export"}, {"error", res.error}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    RefreshLibrary();
    json ok = {
        {"type", "modalSuccess"},
        {"modal", "export"},
        {"message", "Exported to " + WideToUtf8(res.targetDir.filename().wstring())},
        {"actionPath", WideToUtf8(res.targetDir.wstring())},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(ok.dump()).c_str());
  } else if (type == "importNewSubmit") {
    const std::wstring rawDir = Utf8ToWide(msg.value("rawDir", ""));
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (rawDir.empty() || !fs::is_directory(rawDir)) {
      json err = {{"type", "modalError"}, {"modal", "import"}, {"error", "Raw character folder does not exist."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      json err = {{"type", "modalError"}, {"modal", "import"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot = m_config.weMyProjectsDir.empty() ? kDefaultLibraryRoot : m_config.weMyProjectsDir;
    const fs::path targetDir = (weRoot / folderName).lexically_normal();
    const fs::path engineProd = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    const fs::path templateDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;

    const fs::path nativePlayer = ResolveNativePlayerExe();
    const ImportResult res = importNewCharacter(rawDir, targetDir, msg.value("title", ""), engineProd, templateDir, nativePlayer);
    if (!res.ok) {
      json err = {{"type", "modalError"}, {"modal", "import"}, {"error", res.error}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    RefreshLibrary();
    SelectCharacterByPath(res.targetDir.wstring());
    json ok = {
        {"type", "modalSuccess"},
        {"modal", "import"},
        {"message", "Imported " + WideToUtf8(res.targetDir.filename().wstring())},
        {"actionPath", WideToUtf8(res.targetDir.wstring())},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(ok.dump()).c_str());
  } else if (type == "importExtractSubmit") {
    if (m_importRunning.load()) {
      json err = {{"type", "modalError"}, {"modal", "import"}, {"error", "An extraction is already running."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (!IsSafeFolderName(folderName)) {
      json err = {{"type", "modalError"}, {"modal", "import"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    const std::wstring baadDirW = Utf8ToWide(msg.value("baadDir", ""));
    const std::wstring cliPathW = Utf8ToWide(msg.value("assetStudioCliPath", ""));
    if (!baadDirW.empty() || !cliPathW.empty()) {
      if (!baadDirW.empty()) m_config.baadDir = baadDirW;
      if (!cliPathW.empty()) m_config.assetStudioCliPath = cliPathW;
      SaveConfig(m_config);
    }

    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot = m_config.weMyProjectsDir.empty() ? kDefaultLibraryRoot : m_config.weMyProjectsDir;
    ExtractBundleOptions opts;
    opts.baadDir = baadDirW;
    opts.assetStudioCliPath = cliPathW;
    opts.nativePlayerExe = ResolveNativePlayerExe();
    opts.charId = msg.value("charId", "");
    opts.bgmTrack = msg.value("bgmTrack", "");
    opts.localBundleDir = Utf8ToWide(msg.value("bundleDir", ""));
    opts.server = msg.value("server", "japan");
    opts.platform = msg.value("platform", "windows");
    opts.targetDir = (weRoot / folderName).lexically_normal();
    opts.title = msg.value("title", "");
    opts.engineProdDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    opts.templateDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;

    if (m_importThread.joinable()) m_importThread.join();
    m_importRunning = true;
    HWND hwnd = m_hwnd;
    m_importThread = std::thread([hwnd, opts = std::move(opts)]() mutable {
      opts.onLog = [hwnd](const std::string& line) {
        auto* payload = new std::string(line);
        if (!PostMessageW(hwnd, WM_APP_IMPORT_LOG, 0, reinterpret_cast<LPARAM>(payload))) {
          delete payload;
        }
      };
      auto* res = new ImportResult(extractBundleAndImport(opts));
      if (!PostMessageW(hwnd, WM_APP_IMPORT_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
      }
    });
  } else if (type == "deleteCharacterConfirm") {
    const int idx = msg.value("index", -1);
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      json err = {{"type", "modalError"}, {"modal", "delete"}, {"error", "Invalid wallpaper selection."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    const CharacterEntry target = m_allChars[idx];
    const fs::path targetDir(target.fullPath);
    if (m_wallpaperHost.IsRunning() &&
        MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(targetDir)) {
      StopWallpaper();
    }
    if (MakeCharacterKey(m_activeCharDir) == MakeCharacterKey(targetDir)) {
      m_activeCharDir.clear();
    }
    std::wstring fromPath = targetDir.wstring();
    fromPath.push_back(L'\0');
    fromPath.push_back(L'\0');
    SHFILEOPSTRUCTW op{};
    op.hwnd = m_hwnd;
    op.wFunc = FO_DELETE;
    op.pFrom = fromPath.c_str();
    op.fFlags = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI;
    const int shRes = SHFileOperationW(&op);
    if (shRes != 0 || op.fAnyOperationsAborted) {
      json err = {{"type", "modalError"}, {"modal", "delete"},
                  {"error", "Failed to move folder to Recycle Bin (code " + std::to_string(shRes) + "). Close any app using its files."}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(err.dump()).c_str());
      return;
    }
    RefreshLibrary();
    if (m_allChars.empty()) {
      m_selectedIndex = -1;
    } else if (m_selectedIndex >= static_cast<int>(m_allChars.size())) {
      m_selectedIndex = static_cast<int>(m_allChars.size()) - 1;
    }
    PushLibraryData();
    if (m_selectedIndex >= 0) PushCharProperties(m_selectedIndex);
    json ok = {
        {"type", "modalSuccess"},
        {"modal", "delete"},
        {"message", "Moved \"" + WideToUtf8(target.title) + "\" to Recycle Bin."},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(ok.dump()).c_str());
  } else if (type == "updateAllConfirm") {
    const fs::path engineProd = m_config.engineProdDir.empty() ? ResolveDefaultEnginePaths().engineProdDir : m_config.engineProdDir;
    const BatchUpdateResult res = batchUpdateEngines(m_allChars, engineProd);
    std::string summary = "Updated " + std::to_string(res.updated) + ", skipped " + std::to_string(res.skipped);
    if (!res.errors.empty()) {
      summary += ", errors: " + std::to_string(res.errors.size()) + " (" + res.errors.front() + ")";
    }
    SendToast(summary, res.errors.empty() ? "success" : "error");
  } else if (type == "setWallpaper") {
    StartWallpaperForIndex(msg.value("index", m_selectedIndex));
  } else if (type == "stopWallpaper") {
    StopWallpaper();
  } else if (type == "toggleStudioWallpaper") {
    const bool isLive = m_wallpaperHost.IsRunning() && !m_activeCharDir.empty() &&
                        MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(m_activeCharDir);
    if (isLive) {
      StopWallpaper();
    } else {
      StartWallpaperForIndex(m_selectedIndex);
    }
  } else if (type == "togglePause") {
    if (m_wallpaperHost.IsRunning()) {
      m_wallpaperHost.SetManualPaused(!m_wallpaperHost.IsManualPaused());
      PushWallpaperState();
    }
  } else if (type == "toggleMute") {
    m_config.wallpaperMuted = !m_config.wallpaperMuted;
    SaveConfig(m_config);
    m_wallpaperHost.SetMuted(m_config.wallpaperMuted);
    PushWallpaperState();
  } else if (type == "setFps") {
    const int fps = msg.value("fps", 30);
    m_config.wallpaperFps = fps;
    SaveConfig(m_config);
    m_wallpaperHost.SetFps(fps);
    PushWallpaperState();
  } else if (type == "setGpuPreference") {
    const std::string next = msg.value("value", "igpu");
    if ((next == "igpu" || next == "dgpu") && next != m_config.gpuPreference) {
      const bool oldStudioDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
      const bool oldWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
      m_config.gpuPreference = next;
      SaveConfig(m_config);
      const bool newStudioDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
      const bool newWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
      if (m_wallpaperHost.IsRunning() && oldWpDgpu != newWpDgpu) {
        const fs::path curWp = m_wallpaperHost.GetCharacterDir();
        const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
        const fs::path prodDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
        const fs::path tplDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
        m_wallpaperHost.Start(GetModuleHandleW(nullptr), prodDir, tplDir, curWp,
                              m_config.wallpaperFps, m_config.wallpaperMuted, newWpDgpu, m_hwnd);
      }
      if (oldStudioDgpu != newStudioDgpu) {
        DestroyStudioWebView();
        InitWebView();
      } else {
        PushLibraryData();
      }
    }
  } else if (type == "browseSettingsFolder") {
    const std::string target = msg.value("target", "projects");
    const wchar_t* title = (target == "workshop")
                               ? L"Select Steam Workshop folder (e.g. workshop\\content\\431960)"
                               : L"Select Projects folder (myprojects)";
    const std::wstring picked = PickFolderDialog(m_hwnd, title);
    if (!picked.empty() && m_webview && m_viewMode == ViewMode::Library) {
      json reply = {{"type", "settingsFolderPicked"}, {"target", target}, {"path", WideToUtf8(picked)}};
      m_webview->PostWebMessageAsJson(Utf8ToWide(reply.dump()).c_str());
    }
  } else if (type == "toggleFullscreen") {
    ApplyFullscreen(!m_isFullscreen);
  } else if (type == "hideToTray") {
    PostMessageW(m_hwnd, WM_APP_HIDE_TO_TRAY, 0, 0);
  } else if (type == "saveStudioSettings") {
    const std::string nextGpu = msg.value("gpuPreference", m_config.gpuPreference);
    const std::wstring nextProj = Utf8ToWide(msg.value("weMyProjectsDir", ""));
    const std::wstring nextWork = Utf8ToWide(msg.value("weWorkshopDir", ""));
    const bool nextFullscreen = msg.value("startFullscreen", m_config.startFullscreen);
    const bool hasStartup = msg.contains("launchOnStartup") && msg["launchOnStartup"].is_boolean();
    const bool nextStartup = hasStartup ? msg["launchOnStartup"].get<bool>() : IsLaunchOnStartupEnabled();

    const bool oldStudioDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
    const bool oldWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
    if (nextGpu == "igpu" || nextGpu == "dgpu") m_config.gpuPreference = nextGpu;
    m_config.weMyProjectsDir = nextProj;
    m_config.weWorkshopDir = nextWork;
    m_config.startFullscreen = nextFullscreen;
    auto applyPb = [&](const char* key, std::string& dst, bool allowMute, bool allowStop) {
      if (msg.contains(key) && msg[key].is_string()) {
        const std::string v = msg[key].get<std::string>();
        if (v == "keep_running" || v == "pause" || (allowMute && v == "mute") || (allowStop && v == "stop")) {
          dst = v;
        }
      }
    };
    applyPb("playbackOtherFocused", m_config.playbackOtherFocused, true, false);
    applyPb("playbackOtherMaximized", m_config.playbackOtherMaximized, true, true);
    applyPb("playbackOtherFullscreen", m_config.playbackOtherFullscreen, true, true);
    applyPb("playbackOtherPlayingAudio", m_config.playbackOtherPlayingAudio, true, false);
    applyPb("playbackDisplayAsleep", m_config.playbackDisplayAsleep, false, true);
    applyPb("playbackOnBattery", m_config.playbackOnBattery, false, true);
    SaveConfig(m_config);
    SyncPlaybackPolicyToHost();
    if (hasStartup) SetLaunchOnStartup(nextStartup);
    ApplyFullscreen(m_config.startFullscreen);

    const bool newStudioDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
    const bool newWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
    if (m_wallpaperHost.IsRunning() && oldWpDgpu != newWpDgpu) {
      const fs::path curWp = m_wallpaperHost.GetCharacterDir();
      const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
      const fs::path prodDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
      const fs::path tplDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
      m_wallpaperHost.Start(GetModuleHandleW(nullptr), prodDir, tplDir, curWp,
                            m_config.wallpaperFps, m_config.wallpaperMuted, newWpDgpu, m_hwnd);
    }
    if (oldStudioDgpu != newStudioDgpu) {
      DestroyStudioWebView();
      InitWebView();
    } else {
      RefreshLibrary();
      SendToast("Shittim Chest settings saved.", "success");
    }
  } else if (type == "setProp") {
    const int idx = msg.value("index", m_selectedIndex);
    const std::string key = msg.value("key", "");
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size()) && !key.empty() && msg.contains("value")) {
      const fs::path charDir(m_allChars[idx].fullPath);
      const std::string charKey = MakeCharacterKey(charDir);
      json overrides = LoadCharacterPropertyOverrides(charKey);
      overrides[key] = msg["value"];
      SaveCharacterPropertyOverrides(charKey, overrides);

      const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, tplDir);
      const json payload = BuildWePropertiesPayload(props);
      ApplyPropertiesToViews(charDir, payload.dump());
    }
  } else if (type == "resetProps") {
    const int idx = msg.value("index", m_selectedIndex);
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      const fs::path charDir(m_allChars[idx].fullPath);
      ResetCharacterPropertyOverrides(MakeCharacterKey(charDir));

      const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, tplDir);
      const json payload = BuildWePropertiesPayload(props);
      ApplyPropertiesToViews(charDir, payload.dump());
      PushCharProperties(idx);
    }
  }
}
