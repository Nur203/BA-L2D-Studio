#include "StudioApp.h"
#include "DevSaveBridge.h"
#include "ProjectProperties.h"
#include "PropertiesDialog.h"
#include "StudioUiHtml.h"
#include "WallpaperExporter.h"
#include "platform/StudioPlatform.h"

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
#include <unordered_set>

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
constexpr UINT WM_APP_TOOLS_DONE = WM_APP + 16;
constexpr UINT WM_APP_BATCH_PRESETS_DONE = WM_APP + 17;
constexpr UINT WM_APP_BATCH_PROGRESS = WM_APP + 18;
constexpr UINT WM_APP_PRESETS_SYNC_DONE = WM_APP + 19;
constexpr UINT WM_APP_APP_UPDATE_CHECK_DONE = WM_APP + 20;
constexpr UINT WM_APP_APP_UPDATE_STAGE_DONE = WM_APP + 21;
constexpr UINT WM_APP_UPDATER_LOG = WM_APP + 22;
constexpr UINT WM_APP_LIBRARY_SCAN_DONE = WM_APP + 14;
constexpr UINT WM_APP_DEV_IPC_DONE = WM_APP + 15;

struct BatchPresetsResult {
  bool ok = false;
  int imported = 0;
  int skipped = 0;
  int failed = 0;
  bool cancelled = false;
  std::string error;
};

struct BatchProgressInfo {
  int current = 0;
  int total = 0;
  int imported = 0;
  int skipped = 0;
  int failed = 0;
  std::string title;
  std::string stage;
};
constexpr UINT_PTR kTimerPlaybackPolicy = 501;
constexpr UINT_PTR kTimerTrayRetry = 502;
constexpr UINT_PTR kTimerTrayReveal = 503;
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
constexpr wchar_t kDevToolsUrl[] = L"https://ba-studio.local/__ui/devtools/hybrid.html";
constexpr wchar_t kEntryUrl[] = L"https://ba-studio.local/index.html";

bool IsAllowedDevJsonPath(const std::string& rel) {
  static const std::unordered_set<std::string> kAllow = {
      "info.json",
      "playRule.json",
      "subtitles.json",
      "project.json",
      "bokeh.json",
      "glitter.json",
      "effects/postprocess.json",
      "effects/ChromaticAberration.json",
      "effects/ColorAdjustments.json",
      "effects/DepthOfField.json",
      "effects/LiftGammaGain.json",
      "effects/PaniniProjection.json",
  };
  return kAllow.contains(rel);
}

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
  fs::path p = fs::path(local) / L"Shittim-Chest-Studio" / (preferDiscreteGpu ? L"WebView2_dgpu" : L"WebView2_igpu");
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

void SetWebViewMemoryTarget(ICoreWebView2* wv, bool lowMemory) {
#ifdef __ICoreWebView2_19_INTERFACE_DEFINED__
  if (!wv) return;
  Microsoft::WRL::ComPtr<ICoreWebView2_19> wv19;
  if (SUCCEEDED(wv->QueryInterface(IID_PPV_ARGS(&wv19))) && wv19) {
    wv19->put_MemoryUsageTargetLevel(lowMemory ? COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_LOW
                                               : COREWEBVIEW2_MEMORY_USAGE_TARGET_LEVEL_NORMAL);
  }
#else
  (void)wv;
  (void)lowMemory;
#endif
}

}  // namespace

StudioApp::~StudioApp() {
  m_clickFxOverlay.Shutdown();
  StopDevIpcWorker();
  StopStudioViewport();
  if (m_scanThread.joinable()) m_scanThread.join();
  if (m_importThread.joinable()) m_importThread.join();
  if (m_updaterThread.joinable()) m_updaterThread.join();
  if (m_bgBrush) DeleteObject(m_bgBrush);
}

void StudioApp::StartDevIpcWorker() {
  if (m_devIpcThread.joinable()) return;
  m_devIpcStop = false;
  m_devIpcThread = std::thread([this]() {
    while (true) {
      DevIpcJob job;
      {
        std::unique_lock<std::mutex> lk(m_devIpcMutex);
        m_devIpcCv.wait(lk, [this]() { return m_devIpcStop || !m_devIpcQueue.empty(); });
        if (m_devIpcStop && m_devIpcQueue.empty()) break;
        job = std::move(m_devIpcQueue.front());
        m_devIpcQueue.pop_front();
      }
      json reply;
      SendViewportIpc(job.payload, reply, job.isPoll ? 20u : 1500u, job.isPoll ? 150u : 2000u);
      {
        std::lock_guard<std::mutex> lk(m_devIpcMutex);
        m_devIpcResults.push_back(DevIpcResult{std::move(job.idVal), std::move(reply), job.isDevTarget, job.isPoll});
      }
      if (m_hwnd) PostMessageW(m_hwnd, WM_APP_DEV_IPC_DONE, 0, 0);
    }
  });
}

void StudioApp::StopDevIpcWorker() {
  {
    std::lock_guard<std::mutex> lk(m_devIpcMutex);
    m_devIpcStop = true;
    m_devIpcQueue.clear();
  }
  m_devIpcCv.notify_all();
  if (m_devIpcThread.joinable()) m_devIpcThread.join();
  {
    std::lock_guard<std::mutex> lk(m_devIpcMutex);
    m_devIpcResults.clear();
  }
}

int StudioApp::Run(HINSTANCE hInstance, int nCmdShow, bool launchedOnStartup) {
  studio::platform::UpgradeLaunchOnStartupIfMatchingExe();
  std::error_code cfgEc;
  const std::wstring cfgPath = GetConfigPath();
  const bool isFirstLaunch = !cfgPath.empty() && !fs::exists(cfgPath, cfgEc);
  m_config = LoadConfig();
  if (isFirstLaunch) {
    SetLaunchOnStartup(true);
    SaveConfig(m_config);
  }
  m_uiTheme = (m_config.uiTheme == "plana") ? "plana" : "arona";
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
      GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
  wc.hIconSm = static_cast<HICON>(LoadImageW(
      hInstance, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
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

  WNDCLASSEXW hwc{};
  hwc.cbSize = sizeof(hwc);
  hwc.hInstance = hInstance;
  hwc.lpszClassName = L"BAL2DWebHost";
  hwc.lpfnWndProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
    if (msg == WM_ERASEBKGND) {
      RECT rc{};
      GetClientRect(hwnd, &rc);
      FillRect(reinterpret_cast<HDC>(wp), &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
      return 1;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
  };
  hwc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
  hwc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
  RegisterClassExW(&hwc);

  RECT initRc{};
  GetClientRect(m_hwnd, &initRc);
  const int initW = (std::max)(1, static_cast<int>(initRc.right - initRc.left));
  const int initH = (std::max)(1, static_cast<int>(initRc.bottom - initRc.top));
  m_libHostHwnd = CreateWindowExW(
      0, hwc.lpszClassName, L"",
      WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
      0, 0, initW, initH, m_hwnd, nullptr, hInstance, nullptr);
  m_devHostHwnd = CreateWindowExW(
      0, hwc.lpszClassName, L"",
      WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
      0, 0, initW, initH, m_hwnd, nullptr, hInstance, nullptr);
  if (m_libHostHwnd && m_devHostHwnd) {
    SetWindowPos(m_libHostHwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(m_devHostHwnd, m_libHostHwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
  }

  m_clickFxOverlay.Init(m_hwnd, studio::clickfx::ResolveShaderPath(fs::path(GetExecutableDir())));

  m_initialCmdShow = nCmdShow;
  SyncPlaybackPolicyToHost();
  SyncShittimSettingsToHost();
  WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);
  m_powerNotify = RegisterPowerSettingNotification(m_hwnd, &GUID_CONSOLE_DISPLAY_STATE, DEVICE_NOTIFY_WINDOW_HANDLE);
  m_wmTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
  m_wmActivateExisting = RegisterWindowMessageW(L"ShittimChestStudio_ActivateExisting");
  InitTrayIcon();
  if (!m_trayAdded) {
    SetTimer(m_hwnd, kTimerTrayRetry, 1500, nullptr);
  }
  StartInitialLibraryScanAsync();

  bool showStudioOnBoot = true;
  if (launchedOnStartup) {
    const bool wantWallpaper = (m_config.startupAction == "wallpaper" || m_config.startupAction == "both");
    const bool wantShittim = (m_config.startupAction == "shittim" || m_config.startupAction == "both");
    if (wantWallpaper && !m_config.lastWallpaperDir.empty()) {
      std::error_code ec;
      if (IsShittimWallpaperPath(m_config.lastWallpaperDir) ||
          (fs::is_directory(fs::path(m_config.lastWallpaperDir), ec) && !ec)) {
        StartWallpaperForIndex(-1);
      }
    }
    showStudioOnBoot = wantShittim || !m_wallpaperHost.IsRunning();
  }
  if (showStudioOnBoot) {
    InitWebView();
    SetTimer(m_hwnd, kTimerBootShowFallback, 3000, nullptr);
  }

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
  if (m_wmActivateExisting != 0 && msg == m_wmActivateExisting) {
    ShowStudioWindow();
    return 0;
  }
  if (m_wmTaskbarCreated != 0 && msg == m_wmTaskbarCreated) {
    m_trayAdded = false;
    InitTrayIcon();
    if (!m_trayAdded) {
      SetTimer(m_hwnd, kTimerTrayRetry, 1500, nullptr);
    }
    return 0;
  }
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

    case WM_ERASEBKGND:
      if (m_isFullscreen) {
        RECT rc;
        GetClientRect(m_hwnd, &rc);
        FillRect(reinterpret_cast<HDC>(wp), &rc, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        return 1;
      }
      break;

    case WM_ENTERSIZEMOVE:
      m_inSizeMove = true;
      return 0;

    case WM_EXITSIZEMOVE:
      m_inSizeMove = false;
      KillTimer(m_hwnd, kTimerViewportResize);
      SyncViewportRect(true);
      return 0;

    case WM_MOVE:
      m_clickFxOverlay.SyncToOwner();
      return 0;

    case WM_WINDOWPOSCHANGED:
      m_clickFxOverlay.SyncToOwner();
      break;

    case WM_SHOWWINDOW:
      if (wp == FALSE) {
        m_clickFxOverlay.OnOwnerHidden();
      } else {
        m_clickFxOverlay.SyncToOwner();
      }
      break;

    case WM_ACTIVATE:
      if (LOWORD(wp) == WA_INACTIVE) {
        m_clickFxOverlay.CancelPointers();
      }
      break;

    case WM_SIZE:
      if (wp == SIZE_MINIMIZED) {
        m_clickFxOverlay.OnOwnerHidden();
        if (m_webview && m_controller && !m_webviewSuspended) {
          m_controller->put_IsVisible(FALSE);
          SetWebViewMemoryTarget(m_webview.Get(), true);
          Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
          if (SUCCEEDED(m_webview.As(&wv3)) && wv3) {
            wv3->TrySuspend(nullptr);
            m_webviewSuspended = true;
          }
        }
        if (m_devWebview && m_devController && !m_devWebviewSuspended) {
          m_devController->put_IsVisible(FALSE);
          SetWebViewMemoryTarget(m_devWebview.Get(), true);
          Microsoft::WRL::ComPtr<ICoreWebView2_3> dwv3;
          if (SUCCEEDED(m_devWebview.As(&dwv3)) && dwv3) {
            dwv3->TrySuspend(nullptr);
            m_devWebviewSuspended = true;
          }
        }
        if (m_viewMode == ViewMode::Studio && IsStudioViewportAlive()) {
          json unused;
          SendViewportIpc({{"cmd", "dev.setPaused"}, {"paused", true}}, unused, 10u, 80u);
        }
        SyncFullscreenWallpaperPause();
      } else if (wp == SIZE_RESTORED || wp == SIZE_MAXIMIZED) {
        if (m_viewMode == ViewMode::Library) {
          if (m_webviewSuspended && m_webview && m_controller) {
            Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
            if (SUCCEEDED(m_webview.As(&wv3)) && wv3) {
              wv3->Resume();
            }
            SetWebViewMemoryTarget(m_webview.Get(), false);
            m_controller->put_IsVisible(TRUE);
            m_webviewSuspended = false;
          }
        } else {
          if (m_devWebviewSuspended && m_devWebview && m_devController) {
            Microsoft::WRL::ComPtr<ICoreWebView2_3> dwv3;
            if (SUCCEEDED(m_devWebview.As(&dwv3)) && dwv3) {
              dwv3->Resume();
            }
            SetWebViewMemoryTarget(m_devWebview.Get(), false);
            m_devController->put_IsVisible(TRUE);
            m_devWebviewSuspended = false;
          }
          if (IsStudioViewportAlive()) {
            json unused;
            SendViewportIpc({{"cmd", "dev.setPaused"}, {"paused", false}}, unused, 10u, 80u);
          }
        }
        Layout();
        SyncFullscreenWallpaperPause();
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
      if (res) {
        if (res->ok) {
          RefreshLibrary(res->targetDir.wstring());
          if (m_webview && m_viewMode == ViewMode::Library) {
            json ok = {
                {"type", "modalSuccess"},
                {"modal", "import"},
                {"message", "Extracted & imported " + WideToUtf8(res->targetDir.filename().wstring())},
                {"actionPath", WideToUtf8(res->targetDir.wstring())},
            };
            PostJson(m_webview.Get(), ok);
          }
        } else if (m_webview && m_viewMode == ViewMode::Library) {
          json err = {{"type", "modalError"}, {"modal", "import"}, {"error", res->error}};
          PostJson(m_webview.Get(), err);
        }
      }
      return 0;
    }

    case WM_APP_TOOLS_DONE: {
      std::unique_ptr<DownloadToolsResult> res(reinterpret_cast<DownloadToolsResult*>(lp));
      if (m_importThread.joinable()) m_importThread.join();
      m_importRunning = false;
      if (res) {
        if (res->ok) {
          m_config.baadDir = res->baadDir.wstring();
          m_config.assetStudioCliPath = res->assetStudioCliPath.wstring();
          SaveConfig(m_config);
        }
        std::error_code ecTool;
        const bool baadReady = !m_config.baadDir.empty() && fs::is_regular_file(fs::path(m_config.baadDir) / L"baad.exe", ecTool) && !ecTool;
        ecTool.clear();
        const bool cliReady = !m_config.assetStudioCliPath.empty() && fs::is_regular_file(fs::path(m_config.assetStudioCliPath), ecTool) && !ecTool;
        if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {
              {"type", "toolsDownloadDone"},
              {"ok", res->ok},
              {"baadDir", WideToUtf8(res->baadDir.wstring())},
              {"assetStudioCliPath", WideToUtf8(res->assetStudioCliPath.wstring())},
              {"baadReady", baadReady},
              {"assetStudioReady", cliReady},
              {"error", res->error},
          });
        }
      }
      return 0;
    }

    case WM_APP_BATCH_PROGRESS: {
      std::unique_ptr<BatchProgressInfo> info(reinterpret_cast<BatchProgressInfo*>(lp));
      if (info && m_webview && m_viewMode == ViewMode::Library) {
        PostJson(m_webview.Get(), {
            {"type", "batchProgress"},
            {"current", info->current},
            {"total", info->total},
            {"imported", info->imported},
            {"skipped", info->skipped},
            {"failed", info->failed},
            {"title", info->title},
            {"stage", info->stage},
        });
      }
      return 0;
    }

    case WM_APP_BATCH_PRESETS_DONE: {
      std::unique_ptr<BatchPresetsResult> res(reinterpret_cast<BatchPresetsResult*>(lp));
      if (m_importThread.joinable()) m_importThread.join();
      m_importRunning = false;
      m_importCancel = false;
      RefreshLibrary();
      if (res && m_webview && m_viewMode == ViewMode::Library) {
        PostJson(m_webview.Get(), {
            {"type", "batchPresetsDone"},
            {"ok", res->ok},
            {"imported", res->imported},
            {"skipped", res->skipped},
            {"failed", res->failed},
            {"cancelled", res->cancelled},
            {"error", res->error},
        });
      }
      return 0;
    }

    case WM_APP_UPDATER_LOG: {
      std::unique_ptr<std::string> line(reinterpret_cast<std::string*>(lp));
      if (line && m_webview && m_viewMode == ViewMode::Library) {
        constexpr const char* kProg = "UPDATE_PROGRESS:";
        constexpr const char* kPhase = "UPDATE_PHASE:";
        if (line->rfind(kProg, 0) == 0) {
          const std::string rest = line->substr(std::strlen(kProg));
          const size_t c1 = rest.find(':');
          const size_t c2 = (c1 != std::string::npos) ? rest.find(':', c1 + 1) : std::string::npos;
          if (c1 != std::string::npos && c2 != std::string::npos) {
            try {
              const int pct = std::stoi(rest.substr(0, c1));
              const double dlMb = std::stod(rest.substr(c1 + 1, c2 - c1 - 1));
              const double totMb = std::stod(rest.substr(c2 + 1));
              PostJson(m_webview.Get(), {
                  {"type", "updateProgress"},
                  {"phase", "download"},
                  {"percent", pct},
                  {"downloadedMb", dlMb},
                  {"totalMb", totMb},
              });
            } catch (...) {}
          }
        } else if (line->rfind(kPhase, 0) == 0) {
          PostJson(m_webview.Get(), {
              {"type", "updateProgress"},
              {"phase", line->substr(std::strlen(kPhase))},
              {"percent", -1},
              {"downloadedMb", 0.0},
              {"totalMb", 0.0},
          });
        } else {
          PostJson(m_webview.Get(), {{"type", "updaterLog"}, {"line", *line}});
        }
      }
      return 0;
    }

    case WM_APP_PRESETS_SYNC_DONE: {
      std::unique_ptr<SyncPresetsResult> res(reinterpret_cast<SyncPresetsResult*>(lp));
      if (m_updaterThread.joinable()) m_updaterThread.join();
      m_updaterRunning = false;
      if (res) {
        if (res->ok) {
          PushLibraryData();
        }
        if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {
              {"type", "presetsSyncDone"},
              {"ok", res->ok},
              {"totalPresets", res->totalPresets},
              {"newPresets", res->newPresets},
              {"updatedFiles", res->updatedFiles},
              {"error", res->error},
          });
        }
      }
      return 0;
    }

    case WM_APP_APP_UPDATE_CHECK_DONE: {
      std::unique_ptr<CheckAppUpdateResult> res(reinterpret_cast<CheckAppUpdateResult*>(lp));
      if (m_updaterThread.joinable()) m_updaterThread.join();
      const bool wasSilent = m_updaterSilent;
      m_updaterSilent = false;
      m_updaterRunning = false;
      if (res && m_webview && m_viewMode == ViewMode::Library) {
        PostJson(m_webview.Get(), {
            {"type", "appUpdateCheckDone"},
            {"silent", wasSilent},
            {"ok", res->ok},
            {"updateAvailable", res->updateAvailable},
            {"currentVersion", res->currentVersion},
            {"latestVersion", res->latestVersion},
            {"assetName", res->assetName},
            {"assetUrl", res->assetUrl},
            {"sha256Url", res->sha256Url},
            {"assetSize", res->assetSize},
            {"htmlUrl", res->htmlUrl},
            {"notes", res->notes},
            {"error", res->error},
        });
      }
      return 0;
    }

    case WM_APP_APP_UPDATE_STAGE_DONE: {
      std::unique_ptr<StageAppUpdateResult> res(reinterpret_cast<StageAppUpdateResult*>(lp));
      if (m_updaterThread.joinable()) m_updaterThread.join();
      m_updaterRunning = false;
      if (!res || !res->ok) {
        if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {
              {"type", "appUpdateInstallError"},
              {"error", res ? res->error : "Failed to prepare update."},
          });
        }
        return 0;
      }
      const fs::path appDir = fs::path(GetExecutableDir());
      if (!launchStagedAppUpdate(res->updaterScriptPath, res->stagingDir, appDir, GetCurrentProcessId())) {
        if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {
              {"type", "appUpdateInstallError"},
              {"error", "Failed to launch updater process."},
          });
        }
        return 0;
      }
      ExitApp();
      return 0;
    }

    case WM_APP_HIDE_TO_TRAY:
      FinalizeHideToTray();
      return 0;

    case WM_APP_LIBRARY_SCAN_DONE: {
      if (m_scanThread.joinable()) m_scanThread.join();
      m_scanInFlight = false;
      if (m_exiting) return 0;

      const std::wstring pendingSelect = std::move(m_pendingSelectPath);
      m_pendingSelectPath.clear();
      const std::wstring prevPath = ToLowerWide(m_activeCharDir.wstring());
      {
        std::lock_guard<std::mutex> lk(m_scanMutex);
        m_allChars = std::move(m_scannedChars);
      }
      {
        std::error_code shEc;
        const fs::path shDir = ResolveShittimDir();
        if (!shDir.empty() && fs::is_directory(shDir, shEc) && !shEc) {
          CharacterEntry aronaCard;
          aronaCard.folderName = L"Shittim Chest (Arona)";
          aronaCard.fullPath = L"shittim://arona";
          aronaCard.title = L"Shittim Chest \u2014 Arona";
          aronaCard.preview = L"shittim_day_bg.png";
          aronaCard.isBuiltInShittim = true;
          aronaCard.shittimTheme = "arona";

          CharacterEntry planaCard;
          planaCard.folderName = L"Shittim Chest (Plana)";
          planaCard.fullPath = L"shittim://plana";
          planaCard.title = L"Shittim Chest \u2014 Plana";
          planaCard.preview = L"shittim_night_bg.png";
          planaCard.isBuiltInShittim = true;
          planaCard.shittimTheme = "plana";

          m_allChars.insert(m_allChars.begin(), {std::move(aronaCard), std::move(planaCard)});
        }
      }
      const bool wasReady = m_libraryReady;
      m_libraryReady = true;

      bool selected = false;
      if (!pendingSelect.empty()) {
        const std::wstring target = ToLowerWide(pendingSelect);
        for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
          if (ToLowerWide(m_allChars[i].fullPath) == target) {
            SelectCharacter(i);
            selected = true;
            break;
          }
        }
      }
      if (!selected) {
        if (!wasReady && prevPath.empty()) {
          SelectInitialCharacter();
        } else {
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
          } else if (m_allChars.empty()) {
            m_activeCharDir.clear();
          }
        }
      }

      if (m_uiReady) {
        PushLibraryData();
        PushWallpaperState();
        if (m_selectedIndex >= 0) {
          PushCharProperties(m_selectedIndex);
        } else if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {{"type", "charProperties"}, {"index", -1}, {"props", json::array()}});
        }
      }

      if (m_rescanQueued) {
        m_rescanQueued = false;
        RefreshLibrary();
      }
      return 0;
    }

    case WM_APP_DEV_IPC_DONE: {
      std::deque<DevIpcResult> done;
      {
        std::lock_guard<std::mutex> lk(m_devIpcMutex);
        done.swap(m_devIpcResults);
      }
      for (auto& item : done) {
        if (item.isPoll && item.reply.value("ok", false) && item.reply.contains("hwnd") &&
            item.reply["hwnd"].is_number_unsigned()) {
          const uint64_t hVal = item.reply["hwnd"].get<uint64_t>();
          if (hVal != 0 && m_viewport.childHwnd == nullptr) {
            m_viewport.childHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hVal));
            Layout();
          }
        }
        ICoreWebView2* target = item.isDevTarget ? m_devWebview.Get() : m_webview.Get();
        if (target) {
          json out = {{"type", "devCmdResult"}, {"id", std::move(item.idVal)}, {"reply", std::move(item.reply)}};
          PostJson(target, out);
        }
      }
      return 0;
    }

    case WM_CLOSE:
      if (m_wallpaperHost.IsRunning() && !m_exiting) {
        InitTrayIcon();
        if (!m_trayAdded) SetTimer(m_hwnd, kTimerTrayRetry, 1500, nullptr);
        m_clickFxOverlay.OnOwnerHidden();
        StopStudioViewport();
        m_viewMode = ViewMode::Library;
        ShowWindow(m_hwnd, SW_HIDE);
        m_clickFxOverlay.SetModeActive(true);
        SyncFullscreenWallpaperPause();
        SetWebViewMemoryTarget(m_webview.Get(), true);
        SetWebViewMemoryTarget(m_devWebview.Get(), true);
        DestroyStudioWebView();
        SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
        return 0;
      }
      ExitApp();
      return 0;

    case WM_TIMER:
      if (wp == kTimerTrayRetry) {
        InitTrayIcon();
        if (m_trayAdded) {
          KillTimer(m_hwnd, kTimerTrayRetry);
        }
        return 0;
      }
      if (wp == kTimerPlaybackPolicy) {
        m_wallpaperHost.EvaluatePlaybackPolicy(m_displayAsleep, m_sessionLocked);
        return 0;
      }
      if (wp == kTimerViewportResize) {
        KillTimer(m_hwnd, kTimerViewportResize);
        if (!m_inSizeMove) SyncViewportRect(true);
        return 0;
      }
      if (wp == kTimerViewportReveal) {
        if (!m_viewportRevealPending || m_viewMode != ViewMode::Studio) {
          KillTimer(m_hwnd, kTimerViewportReveal);
          m_viewportRevealPending = false;
          return 0;
        }
        const ULONGLONG elapsed = GetTickCount64() - m_viewportRevealStartTick;
        if (IsStudioViewportAlive()) {
          json reply;
          if (SendViewportIpc({{"cmd", "dev.getState"}}, reply, 15u, 80u) && reply.value("ok", false)) {
            if (reply.contains("hwnd") && reply["hwnd"].is_number_unsigned()) {
              const uint64_t hVal = reply["hwnd"].get<uint64_t>();
              if (hVal != 0 && m_viewport.childHwnd == nullptr) {
                m_viewport.childHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(hVal));
              }
            }
            const bool devFrameSettled =
                m_devHoldReady && (GetTickCount64() - m_devHoldReadyTick >= 35);
            if (reply.value("loaded", false) && m_viewport.childHwnd != nullptr && m_devOverlayReady && devFrameSettled) {
              FinishViewportReveal();
              return 0;
            }
          }
        }
        if (elapsed >= 3500) {
          FinishViewportReveal();
        }
        return 0;
      }
      if (wp == kTimerViewportShow) {
        KillTimer(m_hwnd, kTimerViewportShow);
        if (m_viewMode == ViewMode::Studio && m_viewportRevealPending) {
          m_viewportRevealPending = false;
          SyncViewportRect(true);
        }
        return 0;
      }
      if (wp == kTimerBootShowFallback) {
        KillTimer(m_hwnd, kTimerBootShowFallback);
        RevealMainWindowIfNeeded();
        return 0;
      }
      if (wp == kTimerDevPrewarm) {
        KillTimer(m_hwnd, kTimerDevPrewarm);
        InitDevWebView();
        return 0;
      }
      if (wp == kTimerTrayReveal) {
        KillTimer(m_hwnd, kTimerTrayReveal);
        if (m_webview && m_viewMode == ViewMode::Library) {
          PostJson(m_webview.Get(), {{"type", "baTransitionReveal"}, {"theme", m_uiTheme}});
        }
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
      m_exiting = true;
      KillTimer(m_hwnd, kTimerTrayRetry);
      KillTimer(m_hwnd, kTimerPlaybackPolicy);
      if (m_powerNotify) {
        UnregisterPowerSettingNotification(m_powerNotify);
        m_powerNotify = nullptr;
      }
      WTSUnRegisterSessionNotification(m_hwnd);
      m_clickFxOverlay.Shutdown();
      StopStudioViewport();
      m_wallpaperHost.Stop(true);
      RemoveTrayIcon();
      DestroyStudioWebView();
      PostQuitMessage(0);
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

void StudioApp::Layout() {
  if (!m_hwnd) return;
  RECT rc{};
  GetClientRect(m_hwnd, &rc);
  const int cw = (std::max)(1, static_cast<int>(rc.right - rc.left));
  const int ch = (std::max)(1, static_cast<int>(rc.bottom - rc.top));
  if (m_libHostHwnd && IsWindow(m_libHostHwnd)) {
    SetWindowPos(m_libHostHwnd, nullptr, 0, 0, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  if (m_devHostHwnd && IsWindow(m_devHostHwnd)) {
    SetWindowPos(m_devHostHwnd, nullptr, 0, 0, cw, ch, SWP_NOZORDER | SWP_NOACTIVATE);
  }
  RECT localRc{0, 0, cw, ch};
  if (m_controller) m_controller->put_Bounds(localRc);
  if (m_devController) m_devController->put_Bounds(localRc);
  m_clickFxOverlay.SyncToOwner();
  if (m_viewMode == ViewMode::Studio && IsStudioViewportAlive()) {
    if (m_inSizeMove) {
      SetTimer(m_hwnd, kTimerViewportResize, 80, nullptr);
    } else {
      SyncViewportRect(true);
    }
  }
}

void StudioApp::SyncViewportRect(bool sendIpc) {
  if (!m_hwnd || m_viewMode != ViewMode::Studio || !IsStudioViewportAlive()) return;
  RECT rc{};
  GetClientRect(m_hwnd, &rc);
  const int clientW = (std::max)(0, static_cast<int>(rc.right - rc.left));
  const int clientH = (std::max)(0, static_cast<int>(rc.bottom - rc.top));
  const float dpiScale = static_cast<float>(GetDpiForWindow(m_hwnd)) / 96.0f;
  const int topPx = static_cast<int>(std::lround(m_devTopBarHeight * dpiScale));
  int panelW = 0;
  int botPx = 0;
  if (m_devUiOpen) {
    botPx = static_cast<int>(std::lround(m_devTimelineHeight * dpiScale));
    const int rawPanelPx = static_cast<int>(std::lround(m_devPanelWidth * dpiScale));
    const int minPanelPx = static_cast<int>(std::lround(44.0f * dpiScale));
    const int maxPanelPx = (std::max)(minPanelPx, (std::min)(static_cast<int>(std::lround(724.0f * dpiScale)), clientW - 160));
    panelW = std::clamp(rawPanelPx, minPanelPx, maxPanelPx);
  }
  const int vpW = (std::max)(64, clientW - panelW);
  const int vpH = (std::max)(64, clientH - topPx - botPx);

  HWND child = m_viewport.childHwnd;
  if (child && IsWindow(child)) {
    const UINT showFlag = m_viewportRevealPending ? SWP_HIDEWINDOW : SWP_SHOWWINDOW;
    SetWindowPos(child, HWND_TOP, panelW, topPx, vpW, vpH, SWP_NOACTIVATE | showFlag);
  }
  if (sendIpc && m_viewport.pipe != INVALID_HANDLE_VALUE) {
    json unused;
    SendViewportIpc({{"cmd", "dev.setRect"},
                     {"x", panelW},
                     {"y", topPx},
                     {"w", vpW},
                     {"h", vpH},
                     {"show", !m_viewportRevealPending}},
                    unused, 10u, 80u);
  }
}

void StudioApp::PostJson(ICoreWebView2* target, const json& msg) {
  if (!target) return;
  target->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::BeginViewportRevealWatch() {
  KillTimer(m_hwnd, kTimerViewportShow);
  m_viewportRevealPending = true;
  m_viewportRevealStartTick = GetTickCount64();
  SetTimer(m_hwnd, kTimerViewportReveal, 30, nullptr);
}

void StudioApp::FinishViewportReveal() {
  KillTimer(m_hwnd, kTimerViewportReveal);
  m_devHoldReady = true;
  if (m_viewMode == ViewMode::Studio) {
    if (m_devHostHwnd && IsWindow(m_devHostHwnd)) {
      SetWindowPos(m_devHostHwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    if (m_controller) m_controller->put_IsVisible(FALSE);
    if (m_libHostHwnd && IsWindow(m_libHostHwnd)) ShowWindow(m_libHostHwnd, SW_HIDE);
  }
  if (m_devWebview) {
    SyncViewportRect(true);
    PostJson(m_devWebview.Get(), {{"type", "baTransitionReveal"}, {"theme", m_uiTheme}});
    SetTimer(m_hwnd, kTimerViewportShow, 850, nullptr);
  } else {
    m_viewportRevealPending = false;
    SyncViewportRect(true);
  }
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

fs::path StudioApp::ResolveShittimDir() const {
  return fs::path(m_config.shittimAssetsDir.empty()
                      ? ResolveDefaultEnginePaths().shittimAssetsDir
                      : m_config.shittimAssetsDir);
}

void StudioApp::SyncShittimSettingsToHost() {
  const fs::path shDir = ResolveShittimDir();
  const fs::path cfgPath = GetConfigPath();
  const fs::path dtPath = cfgPath.empty() ? fs::path{} : (cfgPath.parent_path() / L"devtools.json");
  m_wallpaperHost.SetShittimPaths(shDir, dtPath);
  const auto subIt = m_config.uiPrefs.find("shittim_show_subtitles");
  const auto fxIt = m_config.uiPrefs.find("shittim_click_fx");
  const auto modeIt = m_config.uiPrefs.find("shittim_wallpaper_sub_mode");
  const auto bgmTrackIt = m_config.uiPrefs.find("shittim_bgm_track");
  const auto bgmVolIt = m_config.uiPrefs.find("shittim_bgm_vol");
  const auto bgmEnIt = m_config.uiPrefs.find("shittim_bgm_enabled");
  const bool showSubtitles = (subIt == m_config.uiPrefs.end() || subIt->second != "0");
  const bool clickFx = (fxIt == m_config.uiPrefs.end() || fxIt->second != "0");
  const std::string subMode =
      (modeIt != m_config.uiPrefs.end() && modeIt->second == "memorial") ? "memorial" : "bubble";
  const std::string subStyle = "comic";
  const std::string bgmTrack =
      (bgmTrackIt != m_config.uiPrefs.end() && !bgmTrackIt->second.empty()) ? bgmTrackIt->second : "aoharu";
  float bgmVol = 0.35f;
  if (bgmVolIt != m_config.uiPrefs.end() && !bgmVolIt->second.empty()) {
    try {
      bgmVol = std::clamp(std::stof(bgmVolIt->second), 0.0f, 1.0f);
    } catch (...) {}
  }
  const bool bgmEnabled = (bgmEnIt == m_config.uiPrefs.end() || bgmEnIt->second != "off");
  m_wallpaperHost.SetShittimProps(showSubtitles, clickFx, subMode, subStyle, bgmTrack, bgmVol, bgmEnabled);
}

fs::path StudioApp::FindCharacterPreviewFile(const CharacterEntry& ch) const {
  std::error_code ec;
  if (ch.isBuiltInShittim) {
    const fs::path shDir = ResolveShittimDir();
    if (!shDir.empty() && !ch.preview.empty()) {
      const fs::path p = shDir / ch.preview;
      if (fs::is_regular_file(p, ec) && !ec) return p;
    }
    return {};
  }
  const fs::path dir(ch.fullPath);
  const fs::path canonDir = fs::weakly_canonical(dir, ec);
  const fs::path normDir = ec ? dir.lexically_normal() : canonDir;
  std::wstring baseStr = ToLowerWide(normDir.wstring());
  if (!baseStr.empty() && baseStr.back() != L'\\' && baseStr.back() != L'/') baseStr.push_back(L'\\');
  ec.clear();

  if (!ch.preview.empty() && ch.preview.find(L':') == std::wstring::npos &&
      ch.preview.find(L"..") == std::wstring::npos) {
    const fs::path p = (dir / ch.preview).lexically_normal();
    const fs::path canonP = fs::weakly_canonical(p, ec);
    const std::wstring pStr = ToLowerWide((ec ? p : canonP).wstring());
    ec.clear();
    if (pStr.size() > baseStr.size() && pStr.starts_with(baseStr) && fs::is_regular_file(p, ec) && !ec) {
      return p;
    }
    ec.clear();
  }
  for (const wchar_t* name : {L"preview.jpg", L"preview.png", L"preview.webp", L"preview.gif"}) {
    const fs::path p = dir / name;
    if (fs::is_regular_file(p, ec) && !ec) return p;
    ec.clear();
  }
  return {};
}

void StudioApp::RevealMainWindowIfNeeded() {
  if (m_windowShown || !m_hwnd) return;
  KillTimer(m_hwnd, kTimerBootShowFallback);
  m_windowShown = true;
  if (m_initialBootPending) {
    m_initialBootPending = false;
    if (m_config.startFullscreen) {
      ApplyFullscreen(true);
    }
  } else if (m_isFullscreen) {
    RefreshFullscreenDwm();
  }
  if (m_controller) {
    m_controller->put_IsVisible(TRUE);
  }
  Layout();
  ShowWindow(m_hwnd, m_initialCmdShow);
  UpdateWindow(m_hwnd);
  SetForegroundWindow(m_hwnd);
  m_clickFxOverlay.SyncToOwner();
  SyncFullscreenWallpaperPause();
}

void StudioApp::StartInitialLibraryScanAsync() {
  RefreshLibrary();
}

void StudioApp::RefreshLibrary(const std::wstring& selectPath) {
  if (!selectPath.empty()) {
    m_pendingSelectPath = selectPath;
  }
  if (m_scanInFlight) {
    m_rescanQueued = true;
    return;
  }

  std::vector<std::wstring> roots;
  if (!m_config.weMyProjectsDir.empty()) roots.push_back(m_config.weMyProjectsDir);
  if (!m_config.weWorkshopDir.empty()) roots.push_back(m_config.weWorkshopDir);
  for (const auto& extra : m_config.extraFolders) roots.push_back(extra);

  if (m_scanThread.joinable()) m_scanThread.join();
  m_scanInFlight = true;
  m_rescanQueued = false;
  HWND hwnd = m_hwnd;
  m_scanThread = std::thread([this, hwnd, roots = std::move(roots)]() {
    auto scanned = ScanLibrary(roots);
    {
      std::lock_guard<std::mutex> lk(m_scanMutex);
      m_scannedChars = std::move(scanned);
    }
    if (hwnd) PostMessageW(hwnd, WM_APP_LIBRARY_SCAN_DONE, 0, 0);
  });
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

bool StudioApp::IsStudioViewportAlive() const {
  return m_viewport.process && WaitForSingleObject(m_viewport.process, 0) == WAIT_TIMEOUT;
}

bool StudioApp::StartStudioViewport(const fs::path& charDir) {
  if (charDir.empty()) return false;
  const fs::path tplDir =
      m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  const auto savedProps = LoadProjectProperties(charDir, tplDir);
  const json propsPayload = BuildWePropertiesPayload(savedProps);

  if (IsStudioViewportAlive()) {
    json reply;
    if (SendViewportIpc({{"cmd", "dev.loadChar"}, {"charDir", WideToUtf8(charDir.wstring())}},
                        reply, 1200, 2500) &&
        reply.value("ok", false)) {
      json propsReply;
      SendViewportIpc({{"cmd", "setProps"}, {"props", propsPayload}}, propsReply, 500, 800);
      return true;
    }
  }
  StopStudioViewport();

  const fs::path nativeExe = ResolveNativePlayerExe();
  if (nativeExe.empty() || !fs::exists(nativeExe)) return false;

  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
    jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli));
  }

  RECT rc{};
  GetClientRect(m_hwnd, &rc);
  const int clientW = (std::max)(640, static_cast<int>(rc.right - rc.left));
  const int clientH = (std::max)(360, static_cast<int>(rc.bottom - rc.top));
  const float dpiScale = static_cast<float>(GetDpiForWindow(m_hwnd)) / 96.0f;
  const int topPx = static_cast<int>(std::lround(m_devTopBarHeight * dpiScale));
  const int botPx = m_devUiOpen ? static_cast<int>(std::lround(m_devTimelineHeight * dpiScale)) : 0;
  const int panelW = m_devUiOpen
                         ? std::clamp(static_cast<int>(std::lround(m_devPanelWidth * dpiScale)),
                                      static_cast<int>(std::lround(44.0f * dpiScale)),
                                      (std::max)(380, clientW - 160))
                         : 0;
  const int vpW = (std::max)(320, clientW - panelW);
  const int vpH = (std::max)(240, clientH - topPx - botPx);

  const std::wstring pipeName = L"\\\\.\\pipe\\ba_l2d_studio_vp_" +
                                std::to_wstring(GetCurrentProcessId()) + L"_" +
                                std::to_wstring(++m_viewport.seq);
  const uint64_t parentHwndVal = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(m_hwnd));
  std::wstring cmd = L"\"" + nativeExe.wstring() + L"\" --studio-viewport --parent-hwnd " +
                     std::to_wstring(parentHwndVal) + L" --fps " +
                     std::to_wstring(m_config.devtoolsFps) + L" --width " +
                     std::to_wstring(vpW) + L" --height " + std::to_wstring(vpH) +
                     L" --char \"" + charDir.wstring() + L"\" --ipc \"" + pipeName + L"\"";
  auto readPropNum = [&](std::initializer_list<const char*> keys, double& outVal) -> bool {
    for (const char* k : keys) {
      if (propsPayload.contains(k) && propsPayload[k].is_object() &&
          propsPayload[k].contains("value") && propsPayload[k]["value"].is_number()) {
        outVal = propsPayload[k]["value"].get<double>();
        return true;
      }
    }
    return false;
  };
  double propVal = 0.0;
  if (readPropNum({"l2d_scale", "char_scale"}, propVal)) {
    cmd += L" --scale " + std::to_wstring(propVal);
  }
  if (readPropNum({"l2d_offset_x", "char_offset_x", "offset_x"}, propVal)) {
    cmd += L" --offset-x " + std::to_wstring(propVal);
  }
  if (readPropNum({"l2d_offset_y", "char_offset_y", "offset_y"}, propVal)) {
    cmd += L" --offset-y " + std::to_wstring(propVal);
  }
  if (UseDiscreteGpuForStudio(m_config.gpuPreference)) {
    cmd += L" --gpu dgpu";
  }

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  std::vector<wchar_t> cmdBuf(cmd.begin(), cmd.end());
  cmdBuf.push_back(L'\0');
  const DWORD flags = CREATE_NO_WINDOW | (job ? CREATE_SUSPENDED : 0);
  if (!CreateProcessW(nativeExe.c_str(), cmdBuf.data(), nullptr, nullptr, FALSE,
                      flags, nullptr, nativeExe.parent_path().c_str(), &si, &pi)) {
    if (job) CloseHandle(job);
    return false;
  }

  if (job) {
    AssignProcessToJobObject(job, pi.hProcess);
    ResumeThread(pi.hThread);
  }
  CloseHandle(pi.hThread);

  std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
  m_viewport.job = job;
  m_viewport.process = pi.hProcess;
  m_viewport.pid = pi.dwProcessId;
  m_viewport.childHwnd = nullptr;
  m_viewport.pipeName = pipeName;
  m_viewport.pipe = INVALID_HANDLE_VALUE;
  return true;
}

void StudioApp::StopStudioViewport(bool async) {
  HANDLE pipe = INVALID_HANDLE_VALUE;
  HANDLE proc = nullptr;
  HANDLE job = nullptr;
  HWND child = nullptr;
  {
    std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
    pipe = m_viewport.pipe;
    proc = m_viewport.process;
    job = m_viewport.job;
    child = m_viewport.childHwnd;
    m_viewport.pipe = INVALID_HANDLE_VALUE;
    m_viewport.process = nullptr;
    m_viewport.job = nullptr;
    m_viewport.pid = 0;
    m_viewport.childHwnd = nullptr;
    m_viewport.pipeName.clear();
  }
  if (child && IsWindow(child)) {
    ShowWindow(child, SW_HIDE);
  }
  if (m_hwnd && IsWindow(m_hwnd)) {
    RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
  }
  auto cleanup = [pipe, proc, job]() {
    if (pipe != INVALID_HANDLE_VALUE) {
      const char quitLine[] = "{\"cmd\":\"quit\"}\n";
      DWORD written = 0;
      WriteFile(pipe, quitLine, static_cast<DWORD>(sizeof(quitLine) - 1), &written, nullptr);
      CloseHandle(pipe);
    }
    if (proc) {
      if (WaitForSingleObject(proc, 350) == WAIT_TIMEOUT) {
        TerminateProcess(proc, 0);
        WaitForSingleObject(proc, 200);
      }
      CloseHandle(proc);
    }
    if (job) {
      CloseHandle(job);
    }
  };
  if (async && (pipe != INVALID_HANDLE_VALUE || proc || job)) {
    std::thread(std::move(cleanup)).detach();
  } else {
    cleanup();
  }
}

bool StudioApp::SendViewportIpc(const json& cmd, json& outReply,
                                DWORD connectTimeoutMs, DWORD readTimeoutMs) {
  std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
  if (!m_viewport.process || WaitForSingleObject(m_viewport.process, 0) != WAIT_TIMEOUT) {
    if (m_viewport.pipe != INVALID_HANDLE_VALUE) {
      CloseHandle(m_viewport.pipe);
      m_viewport.pipe = INVALID_HANDLE_VALUE;
    }
    outReply = {{"ok", false}, {"error", "viewport not running"}};
    return false;
  }

  if (m_viewport.pipe == INVALID_HANDLE_VALUE) {
    const ULONGLONG deadline = GetTickCount64() + connectTimeoutMs;
    while (true) {
      HANDLE h = CreateFileW(m_viewport.pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                             nullptr, OPEN_EXISTING, 0, nullptr);
      if (h != INVALID_HANDLE_VALUE) {
        m_viewport.pipe = h;
        break;
      }
      const DWORD err = GetLastError();
      const ULONGLONG now = GetTickCount64();
      if (now >= deadline) {
        outReply = {{"ok", false}, {"starting", true}, {"error", "connecting"}};
        return false;
      }
      if (err == ERROR_PIPE_BUSY) {
        const DWORD rem = static_cast<DWORD>((std::min<ULONGLONG>)(deadline - now, 25));
        WaitNamedPipeW(m_viewport.pipeName.c_str(), rem);
      } else {
        Sleep(10);
      }
    }
  }

  // Drain any stale unread bytes before issuing a new request
  DWORD avail = 0;
  while (PeekNamedPipe(m_viewport.pipe, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
    char discard[1024];
    DWORD got = 0;
    if (!ReadFile(m_viewport.pipe, discard, (std::min<DWORD>)(avail, sizeof(discard)), &got, nullptr) || got == 0) {
      break;
    }
  }

  std::string line = cmd.dump();
  line.push_back('\n');
  DWORD written = 0;
  if (!WriteFile(m_viewport.pipe, line.data(), static_cast<DWORD>(line.size()), &written, nullptr) ||
      written != line.size()) {
    CloseHandle(m_viewport.pipe);
    m_viewport.pipe = INVALID_HANDLE_VALUE;
    outReply = {{"ok", false}, {"error", "pipe write failed"}};
    return false;
  }

  std::string buf;
  buf.reserve(4096);
  char chunk[4096];
  const ULONGLONG readDeadline = GetTickCount64() + readTimeoutMs;
  while (true) {
    DWORD ready = 0;
    if (!PeekNamedPipe(m_viewport.pipe, nullptr, 0, nullptr, &ready, nullptr)) {
      CloseHandle(m_viewport.pipe);
      m_viewport.pipe = INVALID_HANDLE_VALUE;
      outReply = {{"ok", false}, {"error", "pipe closed"}};
      return false;
    }
    if (ready > 0) {
      DWORD got = 0;
      if (!ReadFile(m_viewport.pipe, chunk, (std::min<DWORD>)(ready, sizeof(chunk)), &got, nullptr) || got == 0) {
        CloseHandle(m_viewport.pipe);
        m_viewport.pipe = INVALID_HANDLE_VALUE;
        outReply = {{"ok", false}, {"error", "pipe read failed"}};
        return false;
      }
      buf.append(chunk, got);
      const size_t nl = buf.find('\n');
      if (nl != std::string::npos) {
        std::string respLine = buf.substr(0, nl);
        if (!respLine.empty() && respLine.back() == '\r') respLine.pop_back();
        outReply = json::parse(respLine, nullptr, false);
        if (outReply.is_discarded() || !outReply.is_object()) {
          outReply = {{"ok", false}, {"error", "invalid json reply"}};
          return false;
        }
        return true;
      }
    } else {
      if (GetTickCount64() >= readDeadline) {
        outReply = {{"ok", false}, {"error", "ipc timeout"}};
        return false;
      }
      Sleep(1);
    }
  }
}

json StudioApp::HandleDevReadJson(const std::string& relPath) const {
  std::error_code ec;
  if (m_activeCharDir.empty() || !fs::is_directory(m_activeCharDir, ec)) {
    return {{"ok", false}, {"path", relPath}, {"error", "No active character"}};
  }
  if (!IsAllowedDevJsonPath(relPath)) {
    return {{"ok", false}, {"path", relPath}, {"error", "Disallowed path: " + relPath}};
  }
  const fs::path target = (m_activeCharDir / fs::path(Utf8ToWide(relPath))).lexically_normal();
  if (!fs::is_regular_file(target, ec)) {
    return {{"ok", true}, {"exists", false}, {"path", relPath}, {"content", "{}\n"}};
  }
  std::ifstream in(target, std::ios::binary);
  if (!in) {
    return {{"ok", false}, {"path", relPath}, {"error", "Failed to open file"}};
  }
  std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  return {{"ok", true}, {"exists", true}, {"path", relPath}, {"content", std::move(content)}};
}

void StudioApp::SwitchToLibrary() {
  KillTimer(m_hwnd, kTimerViewportReveal);
  KillTimer(m_hwnd, kTimerViewportShow);
  m_viewportRevealPending = false;
  if (m_viewport.childHwnd && IsWindow(m_viewport.childHwnd)) {
    ShowWindow(m_viewport.childHwnd, SW_HIDE);
  }
  m_viewMode = ViewMode::Library;
  m_clickFxOverlay.SetModeActive(true);
  SyncFullscreenWallpaperPause();
  m_devHoldReady = false;
  m_devHoldReadyTick = 0;
  ++m_devHoldToken;
  if (m_libHostHwnd && IsWindow(m_libHostHwnd)) {
    SetWindowPos(m_libHostHwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
  }
  if (m_controller) {
    if (m_webviewSuspended && m_webview) {
      Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
      if (SUCCEEDED(m_webview.As(&wv3)) && wv3) wv3->Resume();
      m_webviewSuspended = false;
    }
    m_controller->put_IsVisible(TRUE);
    m_controller->MoveFocus(COREWEBVIEW2_MOVE_FOCUS_REASON_PROGRAMMATIC);
  }
  if (m_devController) {
    m_devController->put_IsVisible(FALSE);
    if (m_devWebview) {
      PostJson(m_devWebview.Get(), {{"type", "baTransitionHide"}, {"theme", m_uiTheme}});
    }
  }
  if (m_devHostHwnd && IsWindow(m_devHostHwnd)) {
    ShowWindow(m_devHostHwnd, SW_HIDE);
  }
  if (m_libWebViewNavigatedAway && m_webview) {
    m_libWebViewNavigatedAway = false;
    m_webview->Navigate(kLibraryUrl);
  }
  Layout();
  if (m_webview) {
    PostJson(m_webview.Get(), {{"type", "baTransitionReveal"}, {"theme", m_uiTheme}});
    if (m_openExportOnLibraryReady) {
      m_openExportOnLibraryReady = false;
      PostJson(m_webview.Get(), {{"type", "openExportModal"}});
    }
    PushWallpaperState();
  }
  StopStudioViewport(true);
  if (m_hwnd && IsWindow(m_hwnd)) {
    RedrawWindow(m_hwnd, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
  }
}

void StudioApp::SwitchToStudio(int charIdx) {
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    if (m_allChars[charIdx].isBuiltInShittim) return;
    SelectCharacter(charIdx);
  }
  if (m_activeCharDir.empty() || IsShittimWallpaperPath(m_activeCharDir.wstring())) return;

  const bool alreadyStudio = (m_viewMode == ViewMode::Studio);

  if (!m_devWebview && m_env) {
    m_pendingStudioCharIdx = m_selectedIndex;
    InitDevWebView();
    return;
  }

  if (m_devWebview && !m_devOverlayReady) {
    m_pendingStudioCharIdx = m_selectedIndex;
    return;
  }

  if (m_devWebview) {
    m_viewMode = ViewMode::Studio;
    m_clickFxOverlay.SetModeActive(false);
    SyncFullscreenWallpaperPause();
    if (m_devWebviewSuspended) {
      Microsoft::WRL::ComPtr<ICoreWebView2_3> dwv3;
      if (SUCCEEDED(m_devWebview.As(&dwv3)) && dwv3) dwv3->Resume();
      m_devWebviewSuspended = false;
    }
    if (!alreadyStudio) {
      m_viewportRevealPending = true;
      m_devHoldReady = false;
      m_devHoldReadyTick = 0;
      const uint64_t holdToken = ++m_devHoldToken;
      // Keep m_libHostHwnd above m_devHostHwnd until FinishViewportReveal() so m_devController's
      // stale swapchain stays hidden until Viz/DComp presents the new theme.
      if (m_libHostHwnd && IsWindow(m_libHostHwnd) && m_devHostHwnd && IsWindow(m_devHostHwnd)) {
        SetWindowPos(m_libHostHwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
        SetWindowPos(m_devHostHwnd, m_libHostHwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
      }
      if (m_devController) m_devController->put_IsVisible(TRUE);
      PostJson(m_devWebview.Get(), {{"type", "baTransitionHold"}, {"theme", m_uiTheme}, {"token", holdToken}});
    }
    Layout();
    if (StartStudioViewport(m_activeCharDir)) {
      UpdateStudioOverlayState();
      if (!alreadyStudio) {
        BeginViewportRevealWatch();
      }
      return;
    }
    if (!alreadyStudio) {
      FinishViewportReveal();
    } else {
      m_viewportRevealPending = false;
      if (m_devWebview) PostJson(m_devWebview.Get(), {{"type", "baTransitionReveal"}, {"theme", m_uiTheme}});
    }
    return;
  }

  // If DevTools WebView2 isn't created yet, create it and fall back cleanly.
  if (m_env) {
    InitDevWebView();
  }
  if (StartStudioViewport(m_activeCharDir)) {
    m_viewMode = ViewMode::Studio;
    m_clickFxOverlay.SetModeActive(false);
    SyncFullscreenWallpaperPause();
    Layout();
    if (m_webview) {
      m_libWebViewNavigatedAway = true;
      m_webview->Navigate(kDevToolsUrl);
    }
    return;
  }

  // Fallback to bundled WebView2 dist-studio/ if native executable is unavailable.
  m_viewMode = ViewMode::Studio;
  m_clickFxOverlay.SetModeActive(false);
  SyncFullscreenWallpaperPause();
  Layout();
  if (m_webview) {
    m_libWebViewNavigatedAway = true;
    m_webview->Navigate(kEntryUrl);
  }
}

void StudioApp::ReloadViewport() {
  if (m_viewMode == ViewMode::Studio) {
    if (IsStudioViewportAlive()) {
      json reply;
      SendViewportIpc({{"cmd", "dev.reloadChar"}}, reply, 1000, 2000);
    } else if (!m_activeCharDir.empty()) {
      StartStudioViewport(m_activeCharDir);
    }
    return;
  }
  if (!m_webview) return;
  m_webview->Navigate(kLibraryUrl);
}

void StudioApp::SendToast(const std::string& message, const std::string& kind) {
  if (!m_webview) return;
  json msg = {{"type", "toast"}, {"kind", kind}, {"message", message}};
  m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void StudioApp::PushLibraryData() {
  if (!m_webview || m_viewMode != ViewMode::Library) return;

  json arr = json::array();
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    const auto& ch = m_allChars[i];
    const fs::path previewFile = FindCharacterPreviewFile(ch);
    const bool previewIsGif =
        !previewFile.empty() && ToLowerWide(previewFile.extension().wstring()) == L".gif";
    arr.push_back({
        {"index", i},
        {"title", WideToUtf8(ch.title)},
        {"folderName", WideToUtf8(ch.folderName)},
        {"fullPath", WideToUtf8(ch.fullPath)},
        {"sid", WideToUtf8(ch.sid)},
        {"workshopId", WideToUtf8(ch.workshopId)},
        {"hasPreview", !previewFile.empty()},
        {"previewIsGif", previewIsGif},
        {"isBuiltInShittim", ch.isBuiltInShittim},
        {"shittimTheme", ch.shittimTheme},
        {"sourceLabel", ch.isBuiltInShittim ? "Shittim Chest" : ""},
    });
  }
  const bool openExport = m_openExportOnLibraryReady;
  m_openExportOnLibraryReady = false;
  const bool openShittimSettings = m_openSettingsOnLibraryReady;
  m_openSettingsOnLibraryReady = false;
  auto loadPresets = []() -> json {
    std::error_code ec;
    fs::path cur = fs::path(GetExecutableDir());
    for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
      const fs::path idx = cur / L"presets" / L"index.json";
      if (fs::is_regular_file(idx, ec)) {
        std::ifstream f(idx, std::ios::binary);
        if (f) {
          try {
            json parsed = json::parse(f);
            if (parsed.is_object() && parsed.contains("presets") && parsed["presets"].is_array()) {
              return parsed["presets"];
            }
          } catch (...) {}
        }
        break;
      }
      const fs::path parent = cur.parent_path();
      if (parent == cur) break;
      cur = parent;
    }
    return json::array();
  };

  json msg = {
      {"type", "libraryData"},
      {"platform", "windows"},
      {"selectedIndex", m_selectedIndex},
      {"uiTheme", m_uiTheme},
      {"uiPrefs", m_config.uiPrefs},
      {"gpuPreference", m_config.gpuPreference},
      {"devtoolsFps", m_config.devtoolsFps},
      {"classroomFps", m_config.classroomFps},
      {"weMyProjectsDir", WideToUtf8(m_config.weMyProjectsDir)},
      {"weWorkshopDir", WideToUtf8(m_config.weWorkshopDir)},
      {"startFullscreen", m_config.startFullscreen},
      {"isFullscreen", m_isFullscreen},
      {"launchOnStartup", IsLaunchOnStartupEnabled()},
      {"highPriorityStartup", IsHighPriorityStartupEnabled()},
      {"startupAction", m_config.startupAction},
      {"playbackOtherFocused", m_config.playbackOtherFocused},
      {"playbackOtherMaximized", m_config.playbackOtherMaximized},
      {"playbackOtherFullscreen", m_config.playbackOtherFullscreen},
      {"playbackOtherPlayingAudio", m_config.playbackOtherPlayingAudio},
      {"playbackDisplayAsleep", m_config.playbackDisplayAsleep},
      {"playbackOnBattery", m_config.playbackOnBattery},
      {"autoCheckUpdates", m_config.autoCheckUpdates},
      {"appVersion", kStudioAppVersion},
      {"baadDir", WideToUtf8(m_config.baadDir)},
      {"assetStudioCliPath", WideToUtf8(m_config.assetStudioCliPath)},
      {"baadReady", [&]() { std::error_code ec; return !m_config.baadDir.empty() && fs::is_regular_file(fs::path(m_config.baadDir) / L"baad.exe", ec) && !ec; }()},
      {"assetStudioReady", [&]() { std::error_code ec; return !m_config.assetStudioCliPath.empty() && fs::is_regular_file(fs::path(m_config.assetStudioCliPath), ec) && !ec; }()},
      {"presets", loadPresets()},
      {"openExportModal", openExport},
      {"openShittimSettings", openShittimSettings},
      {"nativeClickFx", m_clickFxOverlay.IsAvailable()},
      {"devToolsConfig", [&]() -> json {
        std::error_code dtec;
        const fs::path dtPath = fs::path(GetConfigPath()).parent_path() / L"devtools.json";
        if (!dtPath.empty() && fs::is_regular_file(dtPath, dtec) && !dtec) {
          try {
            std::ifstream dtf(dtPath, std::ios::binary);
            json parsed = json::parse(dtf);
            if (parsed.is_object()) return parsed;
          } catch (...) {}
        }
        return nullptr;
      }()},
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
    bool matched = false;
    for (const auto& ch : m_allChars) {
      if (ToLowerWide(ch.fullPath) == key) {
        wpTitle = ch.title;
        matched = true;
        break;
      }
    }
    if (!matched && IsShittimWallpaperPath(wpDir.wstring())) {
      wpTitle = (ShittimThemeFromPath(wpDir.wstring()) == "plana")
                    ? L"Shittim Chest \u2014 Plana"
                    : L"Shittim Chest \u2014 Arona";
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

  if (m_allChars[charIdx].isBuiltInShittim) {
    json msg = {
        {"type", "charProperties"},
        {"index", charIdx},
        {"props", json::array()},
    };
    m_webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
    return;
  }

  const fs::path charDir(m_allChars[charIdx].fullPath);
  const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  const auto props = LoadProjectProperties(charDir, tplDir);
  const json charOverrides = LoadCharacterPropertyOverrides(MakeCharacterKey(charDir));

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
        {"overridden", charOverrides.contains(p.key)},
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
  ICoreWebView2* target = m_devWebview ? m_devWebview.Get() : m_webview.Get();
  if (!target || m_viewMode != ViewMode::Studio) return;

  json chars = json::array();
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    if (m_allChars[i].isBuiltInShittim) continue;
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
      {"theme", m_uiTheme},
      {"chars", std::move(chars)},
  };
  PostJson(target, msg);
}

void StudioApp::OpenCharacterFolder(int charIdx) {
  std::wstring dir;
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    if (m_allChars[charIdx].isBuiltInShittim) return;
    dir = m_allChars[charIdx].fullPath;
  } else if (!m_activeCharDir.empty()) {
    if (IsShittimWallpaperPath(m_activeCharDir.wstring())) return;
    dir = m_activeCharDir.wstring();
  } else {
    dir = m_config.weMyProjectsDir;
  }
  if (!dir.empty()) {
    ShellExecuteW(m_hwnd, L"explore", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
  } else {
    SendToast("No folder configured yet. Set a Projects folder in Settings.", "info");
  }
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
  const bool isShittim = !charDir.empty() && IsShittimWallpaperPath(charDir.wstring());
  if (charDir.empty() || (!isShittim && !fs::is_directory(charDir, ec))) {
    SendToast("Select a character first.", "error");
    return;
  }
  if (isShittim) {
    SyncShittimSettingsToHost();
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
  SetTimer(m_hwnd, kTimerPlaybackPolicy, 500, nullptr);
  if (m_wallpaperHost.IsManualPaused()) {
    const bool studioAutoPauseVisible =
        m_hwnd && IsWindowVisible(m_hwnd) && !IsIconic(m_hwnd) &&
        (m_isFullscreen || m_viewMode == ViewMode::Studio);
    if (studioAutoPauseVisible) {
      m_fullscreenPauseApplied = true;
      m_pausedByFullscreen = true;
    } else {
      m_fullscreenPauseApplied = false;
      m_pausedByFullscreen = false;
      m_wallpaperHost.SetManualPaused(false);
    }
  } else {
    m_fullscreenPauseApplied = false;
    m_pausedByFullscreen = false;
  }
  SyncFullscreenWallpaperPause();
  PushWallpaperState();
}

void StudioApp::StopWallpaper() {
  KillTimer(m_hwnd, kTimerPlaybackPolicy);
  m_fullscreenPauseApplied = false;
  m_pausedByFullscreen = false;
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
  const auto modeIt = m_config.uiPrefs.find("shittim_wallpaper_sub_mode");
  const std::string defaultSubMode =
      (modeIt != m_config.uiPrefs.end() && modeIt->second == "memorial") ? "memorial" : "bubble";
  ShowPropertiesDialog(m_hwnd, target, tplDir, charTitle,
                       [this, target](const std::string& payload) {
                         ApplyPropertiesToViews(target, payload);
                       },
                       m_uiTheme, m_env.Get(), defaultSubMode);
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
      GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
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
      m_pausedByFullscreen = false;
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
  if (!m_controller) {
    m_windowShown = false;
    m_initialCmdShow = SW_SHOW;
    InitWebView();
    SetTimer(m_hwnd, kTimerBootShowFallback, 3000, nullptr);
    return;
  }
  const bool doReveal = (m_webview && m_viewMode == ViewMode::Library);
  if (doReveal) {
    PostJson(m_webview.Get(), {{"type", "baTransitionHold"}, {"theme", m_uiTheme}});
  }
  ShowWindow(m_hwnd, SW_SHOW);
  if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
  SetWebViewMemoryTarget(m_webview.Get(), false);
  SetWebViewMemoryTarget(m_devWebview.Get(), false);
  SetForegroundWindow(m_hwnd);
  m_clickFxOverlay.SyncToOwner();
  SyncFullscreenWallpaperPause();
  if (doReveal) {
    SetTimer(m_hwnd, kTimerTrayReveal, 60, nullptr);
  }
}

void StudioApp::RefreshFullscreenDwm() {
  if (!m_hwnd || !m_isFullscreen) return;
  MONITORINFO mi{sizeof(MONITORINFO)};
  if (GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
    SetWindowPos(m_hwnd, HWND_TOP,
                 mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left,
                 mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  }
  const MARGINS margins{-1, -1, -1, -1};
  DwmExtendFrameIntoClientArea(m_hwnd, &margins);
}

void StudioApp::ApplyFullscreen(bool enabled) {
  if (!m_hwnd || enabled == m_isFullscreen) return;
  DWORD style = static_cast<DWORD>(GetWindowLongPtrW(m_hwnd, GWL_STYLE));
  if (enabled) {
    MONITORINFO mi{sizeof(MONITORINFO)};
    if (GetWindowPlacement(m_hwnd, &m_savedPlacement) &&
        GetMonitorInfoW(MonitorFromWindow(m_hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
      if (m_savedPlacement.showCmd == SW_HIDE || m_savedPlacement.showCmd == SW_SHOWMINIMIZED) {
        m_savedPlacement.showCmd = SW_SHOWNORMAL;
      }
      SetWindowLongPtrW(m_hwnd, GWL_STYLE, (style & ~WS_OVERLAPPEDWINDOW) | WS_POPUP);
      SetWindowPos(m_hwnd, HWND_TOP,
                   mi.rcMonitor.left, mi.rcMonitor.top,
                   mi.rcMonitor.right - mi.rcMonitor.left,
                   mi.rcMonitor.bottom - mi.rcMonitor.top,
                   SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
      const MARGINS margins{-1, -1, -1, -1};
      DwmExtendFrameIntoClientArea(m_hwnd, &margins);
      m_isFullscreen = true;
    }
  } else {
    const MARGINS margins{0, 0, 0, 0};
    DwmExtendFrameIntoClientArea(m_hwnd, &margins);
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, (style & ~WS_POPUP) | WS_OVERLAPPEDWINDOW);
    if (m_savedPlacement.showCmd == SW_HIDE || m_savedPlacement.showCmd == SW_SHOWMINIMIZED) {
      m_savedPlacement.showCmd = SW_SHOWNORMAL;
    }
    SetWindowPlacement(m_hwnd, &m_savedPlacement);
    SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    m_isFullscreen = false;
  }
  Layout();
  SyncFullscreenWallpaperPause();
  if (m_webview) {
    PostJson(m_webview.Get(), {{"type", "fullscreenState"}, {"isFullscreen", m_isFullscreen}});
  }
}

void StudioApp::SyncFullscreenWallpaperPause() {
  if (!m_wallpaperHost.IsRunning()) {
    m_fullscreenPauseApplied = false;
    m_pausedByFullscreen = false;
    return;
  }
  const bool windowVisible = m_hwnd && IsWindowVisible(m_hwnd) && !IsIconic(m_hwnd);
  const bool shouldAutoPause = windowVisible && (m_isFullscreen || m_viewMode == ViewMode::Studio);
  if (shouldAutoPause) {
    if (!m_fullscreenPauseApplied) {
      m_fullscreenPauseApplied = true;
      if (!m_wallpaperHost.IsManualPaused()) {
        m_pausedByFullscreen = true;
        m_wallpaperHost.SetManualPaused(true);
        PushWallpaperState();
      }
    }
  } else {
    m_fullscreenPauseApplied = false;
    if (m_pausedByFullscreen) {
      m_pausedByFullscreen = false;
      if (m_wallpaperHost.IsManualPaused()) {
        m_wallpaperHost.SetManualPaused(false);
        PushWallpaperState();
      }
    }
  }
}

void StudioApp::FinalizeHideToTray() {
  InitTrayIcon();
  if (!m_trayAdded) SetTimer(m_hwnd, kTimerTrayRetry, 1500, nullptr);
  m_clickFxOverlay.OnOwnerHidden();
  StopStudioViewport();
  m_viewMode = ViewMode::Library;
  if (m_hwnd && IsWindow(m_hwnd)) {
    ShowWindow(m_hwnd, SW_HIDE);
  }
  m_clickFxOverlay.SetModeActive(true);
  SyncFullscreenWallpaperPause();
  SetWebViewMemoryTarget(m_webview.Get(), true);
  SetWebViewMemoryTarget(m_devWebview.Get(), true);
  DestroyStudioWebView();
  SetProcessWorkingSetSize(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1));
}

void StudioApp::DestroyStudioWebView() {
  ++m_webviewGen;
  KillTimer(m_hwnd, kTimerViewportReveal);
  KillTimer(m_hwnd, kTimerViewportShow);
  KillTimer(m_hwnd, kTimerBootShowFallback);
  KillTimer(m_hwnd, kTimerDevPrewarm);
  KillTimer(m_hwnd, kTimerTrayReveal);
  m_viewportRevealPending = false;
  m_devOverlayReady = false;
  m_webviewSuspended = false;
  m_devWebviewSuspended = false;
  m_libWebViewNavigatedAway = false;
  m_uiReady = false;
  m_devHoldReady = false;
  m_devHoldReadyTick = 0;
  ++m_devHoldToken;
  m_pendingStudioCharIdx = -1;
  if (m_devController) {
    m_devController->Close();
    m_devController.Reset();
  }
  m_devWebview.Reset();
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
  CloseActivePropertiesDialog();
  m_clickFxOverlay.Shutdown();
  StopStudioViewport();
  m_wallpaperHost.Stop(true);
  RemoveTrayIcon();
  DestroyStudioWebView();
  DestroyWindow(m_hwnd);
}

void StudioApp::InitWebView() {
  const uint64_t gen = m_webviewGen;
  const bool useDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
  const std::wstring userDataDir = GetWebViewUserDataDir(useDgpu);
  auto opts = Microsoft::WRL::Make<CoreWebView2EnvironmentOptions>();
  std::wstring browserArgs = L"--autoplay-policy=no-user-gesture-required --disable-features=HardwareMediaKeyHandling,MediaSessionService";
  if (useDgpu) {
    browserArgs += L" --force_high_performance_gpu";
  }
  opts->put_AdditionalBrowserArguments(browserArgs.c_str());
  ComPtr<ICoreWebView2EnvironmentOptions> envOpts = opts;
  CreateCoreWebView2EnvironmentWithOptions(
      nullptr,
      userDataDir.empty() ? nullptr : userDataDir.c_str(),
      envOpts.Get(),
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [this, gen](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env || gen != m_webviewGen || m_exiting || !IsWindow(m_hwnd)) return S_OK;
            m_env = env;
            HWND libParent = (m_libHostHwnd && IsWindow(m_libHostHwnd)) ? m_libHostHwnd : m_hwnd;
            return env->CreateCoreWebView2Controller(
                libParent,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [this, gen](HRESULT chr, ICoreWebView2Controller* controller) -> HRESULT {
                      if (FAILED(chr) || !controller) return chr;
                      if (gen != m_webviewGen || m_exiting || !IsWindow(m_hwnd)) {
                        controller->Close();
                        return S_OK;
                      }
                      m_controller = controller;
                      ComPtr<ICoreWebView2Controller2> ctrl2;
                      if (SUCCEEDED(controller->QueryInterface(IID_PPV_ARGS(&ctrl2))) && ctrl2) {
                        const COREWEBVIEW2_COLOR transparent{0, 0, 0, 0};
                        ctrl2->put_DefaultBackgroundColor(transparent);
                      }
                      controller->put_IsVisible(TRUE);
                      controller->get_CoreWebView2(&m_webview);
                      ConfigureWebView(m_webview.Get(), false);
                      Layout();
                      if (m_webview) m_webview->Navigate(kLibraryUrl);
                      return S_OK;
                    })
                    .Get());
          })
          .Get());
}

void StudioApp::InitDevWebView() {
  if (!m_env || m_devController) return;
  const uint64_t gen = m_webviewGen;
  HWND devParent = (m_devHostHwnd && IsWindow(m_devHostHwnd)) ? m_devHostHwnd : m_hwnd;
  m_env->CreateCoreWebView2Controller(
      devParent,
      Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [this, gen](HRESULT chr, ICoreWebView2Controller* controller) -> HRESULT {
            if (FAILED(chr) || !controller) return chr;
            if (gen != m_webviewGen || m_exiting || !IsWindow(m_hwnd)) {
              controller->Close();
              return S_OK;
            }
            m_devController = controller;
            ComPtr<ICoreWebView2Controller2> ctrl2;
            if (SUCCEEDED(controller->QueryInterface(IID_PPV_ARGS(&ctrl2))) && ctrl2) {
              const bool isPlana = (m_uiTheme == "plana");
              const COREWEBVIEW2_COLOR bg = isPlana
                  ? COREWEBVIEW2_COLOR{255, 13, 10, 22}
                  : COREWEBVIEW2_COLOR{255, 9, 13, 20};
              ctrl2->put_DefaultBackgroundColor(bg);
            }
            controller->put_IsVisible(FALSE);
            controller->get_CoreWebView2(&m_devWebview);
            ConfigureWebView(m_devWebview.Get(), true);
            Layout();
            if (m_devWebview) {
              std::wstring devUrl = kDevToolsUrl;
              devUrl += (devUrl.find(L'?') == std::wstring::npos ? L"?theme=" : L"&theme=");
              devUrl += (m_uiTheme == "plana") ? L"plana" : L"arona";
              m_devWebview->Navigate(devUrl.c_str());
            }
            return S_OK;
          })
          .Get());
}

void StudioApp::ConfigureWebView(ICoreWebView2* wv, bool isDev) {
  if (!wv) return;

  wv->AddWebResourceRequestedFilter(L"https://ba-studio.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

  EventRegistrationToken tok{};
  wv->add_WebResourceRequested(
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
  wv->AddScriptToExecuteOnDocumentCreated(gpuScript, nullptr);
  wv->AddScriptToExecuteOnDocumentCreated(kDevSaveShimScript, nullptr);

  wv->add_WebMessageReceived(
      Callback<ICoreWebView2WebMessageReceivedEventHandler>(
          [this, isDev](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
            (void)isDev;
            HandleWebMessage(sender, args);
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

  if (rel.find(L"..") != std::wstring::npos || rel.find(L'\\') != std::wstring::npos ||
      rel.find(L':') != std::wstring::npos) {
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

  // Zero-WebGL Vue 3 Hybrid DevTools UI: /__ui/devtools/<relpath>
  if (rel.starts_with(L"__ui/devtools/")) {
    std::wstring subPath = rel.substr(14);
    if (subPath.empty()) subPath = L"hybrid.html";
    if (subPath.front() == L'/' ||
        subPath.find(L"..") != std::wstring::npos ||
        subPath.find(L'\\') != std::wstring::npos ||
        subPath.find(L':') != std::wstring::npos) {
      respondStatus(400, L"Bad Request");
      return;
    }
    const fs::path hybridDir(m_config.engineHybridDir.empty()
                                 ? ResolveDefaultEnginePaths().engineHybridDir
                                 : m_config.engineHybridDir);
    serveFile(hybridDir.empty() ? fs::path{} : (hybridDir / fs::path(subPath)).lexically_normal(),
              L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store");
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
    const bool isScript = subPath.ends_with(L".js") || subPath.ends_with(L".mjs");
    serveFile(shittimDir.empty() ? fs::path{} : (shittimDir / fs::path(subPath)).lexically_normal(),
              isScript ? L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store"
                       : L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: private, max-age=3600");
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

  const fs::path resolved = (baseDir / fs::path(rel)).lexically_normal();
  std::error_code ec;
  const fs::path canonBase = fs::weakly_canonical(baseDir, ec);
  const fs::path canonRes = fs::weakly_canonical(resolved, ec);
  std::wstring bStr = ToLowerWide((ec ? baseDir.lexically_normal() : canonBase).wstring());
  std::wstring rStr = ToLowerWide((ec ? resolved : canonRes).wstring());
  if (!bStr.empty() && bStr.back() != L'\\' && bStr.back() != L'/') bStr.push_back(L'\\');
  if (rStr.size() <= bStr.size() || !rStr.starts_with(bStr)) {
    respondStatus(403, L"Forbidden");
    return;
  }
  serveFile(resolved,
            L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store");
}

void StudioApp::HandleWebMessage(ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) {
  ICoreWebView2* replyTarget = sender ? sender : m_webview.Get();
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
    PostJson(replyTarget, reply);
    return;
  }

  if (type == "devCmd") {
    StartDevIpcWorker();
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const json payload = (msg.contains("payload") && msg["payload"].is_object()) ? msg["payload"] : json::object();
    const bool isPoll = (payload.value("cmd", "") == "dev.getState");
    const bool isDevTarget = (replyTarget == m_devWebview.Get());
    {
      std::lock_guard<std::mutex> lk(m_devIpcMutex);
      m_devIpcQueue.push_back(DevIpcJob{idVal, payload, isDevTarget, isPoll});
    }
    m_devIpcCv.notify_one();
    return;
  }

  if (type == "devResizePanel") {
    if (msg.contains("width") && msg["width"].is_number()) {
      m_devPanelWidth = std::clamp(static_cast<int>(msg["width"].get<double>()), 44, 724);
    }
    if (msg.contains("top") && msg["top"].is_number()) {
      m_devTopBarHeight = std::clamp(static_cast<int>(msg["top"].get<double>()), 0, 120);
    }
    if (msg.contains("bottom") && msg["bottom"].is_number()) {
      m_devTimelineHeight = std::clamp(static_cast<int>(msg["bottom"].get<double>()), 0, 160);
    }
    SyncViewportRect(true);
    return;
  }

  if (type == "devToggleUi") {
    m_devUiOpen = msg.value("open", true);
    if (msg.contains("width") && msg["width"].is_number()) {
      m_devPanelWidth = std::clamp(static_cast<int>(msg["width"].get<double>()), 44, 724);
    }
    if (msg.contains("top") && msg["top"].is_number()) {
      m_devTopBarHeight = std::clamp(static_cast<int>(msg["top"].get<double>()), 0, 120);
    }
    if (msg.contains("bottom") && msg["bottom"].is_number()) {
      m_devTimelineHeight = std::clamp(static_cast<int>(msg["bottom"].get<double>()), 0, 160);
    }
    SyncViewportRect(true);
    return;
  }

  if (type == "devReadJson") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    json out = HandleDevReadJson(msg.value("path", ""));
    out["type"] = "devReadJsonResult";
    out["id"] = idVal;
    PostJson(replyTarget, out);
    return;
  }

  if (type == "devSaveJson") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const SaveResult res = HandleDevSave(m_activeCharDir, msg);
    if (res.ok && msg.value("reload", false)) {
      json unused;
      SendViewportIpc({{"cmd", "dev.reloadChar"}}, unused, 1200u, 2500u);
    }
    json out = {
        {"type", "devSaveJsonResult"},
        {"id", idVal},
        {"ok", res.ok},
        {"path", res.path},
        {"error", res.error},
    };
    PostJson(replyTarget, out);
    return;
  }

  if (type == "uiReady") {
    m_uiReady = true;
    if (m_webview) {
      PostJson(m_webview.Get(), {{"type", "clickFxState"}, {"nativeActive", m_clickFxOverlay.IsAvailable()}});
    }
    RevealMainWindowIfNeeded();
    SetTimer(m_hwnd, kTimerDevPrewarm, 1200, nullptr);
    if (m_libraryReady) {
      PushLibraryData();
      PushWallpaperState();
      if (m_selectedIndex >= 0) PushCharProperties(m_selectedIndex);
    }
  } else if (type == "setClickFx") {
    if (msg.contains("enabled") && msg["enabled"].is_boolean()) {
      m_clickFxOverlay.SetEnabled(msg["enabled"].get<bool>());
    }
    if (msg.contains("eco") && msg["eco"].is_boolean()) {
      m_clickFxOverlay.SetEcoMode(msg["eco"].get<bool>());
    }
  } else if (type == "studioOverlayReady") {
    m_devOverlayReady = true;
    if (m_devWebview) {
      PostJson(m_devWebview.Get(), {{"type", "uiTheme"}, {"theme", m_uiTheme}});
    }
    if (m_pendingStudioCharIdx >= 0) {
      const int idx = m_pendingStudioCharIdx;
      m_pendingStudioCharIdx = -1;
      SwitchToStudio(idx);
    } else {
      UpdateStudioOverlayState();
    }
  } else if (type == "selectChar") {
    SelectCharacter(msg.value("index", -1));
  } else if (type == "openStudio" || type == "switchStudioChar") {
    SwitchToStudio(msg.value("index", m_selectedIndex));
  } else if (type == "backToLibrary") {
    SwitchToLibrary();
  } else if (type == "beginBackToLibrary") {
    KillTimer(m_hwnd, kTimerViewportReveal);
    KillTimer(m_hwnd, kTimerViewportShow);
    m_viewportRevealPending = true;
    if (m_viewport.childHwnd && IsWindow(m_viewport.childHwnd)) {
      ShowWindow(m_viewport.childHwnd, SW_HIDE);
    }
  } else if (type == "baTransitionHoldReady") {
    const uint64_t token = msg.value("token", uint64_t{0});
    if (m_viewMode != ViewMode::Studio || m_devHoldReady || (token != 0 && token != m_devHoldToken)) return;
    // Use CapturePreview as a Viz DrawAndSwap barrier before FinishViewportReveal() promotes m_devHostHwnd.
    auto markReady = [this, gen = m_webviewGen, expectedToken = m_devHoldToken]() {
      if (gen != m_webviewGen || m_exiting || m_viewMode != ViewMode::Studio || expectedToken != m_devHoldToken) return;
      m_devHoldReady = true;
      m_devHoldReadyTick = GetTickCount64();
    };
    if (m_devWebview) {
      ComPtr<IStream> stream;
      stream.Attach(SHCreateMemStream(nullptr, 0));
      if (stream) {
        const HRESULT hr = m_devWebview->CapturePreview(
            COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_JPEG,
            stream.Get(),
            Callback<ICoreWebView2CapturePreviewCompletedHandler>(
                [markReady, stream](HRESULT) -> HRESULT {
                  markReady();
                  return S_OK;
                })
                .Get());
        if (SUCCEEDED(hr)) return;
      }
    }
    markReady();
  } else if (type == "baTransitionRevealDone") {
    KillTimer(m_hwnd, kTimerViewportShow);
    if (m_viewMode == ViewMode::Studio && m_viewportRevealPending) {
      m_viewportRevealPending = false;
      SyncViewportRect(true);
    }
  } else if (type == "setUiTheme") {
    const std::string th = msg.value("theme", std::string("arona"));
    m_uiTheme = (th == "plana") ? "plana" : "arona";
    if (m_config.uiTheme != m_uiTheme) {
      m_config.uiTheme = m_uiTheme;
      SaveConfig(m_config);
    }
    if (m_devController) {
      ComPtr<ICoreWebView2Controller2> ctrl2;
      if (SUCCEEDED(m_devController->QueryInterface(IID_PPV_ARGS(&ctrl2))) && ctrl2) {
        const COREWEBVIEW2_COLOR bg = (m_uiTheme == "plana")
            ? COREWEBVIEW2_COLOR{255, 13, 10, 22}
            : COREWEBVIEW2_COLOR{255, 9, 13, 20};
        ctrl2->put_DefaultBackgroundColor(bg);
      }
    }
    if (m_devWebview) {
      PostJson(m_devWebview.Get(), {{"type", "uiTheme"}, {"theme", m_uiTheme}});
    }
  } else if (type == "reloadStudio") {
    ReloadViewport();
  } else if (type == "refreshLibrary") {
    RefreshLibrary();
    PushWallpaperState();
  } else if (type == "openFolder") {
    OpenCharacterFolder(msg.value("index", m_selectedIndex));
  } else if (type == "openPath") {
    const std::wstring p = Utf8ToWide(msg.value("path", ""));
    std::error_code ec;
    if (!p.empty() && fs::is_directory(p, ec) && !ec) {
      ShellExecuteW(m_hwnd, L"explore", p.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    }
  } else if (type == "exportActiveWE") {
    if (IsShittimWallpaperPath(m_activeCharDir.wstring())) return;
    m_openExportOnLibraryReady = true;
    SwitchToLibrary();
  } else if (type == "browsePreview") {
    const std::wstring chosen = BrowsePreviewFile(m_hwnd);
    PostJson(m_webview.Get(), {{"type", "previewPicked"}, {"path", WideToUtf8(chosen)}});
  } else if (type == "browseRawFolder") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select Raw Extracted Character Folder");
    const std::wstring baseName = chosen.empty() ? L"" : fs::path(chosen).filename().wstring();
    PostJson(m_webview.Get(), {
        {"type", "rawFolderPicked"},
        {"path", WideToUtf8(chosen)},
        {"folderName", WideToUtf8(baseName)},
    });
  } else if (type == "browseBaadDir") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select BAAD Folder (containing baad.exe & baax.exe)");
    if (!chosen.empty()) {
      m_config.baadDir = chosen;
      SaveConfig(m_config);
    }
    std::error_code ecTool;
    const bool baadReady = !m_config.baadDir.empty() && fs::is_regular_file(fs::path(m_config.baadDir) / L"baad.exe", ecTool) && !ecTool;
    PostJson(m_webview.Get(), {{"type", "toolPathPicked"}, {"target", "baadDir"}, {"path", WideToUtf8(chosen)}, {"ready", baadReady}});
  } else if (type == "browseAssetStudioCli") {
    const std::wstring chosen = BrowseExeFile(m_hwnd, L"Locate AssetStudio.CLI.exe");
    if (!chosen.empty()) {
      m_config.assetStudioCliPath = chosen;
      SaveConfig(m_config);
    }
    std::error_code ecTool;
    const bool cliReady = !m_config.assetStudioCliPath.empty() && fs::is_regular_file(fs::path(m_config.assetStudioCliPath), ecTool) && !ecTool;
    PostJson(m_webview.Get(), {{"type", "toolPathPicked"}, {"target", "assetStudioCli"}, {"path", WideToUtf8(chosen)}, {"ready", cliReady}});
  } else if (type == "downloadImportTools") {
    if (m_importRunning.load()) {
      PostJson(m_webview.Get(), {{"type", "toolsDownloadDone"}, {"ok", false}, {"error", "Another import or download is already running."}});
      return;
    }
    const fs::path configDir = studio::platform::GetUserConfigDir();
    const fs::path toolsRoot = configDir.empty()
                                   ? (fs::path(GetExecutableDir()) / L"tools")
                                   : (configDir / L"tools");
    if (m_importThread.joinable()) m_importThread.join();
    m_importRunning = true;
    HWND hwnd = m_hwnd;
    m_importThread = std::thread([hwnd, toolsRoot]() {
      auto onLog = [hwnd](const std::string& line) {
        auto* payload = new std::string(line);
        if (!PostMessageW(hwnd, WM_APP_IMPORT_LOG, 0, reinterpret_cast<LPARAM>(payload))) {
          delete payload;
        }
      };
      auto* res = new DownloadToolsResult(downloadImportTools(toolsRoot, onLog));
      if (!PostMessageW(hwnd, WM_APP_TOOLS_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
      }
    });
  } else if (type == "syncPresets") {
    if (m_updaterRunning.load() || m_importRunning.load()) {
      PostJson(m_webview.Get(), {{"type", "presetsSyncDone"}, {"ok", false}, {"error", "Another update or import is already running."}});
      return;
    }
    fs::path presetsRoot;
    fs::path cur = fs::path(GetExecutableDir());
    for (int depth = 0; depth < 6; ++depth) {
      const fs::path cand = cur / L"presets";
      std::error_code pec;
      if (fs::is_regular_file(cand / L"index.json", pec)) {
        presetsRoot = cand;
        break;
      }
      if (!cur.has_parent_path() || cur.parent_path() == cur) break;
      cur = cur.parent_path();
    }
    if (presetsRoot.empty()) {
      presetsRoot = fs::path(GetExecutableDir()) / L"presets";
    }
    if (m_updaterThread.joinable()) m_updaterThread.join();
    m_updaterRunning = true;
    HWND hwnd = m_hwnd;
    m_updaterThread = std::thread([hwnd, presetsRoot]() {
      auto onLog = [hwnd](const std::string& line) {
        auto* payload = new std::string(line);
        if (!PostMessageW(hwnd, WM_APP_UPDATER_LOG, 0, reinterpret_cast<LPARAM>(payload))) {
          delete payload;
        }
      };
      auto* res = new SyncPresetsResult(syncPresetsFromGitHub(presetsRoot, onLog));
      if (!PostMessageW(hwnd, WM_APP_PRESETS_SYNC_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
      }
    });
  } else if (type == "checkAppUpdate") {
    const bool silent = msg.value("silent", false);
    if (m_updaterRunning.load()) {
      if (!silent) {
        PostJson(m_webview.Get(), {{"type", "appUpdateCheckDone"}, {"silent", false}, {"ok", false}, {"error", "Another update operation is already running."}});
      }
      return;
    }
    if (m_updaterThread.joinable()) m_updaterThread.join();
    m_updaterSilent = silent;
    m_updaterRunning = true;
    HWND hwnd = m_hwnd;
    m_updaterThread = std::thread([hwnd]() {
      auto* res = new CheckAppUpdateResult(checkAppUpdateFromGitHub());
      if (!PostMessageW(hwnd, WM_APP_APP_UPDATE_CHECK_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
      }
    });
  } else if (type == "installAppUpdate") {
    if (m_updaterRunning.load() || m_importRunning.load()) {
      PostJson(m_webview.Get(), {{"type", "appUpdateInstallError"}, {"error", "Another update or import is already running."}});
      return;
    }
    const std::string assetUrl = msg.value("assetUrl", std::string{});
    const std::string assetName = msg.value("assetName", std::string{});
    const std::string sha256Url = msg.value("sha256Url", std::string{});
    if (assetUrl.empty()) {
      PostJson(m_webview.Get(), {{"type", "appUpdateInstallError"}, {"error", "Missing release download URL."}});
      return;
    }
    const fs::path appDir = fs::path(GetExecutableDir());
    if (m_updaterThread.joinable()) m_updaterThread.join();
    m_updaterRunning = true;
    HWND hwnd = m_hwnd;
    m_updaterThread = std::thread([hwnd, assetUrl, assetName, sha256Url, appDir]() {
      auto onLog = [hwnd](const std::string& line) {
        auto* payload = new std::string(line);
        if (!PostMessageW(hwnd, WM_APP_UPDATER_LOG, 0, reinterpret_cast<LPARAM>(payload))) {
          delete payload;
        }
      };
      auto* res = new StageAppUpdateResult(downloadAndStageAppUpdate(assetUrl, assetName, appDir, onLog, sha256Url));
      if (!PostMessageW(hwnd, WM_APP_APP_UPDATE_STAGE_DONE, 0, reinterpret_cast<LPARAM>(res))) {
        delete res;
      }
    });
  } else if (type == "browseBundleFolder") {
    const std::wstring chosen = PickFolderDialog(m_hwnd, L"Select Local .bundle Folder (optional)");
    const std::wstring baseName = chosen.empty() ? L"" : fs::path(chosen).filename().wstring();
    PostJson(m_webview.Get(), {
        {"type", "toolPathPicked"},
        {"target", "bundleDir"},
        {"path", WideToUtf8(chosen)},
        {"folderName", WideToUtf8(baseName)},
    });
  } else if (type == "exportWESubmit") {
    const int idx = msg.value("index", m_selectedIndex);
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "export"}, {"error", "Select a character first."}});
      return;
    }
    if (m_allChars[idx].isBuiltInShittim) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "export"}, {"error", "Built-in Shittim Chest wallpapers cannot be exported."}});
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "export"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}});
      return;
    }
    if (m_config.weMyProjectsDir.empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "export"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    ExportOptions opts;
    opts.sourceCharDir = m_allChars[idx].fullPath;
    opts.weMyProjectsDir = m_config.weMyProjectsDir;
    opts.engineProdDir = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    opts.templateDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
    opts.targetFolderName = folderName;
    opts.title = msg.value("title", "");
    const std::wstring prev = Utf8ToWide(msg.value("previewPath", ""));
    if (!prev.empty()) opts.optionalPreviewFile = prev;
    opts.preserveWorkshopId = msg.value("preserveWorkshopId", true);

    const auto modeIt = m_config.uiPrefs.find("shittim_wallpaper_sub_mode");
    const std::string globalSubMode =
        (modeIt != m_config.uiPrefs.end() && modeIt->second == "memorial") ? "memorial" : "bubble";
    const json charOverrides = LoadCharacterPropertyOverrides(MakeCharacterKey(opts.sourceCharDir));
    if (charOverrides.contains("subtitle_display_mode") && charOverrides["subtitle_display_mode"].is_string()) {
      opts.subtitleDisplayMode =
          (charOverrides["subtitle_display_mode"].get<std::string>() == "memorial") ? "memorial" : "bubble";
    } else {
      opts.subtitleDisplayMode = globalSubMode;
    }
    if (charOverrides.contains("bubble_tail") && charOverrides["bubble_tail"].is_string()) {
      const std::string t = charOverrides["bubble_tail"].get<std::string>();
      opts.bubbleTail = (t == "left" || t == "right" || t == "none") ? t : "auto";
    } else {
      opts.bubbleTail = "auto";
    }
    auto readClampedOffset = [&](const char* key, int lo, int hi) -> int {
      if (charOverrides.contains(key) && charOverrides[key].is_number()) {
        const double dv = charOverrides[key].get<double>();
        if (std::isfinite(dv)) return std::clamp(static_cast<int>(std::lround(dv)), lo, hi);
      }
      return 0;
    };
    opts.bubbleOffsetX = readClampedOffset("bubble_offset_x", -600, 600);
    opts.bubbleOffsetY = readClampedOffset("bubble_offset_y", -400, 400);

    const ExportResult res = exportToWallpaperEngine(opts);
    if (!res.ok) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "export"}, {"error", res.error}});
      return;
    }
    RefreshLibrary();
    PostJson(m_webview.Get(), {
        {"type", "modalSuccess"},
        {"modal", "export"},
        {"message", "Exported to " + WideToUtf8(res.targetDir.filename().wstring())},
        {"actionPath", WideToUtf8(res.targetDir.wstring())},
    });
  } else if (type == "importNewSubmit") {
    const std::wstring rawDir = Utf8ToWide(msg.value("rawDir", ""));
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (rawDir.empty() || !fs::is_directory(rawDir)) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Raw character folder does not exist."}});
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}});
      return;
    }
    if (m_config.weMyProjectsDir.empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot = m_config.weMyProjectsDir;
    const fs::path targetDir = (weRoot / folderName).lexically_normal();
    const fs::path engineProd = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    const fs::path templateDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;

    const fs::path nativePlayer = ResolveNativePlayerExe();
    const ImportResult res = importNewCharacter(rawDir, targetDir, msg.value("title", ""), engineProd, templateDir, nativePlayer);
    if (!res.ok) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", res.error}});
      return;
    }
    RefreshLibrary(res.targetDir.wstring());
    PostJson(m_webview.Get(), {
        {"type", "modalSuccess"},
        {"modal", "import"},
        {"message", "Imported " + WideToUtf8(res.targetDir.filename().wstring())},
        {"actionPath", WideToUtf8(res.targetDir.wstring())},
    });
  } else if (type == "importExtractSubmit") {
    if (m_importRunning.load()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "An extraction is already running."}});
      return;
    }
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (!IsSafeFolderName(folderName)) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Invalid folder name (no / \\ : * ? \" < > |)."}});
      return;
    }
    const std::wstring baadDirW = Utf8ToWide(msg.value("baadDir", ""));
    const std::wstring cliPathW = Utf8ToWide(msg.value("assetStudioCliPath", ""));
    if (!baadDirW.empty() || !cliPathW.empty()) {
      if (!baadDirW.empty()) m_config.baadDir = baadDirW;
      if (!cliPathW.empty()) m_config.assetStudioCliPath = cliPathW;
      SaveConfig(m_config);
    }

    if (m_config.weMyProjectsDir.empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot = m_config.weMyProjectsDir;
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
    const std::string presetId = msg.value("presetId", "");
    if (!presetId.empty() && IsSafeFolderName(Utf8ToWide(presetId))) {
      std::error_code pec;
      fs::path cur = fs::path(GetExecutableDir());
      for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
        const fs::path cand = cur / L"presets" / Utf8ToWide(presetId);
        if (fs::is_directory(cand, pec)) {
          opts.presetDir = cand;
          break;
        }
        const fs::path parent = cur.parent_path();
        if (parent == cur) break;
        cur = parent;
      }
    }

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
  } else if (type == "cancelImportBatch") {
    if (m_importRunning.load()) {
      m_importCancel = true;
      if (m_webview) {
        PostJson(m_webview.Get(), {{"type", "importLog"}, {"line", "[Batch] Stop requested — finishing current character..."}});
      }
    }
  } else if (type == "saveDevToolsConfig") {
    if (msg.contains("config") && msg["config"].is_object()) {
      std::error_code dtec;
      const fs::path dtPath = fs::path(GetConfigPath()).parent_path() / L"devtools.json";
      if (!dtPath.parent_path().empty()) {
        fs::create_directories(dtPath.parent_path(), dtec);
      }
      try {
        std::ofstream dtf(dtPath, std::ios::binary | std::ios::trunc);
        if (dtf) {
          dtf << msg["config"].dump(2) << "\n";
        }
      } catch (...) {}
      m_wallpaperHost.ReloadShittimDevtools(dtPath);
    }
  } else if (type == "importAllPresets") {
    if (m_importRunning.load()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "An import or download is already running."}});
      return;
    }
    const std::wstring baadDirW = Utf8ToWide(msg.value("baadDir", ""));
    const std::wstring cliPathW = Utf8ToWide(msg.value("assetStudioCliPath", ""));
    if (!baadDirW.empty() || !cliPathW.empty()) {
      if (!baadDirW.empty()) m_config.baadDir = baadDirW;
      if (!cliPathW.empty()) m_config.assetStudioCliPath = cliPathW;
      SaveConfig(m_config);
    }
    std::error_code toolEc;
    const bool baadOk = !m_config.baadDir.empty() &&
                        fs::is_regular_file(fs::path(m_config.baadDir) / L"baad.exe", toolEc) && !toolEc;
    toolEc.clear();
    const bool cliOk = !m_config.assetStudioCliPath.empty() &&
                       fs::is_regular_file(fs::path(m_config.assetStudioCliPath), toolEc) && !toolEc;
    if (!baadOk) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "BAAD (baad.exe) was not found. Click Download tools or locate your BAAD folder first."}});
      return;
    }
    if (!cliOk) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "AssetStudio.CLI.exe was not found. Click Download tools or locate AssetStudio.CLI.exe first."}});
      return;
    }
    if (m_config.weMyProjectsDir.empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    std::error_code pec;
    fs::path presetsRoot;
    fs::path cur = fs::path(GetExecutableDir());
    for (int depth = 0; depth < 6 && !cur.empty(); ++depth) {
      const fs::path cand = cur / L"presets";
      if (fs::is_regular_file(cand / L"index.json", pec)) {
        presetsRoot = cand;
        break;
      }
      const fs::path parent = cur.parent_path();
      if (parent == cur) break;
      cur = parent;
    }
    if (presetsRoot.empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Curated presets folder (presets/index.json) was not found."}});
      return;
    }
    json indexJson;
    try {
      std::ifstream f(presetsRoot / L"index.json", std::ios::binary);
      indexJson = json::parse(f);
    } catch (...) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "Failed to read presets/index.json."}});
      return;
    }
    if (!indexJson.is_object() || !indexJson.contains("presets") || !indexJson["presets"].is_array() || indexJson["presets"].empty()) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "import"}, {"error", "No presets found in presets/index.json."}});
      return;
    }

    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot = m_config.weMyProjectsDir;
    const fs::path engineProd = m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir;
    const fs::path tplDir = m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir;
    const fs::path nativeExe = ResolveNativePlayerExe();
    const std::string platformStr = msg.value("platform", "windows");
    const std::string serverOverride = msg.value("server", "japan");
    json presetList = indexJson["presets"];

    if (m_importThread.joinable()) m_importThread.join();
    m_importCancel = false;
    m_importRunning = true;
    HWND hwnd = m_hwnd;
    std::atomic<bool>* cancelFlag = &m_importCancel;
    m_importThread = std::thread([hwnd, cancelFlag, presetList = std::move(presetList), presetsRoot, weRoot,
                                  baadDirW, cliPathW, engineProd, tplDir, nativeExe, platformStr, serverOverride]() mutable {
      auto emit = [hwnd](const std::string& line) {
        auto* payload = new std::string(line);
        if (!PostMessageW(hwnd, WM_APP_IMPORT_LOG, 0, reinterpret_cast<LPARAM>(payload))) {
          delete payload;
        }
      };
      auto emitProgress = [hwnd](int current, int total, int imported, int skipped, int failed,
                                 const std::string& title, const std::string& stage) {
        auto* info = new BatchProgressInfo{current, total, imported, skipped, failed, title, stage};
        if (!PostMessageW(hwnd, WM_APP_BATCH_PROGRESS, 0, reinterpret_cast<LPARAM>(info))) {
          delete info;
        }
      };
      auto* batchRes = new BatchPresetsResult();
      batchRes->ok = true;
      const size_t total = presetList.size();
      emit("[Batch] Starting download for " + std::to_string(total) + " curated presets (already-installed folders will be skipped)...");
      for (size_t i = 0; i < total; ++i) {
        if (cancelFlag->load()) {
          batchRes->cancelled = true;
          emit("[Batch] Stopped by user.");
          break;
        }
        const auto& p = presetList[i];
        const std::string id = p.value("id", "");
        const std::string title = p.value("title", id);
        const std::string charId = p.value("charId", "");
        const std::string folderStr = p.value("folderName", id);
        const std::string bgmSource = p.value("bgmSource", "baad");
        const std::string bgmFilter = p.value("bgmFilter", "");
        const std::string bgmFile = p.value("bgmFile", "");
        const std::string server = p.value("server", serverOverride);
        const std::wstring folderW = Utf8ToWide(folderStr);
        const int curIdx = static_cast<int>(i + 1);
        const int totalInt = static_cast<int>(total);
        const std::string prefix = "[Batch " + std::to_string(curIdx) + "/" + std::to_string(totalInt) + "] ";
        if (!IsSafeFolderName(folderW) || charId.empty()) {
          emit(prefix + "Skipped invalid preset entry: " + title);
          batchRes->failed++;
          emitProgress(curIdx, totalInt, batchRes->imported, batchRes->skipped, batchRes->failed, title, "Failed");
          continue;
        }
        const fs::path targetDir = (weRoot / folderW).lexically_normal();
        std::error_code ec;
        bool alreadyInstalled = false;
        if (fs::is_directory(targetDir, ec)) {
          for (const auto& entry : fs::directory_iterator(targetDir, ec)) {
            if (entry.is_regular_file(ec) && ToLowerWide(entry.path().extension().wstring()) == L".skel") {
              alreadyInstalled = true;
              break;
            }
          }
        }
        if (alreadyInstalled) {
          emit(prefix + "Skipped " + title + " (already installed)");
          batchRes->skipped++;
          emitProgress(curIdx, totalInt, batchRes->imported, batchRes->skipped, batchRes->failed, title, "Skipped");
          continue;
        }
        emit(prefix + "Importing " + title + " (" + charId + ")...");
        emitProgress(curIdx, totalInt, batchRes->imported, batchRes->skipped, batchRes->failed, title, "Downloading...");
        ExtractBundleOptions opts;
        opts.baadDir = baadDirW;
        opts.assetStudioCliPath = cliPathW;
        opts.nativePlayerExe = nativeExe;
        opts.charId = charId;
        opts.bgmTrack = (bgmSource == "preset") ? "" : (!bgmFilter.empty() ? bgmFilter : bgmFile);
        opts.server = server.empty() ? serverOverride : server;
        opts.platform = platformStr;
        opts.targetDir = targetDir;
        opts.title = title;
        opts.engineProdDir = engineProd;
        opts.templateDir = tplDir;
        opts.presetDir = presetsRoot / Utf8ToWide(id);
        opts.onLog = emit;
        const ImportResult ir = extractBundleAndImport(opts);
        if (ir.ok) {
          emit(prefix + "Done: " + title);
          batchRes->imported++;
          emitProgress(curIdx, totalInt, batchRes->imported, batchRes->skipped, batchRes->failed, title, "Done");
        } else {
          emit(prefix + "FAILED " + title + ": " + ir.error);
          batchRes->failed++;
          emitProgress(curIdx, totalInt, batchRes->imported, batchRes->skipped, batchRes->failed, title, "Failed");
        }
      }
      emit("[Batch] Finished — imported: " + std::to_string(batchRes->imported) +
           ", skipped: " + std::to_string(batchRes->skipped) +
           ", failed: " + std::to_string(batchRes->failed) +
           (batchRes->cancelled ? " (stopped early)" : ""));
      if (!PostMessageW(hwnd, WM_APP_BATCH_PRESETS_DONE, 0, reinterpret_cast<LPARAM>(batchRes))) {
        delete batchRes;
      }
    });
  } else if (type == "deleteCharacterConfirm") {
    const int idx = msg.value("index", -1);
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "delete"}, {"error", "Invalid wallpaper selection."}});
      return;
    }
    const CharacterEntry target = m_allChars[idx];
    if (target.isBuiltInShittim || IsShittimWallpaperPath(target.fullPath)) {
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "delete"},
                  {"error", "Built-in Shittim Chest wallpapers cannot be deleted."}});
      return;
    }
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
      PostJson(m_webview.Get(), {{"type", "modalError"}, {"modal", "delete"},
                  {"error", "Failed to move folder to Recycle Bin (code " + std::to_string(shRes) + "). Close any app using its files."}});
      return;
    }
    RefreshLibrary();
    PostJson(m_webview.Get(), {
        {"type", "modalSuccess"},
        {"modal", "delete"},
        {"message", "Moved \"" + WideToUtf8(target.title) + "\" to Recycle Bin."},
    });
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
      m_pausedByFullscreen = false;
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
  } else if (type == "saveUiPrefs") {
    if (msg.contains("prefs") && msg["prefs"].is_object()) {
      bool changed = false;
      bool shittimPropsChanged = false;
      for (const auto& [k, v] : msg["prefs"].items()) {
        if (!IsAllowedUiPrefKey(k) || !v.is_string()) continue;
        const std::string val = v.get<std::string>();
        if (val.size() > 128) continue;
        auto it = m_config.uiPrefs.find(k);
        if (it == m_config.uiPrefs.end() || it->second != val) {
          m_config.uiPrefs[k] = val;
          changed = true;
          if (k == "shittim_show_subtitles" || k == "shittim_click_fx" ||
              k == "shittim_wallpaper_sub_mode" || k == "shittim_subtitle_style" ||
              k == "shittim_bgm_track" || k == "shittim_bgm_vol" || k == "shittim_bgm_enabled") {
            shittimPropsChanged = true;
          }
        }
        if (k == "shittim_theme" && (val == "plana" || val == "arona")) {
          if (m_config.uiTheme != val || m_uiTheme != val) {
            m_config.uiTheme = val;
            m_uiTheme = val;
            changed = true;
          }
        }
      }
      if (changed) SaveConfig(m_config);
      if (shittimPropsChanged) SyncShittimSettingsToHost();
    }
  } else if (type == "setGpuPreference") {
    if (msg.contains("uiPrefs") && msg["uiPrefs"].is_object()) {
      for (const auto& [k, v] : msg["uiPrefs"].items()) {
        if (!IsAllowedUiPrefKey(k) || !v.is_string()) continue;
        const std::string val = v.get<std::string>();
        if (val.size() <= 128) {
          m_config.uiPrefs[k] = val;
          if (k == "shittim_theme" && (val == "plana" || val == "arona")) {
            m_config.uiTheme = val;
            m_uiTheme = val;
          }
        }
      }
    }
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
  } else if (type == "setHighPriorityStartup") {
    const bool enable = msg.value("enabled", true);
    const bool keepStandard = msg.value("keepStandardStartup", true);
    std::string err;
    const bool ok = SetHighPriorityStartup(enable, &err);
    if (ok && !enable && keepStandard) {
      SetLaunchOnStartup(true);
    }
    if (m_webview && m_viewMode == ViewMode::Library) {
      json reply = {
          {"type", "startupState"},
          {"launchOnStartup", IsLaunchOnStartupEnabled()},
          {"highPriorityStartup", IsHighPriorityStartupEnabled()},
      };
      PostJson(m_webview.Get(), reply);
    }
    if (!ok && !err.empty() && err.find("cancelled") == std::string::npos) {
      SendToast(err, "error");
    }
  } else if (type == "saveStudioSettings") {
    const std::string nextGpu = msg.value("gpuPreference", m_config.gpuPreference);
    const std::wstring nextProj = Utf8ToWide(msg.value("weMyProjectsDir", ""));
    const std::wstring nextWork = Utf8ToWide(msg.value("weWorkshopDir", ""));
    const bool nextFullscreen = msg.value("startFullscreen", m_config.startFullscreen);
    const bool hasStartup = msg.contains("launchOnStartup") && msg["launchOnStartup"].is_boolean();
    const bool nextStartup = hasStartup ? msg["launchOnStartup"].get<bool>() : IsLaunchOnStartupEnabled();
    const std::string nextStartupAction = msg.value("startupAction", m_config.startupAction);

    const bool oldStudioDgpu = UseDiscreteGpuForStudio(m_config.gpuPreference);
    const bool oldWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
    if (nextGpu == "igpu" || nextGpu == "dgpu") m_config.gpuPreference = nextGpu;
    auto applyCappedFps = [&](const char* key, int& dst) {
      if (msg.contains(key) && msg[key].is_number_integer()) {
        const int v = msg[key].get<int>();
        if (v == 0 || v == 30 || v == 60) dst = v;
      }
    };
    applyCappedFps("devtoolsFps", m_config.devtoolsFps);
    applyCappedFps("classroomFps", m_config.classroomFps);
    if (nextProj.empty()) {
      const std::wstring defLobbies = GetDefaultLobbiesDir();
      if (!defLobbies.empty()) {
        std::error_code ec;
        fs::create_directories(fs::path(defLobbies), ec);
      }
      m_config.weMyProjectsDir = defLobbies;
    } else {
      m_config.weMyProjectsDir = nextProj;
    }
    m_config.weWorkshopDir = nextWork;
    m_config.startFullscreen = nextFullscreen;
    if (nextStartupAction == "wallpaper" || nextStartupAction == "shittim" || nextStartupAction == "both") {
      m_config.startupAction = nextStartupAction;
    }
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
    if (msg.contains("autoCheckUpdates") && msg["autoCheckUpdates"].is_boolean()) {
      m_config.autoCheckUpdates = msg["autoCheckUpdates"].get<bool>();
    }
    if (msg.contains("uiPrefs") && msg["uiPrefs"].is_object()) {
      for (const auto& [k, v] : msg["uiPrefs"].items()) {
        if (!IsAllowedUiPrefKey(k) || !v.is_string()) continue;
        const std::string val = v.get<std::string>();
        if (val.size() <= 128) {
          m_config.uiPrefs[k] = val;
          if (k == "shittim_theme" && (val == "plana" || val == "arona")) {
            m_config.uiTheme = val;
            m_uiTheme = val;
          }
        }
      }
    }
    SaveConfig(m_config);
    SyncPlaybackPolicyToHost();
    SyncShittimSettingsToHost();
    if (hasStartup) {
      SetLaunchOnStartup(nextStartup);
      if (m_webview && m_viewMode == ViewMode::Library) {
        json reply = {
            {"type", "startupState"},
            {"launchOnStartup", IsLaunchOnStartupEnabled()},
            {"highPriorityStartup", IsHighPriorityStartupEnabled()},
        };
        PostJson(m_webview.Get(), reply);
      }
    }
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
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      if (m_allChars[idx].isBuiltInShittim) return;
      const fs::path charDir(m_allChars[idx].fullPath);
      const std::string charKey = MakeCharacterKey(charDir);
      json overrides = LoadCharacterPropertyOverrides(charKey);
      auto assignProp = [&](const std::string& k, const json& v) {
        if (k == "subtitle_display_mode") {
          overrides[k] = (v.is_string() && v.get<std::string>() == "memorial") ? "memorial" : "bubble";
        } else if (k == "bubble_tail") {
          const std::string t = v.is_string() ? v.get<std::string>() : "";
          overrides[k] = (t == "left" || t == "right" || t == "none") ? t : "auto";
        } else if (k == "bubble_offset_x") {
          const double dv = v.is_number() ? v.get<double>() : 0.0;
          overrides[k] = std::isfinite(dv) ? std::clamp(static_cast<int>(std::lround(dv)), -600, 600) : 0;
        } else if (k == "bubble_offset_y") {
          const double dv = v.is_number() ? v.get<double>() : 0.0;
          overrides[k] = std::isfinite(dv) ? std::clamp(static_cast<int>(std::lround(dv)), -400, 400) : 0;
        } else {
          overrides[k] = v;
        }
      };
      bool updated = false;
      if (msg.contains("props") && msg["props"].is_object()) {
        for (const auto& [k, v] : msg["props"].items()) {
          if (!k.empty()) { assignProp(k, v); updated = true; }
        }
      } else {
        const std::string key = msg.value("key", "");
        if (!key.empty() && msg.contains("value")) {
          assignProp(key, msg["value"]);
          updated = true;
        }
      }
      if (!updated) return;
      SaveCharacterPropertyOverrides(charKey, overrides);

      const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, tplDir);
      json payload = BuildWePropertiesPayload(props);
      if (!overrides.contains("subtitle_display_mode")) {
        const auto modeIt = m_config.uiPrefs.find("shittim_wallpaper_sub_mode");
        const std::string globalMode =
            (modeIt != m_config.uiPrefs.end() && modeIt->second == "memorial") ? "memorial" : "bubble";
        payload["subtitle_display_mode"] = {{"value", globalMode}};
      }
      ApplyPropertiesToViews(charDir, payload.dump());
    }
  } else if (type == "resetProps") {
    const int idx = msg.value("index", m_selectedIndex);
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      if (m_allChars[idx].isBuiltInShittim) return;
      const fs::path charDir(m_allChars[idx].fullPath);
      ResetCharacterPropertyOverrides(MakeCharacterKey(charDir));

      const fs::path tplDir = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, tplDir);
      json payload = BuildWePropertiesPayload(props);
      const auto modeIt = m_config.uiPrefs.find("shittim_wallpaper_sub_mode");
      const std::string globalMode =
          (modeIt != m_config.uiPrefs.end() && modeIt->second == "memorial") ? "memorial" : "bubble";
      payload["subtitle_display_mode"] = {{"value", globalMode}};
      ApplyPropertiesToViews(charDir, payload.dump());
      PushCharProperties(idx);
    }
  }
}
