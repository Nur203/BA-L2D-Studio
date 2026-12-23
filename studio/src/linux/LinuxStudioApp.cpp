#ifndef _WIN32

#include "linux/LinuxStudioApp.h"
#include "DevSaveBridge.h"
#include "ProjectProperties.h"
#include "StudioUiHtml.h"
#include "WallpaperExporter.h"
#include "platform/StudioPlatform.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

namespace fs = std::filesystem;
using json = nlohmann::json;

namespace {

constexpr const char* kSchemeName = "ba-studio";
constexpr const char* kSchemeOrigin = "ba-studio://ba-studio.local/";
constexpr const char* kLibraryUrl = "ba-studio://ba-studio.local/__ui/index.html";
constexpr const char* kDevToolsUrl = "ba-studio://ba-studio.local/__ui/devtools/hybrid.html";
constexpr const char* kEntryUrl = "ba-studio://ba-studio.local/index.html";
constexpr const char* kWinOrigin = "https://ba-studio.local/";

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

constexpr const char* kBridgeAndStudioShimScript = R"JS(
(() => {
  if (window.__baLinuxBridgeInstalled) return;
  window.__baLinuxBridgeInstalled = true;

  const listeners = new Map();
  window.__baStudioDispatch = (msg) => {
    const data = typeof msg === "string" ? JSON.parse(msg) : msg;
    const list = listeners.get("message");
    if (!list) return;
    for (const fn of list.slice()) {
      try { fn({ data }); } catch (e) { console.error(e); }
    }
  };

  window.chrome = window.chrome || {};
  window.chrome.webview = {
    postMessage(m) {
      window.webkit.messageHandlers.baStudio.postMessage(
        typeof m === "string" ? m : JSON.stringify(m)
      );
    },
    addEventListener(t, fn) {
      if (typeof fn !== "function") return;
      let list = listeners.get(t);
      if (!list) { list = []; listeners.set(t, list); }
      if (!list.includes(fn)) list.push(fn);
    },
    removeEventListener(t, fn) {
      const list = listeners.get(t);
      if (!list) return;
      const idx = list.indexOf(fn);
      if (idx >= 0) list.splice(idx, 1);
    }
  };

  const origFetch = window.fetch.bind(window);
  const pending = new Map();
  let nextId = 1;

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

  window.fetch = function(input, init) {
    try {
      const rawUrl = typeof input === "string" ? input : (input && input.url) || "";
      const parsed = new URL(rawUrl, location.href);
      if (parsed.pathname === "/__dev/save") {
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

  if (!location.pathname.startsWith("/__ui/")) {
    let hidden = false;
    const toggleBar = () => {
      const bar = document.getElementById("__baStudioBar");
      if (!bar) return;
      hidden = !hidden;
      bar.style.display = hidden ? "none" : "flex";
    };
    const mountBar = () => {
      if (document.getElementById("__baStudioBar") || !document.body) return;
      const bar = document.createElement("div");
      bar.id = "__baStudioBar";
      bar.style.cssText = [
        "position:fixed", "top:10px", "left:50%", "transform:translateX(-50%)",
        "z-index:2147483640", "display:flex", "align-items:center", "gap:6px",
        "padding:4px 8px", "border-radius:999px",
        "background:rgba(17,19,24,0.88)", "backdrop-filter:blur(10px)",
        "border:1px solid rgba(255,255,255,0.14)", "box-shadow:0 6px 20px rgba(0,0,0,0.45)",
        "font-family:system-ui,sans-serif", "font-size:12px", "color:#eef1f7",
        "opacity:0.38", "transition:opacity 0.18s ease"
      ].join(";");
      bar.addEventListener("mouseenter", () => { bar.style.opacity = "1"; });
      bar.addEventListener("mouseleave", () => { bar.style.opacity = "0.38"; });

      const mkBtn = (label, onClick, bg) => {
        const b = document.createElement("button");
        b.textContent = label;
        b.style.cssText = [
          "height:24px", "padding:0 10px", "border-radius:999px",
          "border:1px solid rgba(255,255,255,0.14)",
          "background:" + (bg || "rgba(255,255,255,0.08)"),
          "color:#fff", "font-size:11.5px", "font-weight:600", "cursor:pointer", "white-space:nowrap"
        ].join(";");
        b.addEventListener("click", (e) => { e.stopPropagation(); onClick(); });
        return b;
      };
      const post = (m) => window.chrome.webview.postMessage(m);
      const backBtn = mkBtn("\u2190 Library", () => post({ type: "backToLibrary" }));
      const sel = document.createElement("select");
      sel.id = "__baStudioBarSelect";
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
      const relBtn = mkBtn("Reload", () => post({ type: "reloadStudio" }));
      const hideBtn = mkBtn("\u00d7", toggleBar, "transparent");
      hideBtn.style.padding = "0 7px";
      bar.append(backBtn, sel, wpBtn, relBtn, hideBtn);
      document.body.appendChild(bar);
      post({ type: "studioOverlayReady" });
    };
    window.addEventListener("keydown", (e) => {
      if (e.altKey && e.key === "ArrowLeft") {
        e.preventDefault();
        window.chrome.webview.postMessage({ type: "backToLibrary" });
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

std::string ToLowerAscii(std::string_view s) {
  std::string out(s);
  for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return out;
}

int HexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

std::string UrlDecode(std::string_view encoded) {
  std::string out;
  out.reserve(encoded.size());
  for (size_t i = 0; i < encoded.size(); ++i) {
    if (encoded[i] == '%' && i + 2 < encoded.size()) {
      const int hi = HexVal(encoded[i + 1]);
      const int lo = HexVal(encoded[i + 2]);
      if (hi >= 0 && lo >= 0) {
        out.push_back(static_cast<char>((hi << 4) | lo));
        i += 2;
        continue;
      }
    }
    out.push_back(encoded[i]);
  }
  return out;
}

std::string ReplaceAll(std::string s, std::string_view from, std::string_view to) {
  if (from.empty()) return s;
  size_t pos = 0;
  while ((pos = s.find(from, pos)) != std::string::npos) {
    s.replace(pos, from.size(), to);
    pos += to.size();
  }
  return s;
}

bool IsSafeRelativePath(std::string_view rel) {
  return !rel.empty() && rel.front() != '/' && rel.find("..") == std::string_view::npos &&
         rel.find('\\') == std::string_view::npos && rel.find(':') == std::string_view::npos;
}

fs::path ResolveCaseInsensitivePath(const fs::path& baseDir, const fs::path& relPath) {
  if (baseDir.empty() || relPath.empty()) return {};
  std::error_code ec;
  const fs::path exact = (baseDir / relPath).lexically_normal();
  if (fs::is_regular_file(exact, ec) && !ec) return exact;

  fs::path cur = baseDir;
  for (const auto& part : relPath) {
    const std::string seg = part.string();
    if (seg.empty() || seg == ".") continue;
    if (seg == "..") return {};
    const fs::path direct = cur / seg;
    ec.clear();
    if (fs::exists(direct, ec) && !ec) {
      cur = direct;
      continue;
    }
    const std::string targetLower = ToLowerAscii(seg);
    bool matched = false;
    ec.clear();
    for (const auto& entry : fs::directory_iterator(cur, ec)) {
      if (ec) break;
      if (ToLowerAscii(entry.path().filename().string()) == targetLower) {
        cur = entry.path();
        matched = true;
        break;
      }
    }
    if (!matched) return {};
  }

  ec.clear();
  return (fs::is_regular_file(cur, ec) && !ec) ? cur : fs::path{};
}

const char* MimeForPath(const fs::path& p) {
  static const std::unordered_map<std::string, const char*> kMime = {
      {".html", "text/html; charset=utf-8"},
      {".htm", "text/html; charset=utf-8"},
      {".js", "application/javascript; charset=utf-8"},
      {".mjs", "application/javascript; charset=utf-8"},
      {".css", "text/css; charset=utf-8"},
      {".json", "application/json; charset=utf-8"},
      {".png", "image/png"},
      {".jpg", "image/jpeg"},
      {".jpeg", "image/jpeg"},
      {".webp", "image/webp"},
      {".gif", "image/gif"},
      {".svg", "image/svg+xml"},
      {".ico", "image/x-icon"},
      {".wasm", "application/wasm"},
      {".ogg", "audio/ogg"},
      {".mp3", "audio/mpeg"},
      {".wav", "audio/wav"},
      {".mp4", "video/mp4"},
      {".webm", "video/webm"},
      {".woff2", "font/woff2"},
      {".woff", "font/woff"},
      {".ttf", "font/ttf"},
      {".atlas", "text/plain; charset=utf-8"},
      {".txt", "text/plain; charset=utf-8"},
      {".skel", "application/octet-stream"},
  };
  const std::string ext = ToLowerAscii(p.extension().string());
  const auto it = kMime.find(ext);
  return it != kMime.end() ? it->second : "application/octet-stream";
}

bool IsEngineAsset(std::string_view rel) {
  const std::string lower = ToLowerAscii(rel);
  return lower == "index.html" || lower.starts_with("assets/") ||
         lower.starts_with("css/") || lower.starts_with("js/");
}

void FinishWithBytes(WebKitURISchemeRequest* request,
                     const void* data,
                     size_t len,
                     const char* contentType,
                     guint statusCode,
                     const char* reason,
                     const char* cacheControl,
                     const char* contentRange = nullptr) {
  void* copy = len > 0 ? g_memdup2(data, len) : g_strdup("");
  GInputStream* stream = g_memory_input_stream_new_from_data(copy, static_cast<gssize>(len), g_free);
  WebKitURISchemeResponse* resp = webkit_uri_scheme_response_new(stream, static_cast<gint64>(len));
  g_object_unref(stream);

  webkit_uri_scheme_response_set_status(resp, statusCode, reason);
  webkit_uri_scheme_response_set_content_type(resp, contentType);
  SoupMessageHeaders* headers = soup_message_headers_new(SOUP_MESSAGE_HEADERS_RESPONSE);
  soup_message_headers_append(headers, "Access-Control-Allow-Origin", "*");
  soup_message_headers_append(headers, "Accept-Ranges", "bytes");
  soup_message_headers_append(headers, "Content-Length", std::to_string(len).c_str());
  soup_message_headers_append(headers, "Cache-Control", cacheControl);
  if (contentRange && *contentRange) {
    soup_message_headers_append(headers, "Content-Range", contentRange);
  }
  webkit_uri_scheme_response_set_http_headers(resp, headers);

  webkit_uri_scheme_request_finish_with_response(request, resp);
  g_object_unref(resp);
}

void FinishStatus(WebKitURISchemeRequest* request, guint code, const char* reason) {
  FinishWithBytes(request, reason, std::strlen(reason), "text/plain; charset=utf-8",
                  code, reason, "no-store");
}

void FinishFile(WebKitURISchemeRequest* request, const fs::path& filePath, const char* cacheControl) {
  if (filePath.empty()) {
    FinishStatus(request, 404, "Not Found");
    return;
  }
  std::ifstream f(filePath, std::ios::binary | std::ios::ate);
  if (!f) {
    FinishStatus(request, 404, "Not Found");
    return;
  }
  const std::streamsize sz = f.tellg();
  if (sz < 0) {
    FinishStatus(request, 404, "Not Found");
    return;
  }
  const size_t totalSize = static_cast<size_t>(sz);
  SoupMessageHeaders* reqHeaders = webkit_uri_scheme_request_get_http_headers(request);
  const char* rangeHdr = reqHeaders ? soup_message_headers_get_one(reqHeaders, "Range") : nullptr;
  if (rangeHdr && totalSize > 0 && std::string_view(rangeHdr).starts_with("bytes=")) {
    std::string_view spec(rangeHdr + 6);
    const size_t comma = spec.find(',');
    if (comma != std::string_view::npos) spec = spec.substr(0, comma);
    const size_t dash = spec.find('-');
    if (dash != std::string_view::npos) {
      size_t start = 0;
      size_t end = totalSize - 1;
      bool valid = true;
      try {
        const std::string left(spec.substr(0, dash));
        const std::string right(spec.substr(dash + 1));
        if (!left.empty()) {
          start = static_cast<size_t>(std::stoull(left));
          if (!right.empty()) end = static_cast<size_t>(std::stoull(right));
        } else if (!right.empty()) {
          const size_t suffix = static_cast<size_t>(std::stoull(right));
          start = (suffix < totalSize) ? (totalSize - suffix) : 0;
        } else {
          valid = false;
        }
      } catch (...) {
        valid = false;
      }
      if (valid && start < totalSize) {
        if (end >= totalSize) end = totalSize - 1;
        if (start <= end) {
          const size_t sliceLen = end - start + 1;
          std::string slice(sliceLen, '\0');
          f.seekg(static_cast<std::streamoff>(start), std::ios::beg);
          if (!f.read(slice.data(), static_cast<std::streamsize>(sliceLen))) {
            FinishStatus(request, 500, "Internal Server Error");
            return;
          }
          const std::string cr = "bytes " + std::to_string(start) + "-" + std::to_string(end) +
                                 "/" + std::to_string(totalSize);
          FinishWithBytes(request, slice.data(), slice.size(), MimeForPath(filePath),
                          206, "Partial Content", cacheControl, cr.c_str());
          return;
        }
      }
    }
  }
  f.seekg(0, std::ios::beg);
  std::string data(totalSize, '\0');
  if (sz > 0 && !f.read(data.data(), sz)) {
    FinishStatus(request, 500, "Internal Server Error");
    return;
  }
  FinishWithBytes(request, data.data(), data.size(), MimeForPath(filePath), 200, "OK", cacheControl);
}

struct LinuxFilePickCtx {
  std::function<void(const std::string&)> onPicked;
};

void OnFolderPicked(GObject* source, GAsyncResult* res, gpointer userData) {
  std::unique_ptr<LinuxFilePickCtx> ctx(static_cast<LinuxFilePickCtx*>(userData));
  GFile* file = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(source), res, nullptr);
  std::string chosen;
  if (file) {
    if (char* p = g_file_get_path(file)) {
      chosen = p;
      g_free(p);
    }
    g_object_unref(file);
  }
  g_object_unref(source);
  if (ctx && ctx->onPicked) ctx->onPicked(chosen);
}

void OnFilePicked(GObject* source, GAsyncResult* res, gpointer userData) {
  std::unique_ptr<LinuxFilePickCtx> ctx(static_cast<LinuxFilePickCtx*>(userData));
  GFile* file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(source), res, nullptr);
  std::string chosen;
  if (file) {
    if (char* p = g_file_get_path(file)) {
      chosen = p;
      g_free(p);
    }
    g_object_unref(file);
  }
  g_object_unref(source);
  if (ctx && ctx->onPicked) ctx->onPicked(chosen);
}

void PickFolderGtk(GtkWindow* parent, const char* title, std::function<void(const std::string&)> onPicked) {
  GtkFileDialog* dlg = gtk_file_dialog_new();
  gtk_file_dialog_set_title(dlg, title);
  gtk_file_dialog_set_modal(dlg, TRUE);
  auto* ctx = new LinuxFilePickCtx{std::move(onPicked)};
  gtk_file_dialog_select_folder(dlg, parent, nullptr, &OnFolderPicked, ctx);
}

void PickFileGtk(GtkWindow* parent, const char* title, std::function<void(const std::string&)> onPicked) {
  GtkFileDialog* dlg = gtk_file_dialog_new();
  gtk_file_dialog_set_title(dlg, title);
  gtk_file_dialog_set_modal(dlg, TRUE);
  auto* ctx = new LinuxFilePickCtx{std::move(onPicked)};
  gtk_file_dialog_open(dlg, parent, nullptr, &OnFilePicked, ctx);
}

}  // namespace

LinuxStudioApp::~LinuxStudioApp() {
  StopStudioViewport();
  if (m_policyTimerId != 0) {
    g_source_remove(m_policyTimerId);
    m_policyTimerId = 0;
  }
  m_wallpaperHost.Stop();
}

int LinuxStudioApp::Run(int argc, char** argv) {
  m_config = LoadConfig();
  ResolveLinuxDefaults();

#if GLIB_CHECK_VERSION(2, 74, 0)
  constexpr GApplicationFlags kAppFlags = G_APPLICATION_DEFAULT_FLAGS;
#else
  constexpr GApplicationFlags kAppFlags = G_APPLICATION_FLAGS_NONE;
#endif
  m_app = gtk_application_new("com.ba.l2d.studio", kAppFlags);
  g_signal_connect(m_app, "activate", G_CALLBACK(&LinuxStudioApp::OnActivate), this);

  const int status = g_application_run(G_APPLICATION(m_app), argc, argv);
  if (m_policyTimerId != 0) {
    g_source_remove(m_policyTimerId);
    m_policyTimerId = 0;
  }
  m_wallpaperHost.Stop();
  g_object_unref(m_app);
  m_app = nullptr;
  return status;
}

void LinuxStudioApp::ResolveLinuxDefaults() {
  const std::wstring exeDirW = GetExecutableDir();
  if (!exeDirW.empty()) {
    const fs::path exeDir(WideToUtf8(exeDirW));
    const fs::path studioRoot = (exeDir / "..").lexically_normal();
    std::error_code ec;
    if (m_config.engineDistDir.empty() && fs::is_directory(studioRoot / "engine" / "dist-studio", ec)) {
      m_config.engineDistDir = Utf8ToWide((studioRoot / "engine" / "dist-studio").string());
    }
    ec.clear();
    if (m_config.engineProdDir.empty() && fs::is_directory(studioRoot / "engine" / "dist", ec)) {
      m_config.engineProdDir = Utf8ToWide((studioRoot / "engine" / "dist").string());
    }
    ec.clear();
    if (m_config.engineHybridDir.empty() && fs::is_directory(studioRoot / "engine" / "dist-hybrid", ec)) {
      m_config.engineHybridDir = Utf8ToWide((studioRoot / "engine" / "dist-hybrid").string());
    }
    ec.clear();
    if (m_config.templateDir.empty() && fs::is_directory(studioRoot / "engine" / "templates", ec)) {
      m_config.templateDir = Utf8ToWide((studioRoot / "engine" / "templates").string());
    }
    ec.clear();
    if (m_config.shittimAssetsDir.empty() && fs::is_directory(studioRoot / "assets" / "shittim", ec)) {
      m_config.shittimAssetsDir = Utf8ToWide((studioRoot / "assets" / "shittim").string());
    }
  }
}

void LinuxStudioApp::OnActivate(GtkApplication* app, gpointer userData) {
  auto* self = static_cast<LinuxStudioApp*>(userData);
  if (self->m_window) {
    gtk_window_present(self->m_window);
    return;
  }
  self->BuildWindow(app);
}

void LinuxStudioApp::OnWindowDestroy(GtkWidget* /*widget*/, gpointer userData) {
  auto* self = static_cast<LinuxStudioApp*>(userData);
  self->StopStudioViewport();
  if (self->m_policyTimerId != 0) {
    g_source_remove(self->m_policyTimerId);
    self->m_policyTimerId = 0;
  }
  self->m_wallpaperHost.Stop();
  self->m_webView = nullptr;
  self->m_window = nullptr;
}

void LinuxStudioApp::BuildWindow(GtkApplication* app) {
  GtkWidget* win = gtk_application_window_new(app);
  m_window = GTK_WINDOW(win);
  gtk_window_set_title(m_window, "Shittim Chest Studio");
  gtk_window_set_default_size(m_window, 1440, 860);
  gtk_widget_set_size_request(win, 1040, 640);
  g_signal_connect(win, "destroy", G_CALLBACK(&LinuxStudioApp::OnWindowDestroy), this);

  ConfigureWebView();
  gtk_window_set_child(m_window, GTK_WIDGET(m_webView));

  RefreshLibrary();
  SelectInitialCharacter();
  SyncPlaybackPolicyToHost();

  m_policyTimerId = g_timeout_add(1000, &LinuxStudioApp::OnPolicyTimer, this);

  gtk_window_present(m_window);
  if (m_config.startFullscreen) {
    ApplyFullscreen(true);
  }
  webkit_web_view_load_uri(m_webView, kLibraryUrl);
}

void LinuxStudioApp::ConfigureWebView() {
  if (!m_schemeRegistered) {
    WebKitWebContext* ctx = webkit_web_context_get_default();
    webkit_web_context_register_uri_scheme(ctx, kSchemeName, &LinuxStudioApp::OnUriSchemeRequest, this, nullptr);
    WebKitSecurityManager* sec = webkit_web_context_get_security_manager(ctx);
    webkit_security_manager_register_uri_scheme_as_secure(sec, kSchemeName);
    webkit_security_manager_register_uri_scheme_as_cors_enabled(sec, kSchemeName);
    m_schemeRegistered = true;
  }

  m_webView = WEBKIT_WEB_VIEW(webkit_web_view_new());
  WebKitSettings* settings = webkit_web_view_get_settings(m_webView);
  webkit_settings_set_media_playback_requires_user_gesture(settings, FALSE);
  webkit_settings_set_enable_webaudio(settings, TRUE);
  webkit_settings_set_enable_webgl(settings, TRUE);
  WebKitUserContentManager* ucm = webkit_web_view_get_user_content_manager(m_webView);

  g_signal_connect(ucm, "script-message-received::baStudio",
                   G_CALLBACK(&LinuxStudioApp::OnScriptMessage), this);
  webkit_user_content_manager_register_script_message_handler(ucm, "baStudio", nullptr);

  WebKitUserScript* shim = webkit_user_script_new(
      kBridgeAndStudioShimScript,
      WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
      WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
      nullptr,
      nullptr);
  webkit_user_content_manager_add_script(ucm, shim);
  webkit_user_script_unref(shim);
}

void LinuxStudioApp::OnUriSchemeRequest(WebKitURISchemeRequest* request, gpointer userData) {
  static_cast<LinuxStudioApp*>(userData)->HandleUriSchemeRequest(request);
}

void LinuxStudioApp::HandleUriSchemeRequest(WebKitURISchemeRequest* request) {
  const char* rawUri = webkit_uri_scheme_request_get_uri(request);
  if (!rawUri) {
    FinishStatus(request, 400, "Bad Request");
    return;
  }

  std::string_view uri(rawUri);
  std::string_view tail;
  if (uri.starts_with(kSchemeOrigin)) {
    tail = uri.substr(std::strlen(kSchemeOrigin));
  } else {
    const std::string prefix = std::string(kSchemeName) + "://";
    if (!uri.starts_with(prefix)) {
      FinishStatus(request, 404, "Not Found");
      return;
    }
    tail = uri.substr(prefix.size());
    const size_t slash = tail.find('/');
    tail = (slash == std::string_view::npos) ? std::string_view{} : tail.substr(slash + 1);
  }

  const size_t cut = tail.find_first_of("?#");
  if (cut != std::string_view::npos) tail = tail.substr(0, cut);

  std::string rel = UrlDecode(tail);
  if (rel.empty() || rel == "/") rel = "index.html";
  if (!rel.empty() && rel.front() == '/') rel.erase(0, 1);

  if (!IsSafeRelativePath(rel)) {
    FinishStatus(request, 400, "Bad Request");
    return;
  }

  // Serve StudioUiHtml.h unmodified on disk; rewrite origin in-memory to ba-studio://
  if (rel == "__ui/index.html") {
    const std::string html = ReplaceAll(GetStudioUiHtml(), kWinOrigin, kSchemeOrigin);
    FinishWithBytes(request, html.data(), html.size(), "text/html; charset=utf-8", 200, "OK", "no-store");
    return;
  }

  if (rel.starts_with("__ui/devtools/")) {
    std::string subPath = rel.substr(14);
    if (subPath.empty()) subPath = "hybrid.html";
    if (!IsSafeRelativePath(subPath)) {
      FinishStatus(request, 400, "Bad Request");
      return;
    }
    const std::wstring dirW = m_config.engineHybridDir.empty()
                                  ? ResolveDefaultEnginePaths().engineHybridDir
                                  : m_config.engineHybridDir;
    const fs::path resolved = dirW.empty() ? fs::path{} : ResolveCaseInsensitivePath(fs::path(WideToUtf8(dirW)), subPath);
    FinishFile(request, resolved, "no-store");
    return;
  }

  if (rel.starts_with("__ui/shittim/")) {
    const std::string subPath = rel.substr(13);
    if (!IsSafeRelativePath(subPath)) {
      FinishStatus(request, 400, "Bad Request");
      return;
    }
    const std::wstring dirW = m_config.shittimAssetsDir.empty()
                                  ? ResolveDefaultEnginePaths().shittimAssetsDir
                                  : m_config.shittimAssetsDir;
    const fs::path resolved = dirW.empty() ? fs::path{} : ResolveCaseInsensitivePath(fs::path(WideToUtf8(dirW)), subPath);
    FinishFile(request, resolved, "private, max-age=3600");
    return;
  }

  if (rel == "__ui/js/spine-webgl-4.2.js") {
    const std::wstring dirW = m_config.engineProdDir.empty()
                                  ? ResolveDefaultEnginePaths().engineProdDir
                                  : m_config.engineProdDir;
    const fs::path resolved = dirW.empty() ? fs::path{} : ResolveCaseInsensitivePath(fs::path(WideToUtf8(dirW)), "js/spine-webgl-4.2.js");
    FinishFile(request, resolved, "private, max-age=3600");
    return;
  }

  if (rel.starts_with("__thumb/")) {
    int idx = -1;
    try {
      idx = std::stoi(rel.substr(8));
    } catch (...) {
      FinishStatus(request, 400, "Bad Request");
      return;
    }
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      FinishStatus(request, 404, "Not Found");
      return;
    }
    FinishFile(request, FindCharacterPreviewFile(m_allChars[idx]), "private, max-age=300");
    return;
  }

  const fs::path baseDir = IsEngineAsset(rel) ? fs::path(WideToUtf8(m_config.engineDistDir)) : m_activeCharDir;
  if (baseDir.empty()) {
    FinishStatus(request, 404, "Not Found");
    return;
  }
  FinishFile(request, ResolveCaseInsensitivePath(baseDir, rel), "no-store");
}

void LinuxStudioApp::OnScriptMessage(WebKitUserContentManager* /*manager*/,
                                     JSCValue* value,
                                     gpointer userData) {
  if (!value) return;
  gchar* raw = jsc_value_is_string(value) ? jsc_value_to_string(value) : jsc_value_to_json(value, 0);
  if (!raw) return;
  const std::string utf8(raw);
  g_free(raw);

  const json msg = json::parse(utf8, nullptr, false);
  if (msg.is_object()) {
    static_cast<LinuxStudioApp*>(userData)->HandleWebMessage(msg);
  }
}

gboolean LinuxStudioApp::OnPolicyTimer(gpointer userData) {
  auto* self = static_cast<LinuxStudioApp*>(userData);
  self->m_wallpaperHost.EvaluatePlaybackPolicy(false, false);
  return G_SOURCE_CONTINUE;
}

void LinuxStudioApp::PostJson(const json& msg) {
  if (!m_webView) return;
  EvalJs("window.__baStudioDispatch && window.__baStudioDispatch(" + msg.dump() + ");");
}

void LinuxStudioApp::EvalJs(const std::string& js) {
  if (!m_webView) return;
  webkit_web_view_evaluate_javascript(
      m_webView, js.c_str(), static_cast<gssize>(js.size()),
      nullptr, nullptr, nullptr, nullptr, nullptr);
}

void LinuxStudioApp::SendToast(const std::string& message, const std::string& kind) {
  PostJson({{"type", "toast"}, {"message", message}, {"kind", kind}});
}

void LinuxStudioApp::SyncPlaybackPolicyToHost() {
  WallpaperPlaybackPolicy pol;
  pol.otherFocused = m_config.playbackOtherFocused;
  pol.otherMaximized = m_config.playbackOtherMaximized;
  pol.otherFullscreen = m_config.playbackOtherFullscreen;
  pol.otherPlayingAudio = m_config.playbackOtherPlayingAudio;
  pol.displayAsleep = m_config.playbackDisplayAsleep;
  pol.onBattery = m_config.playbackOnBattery;
  m_wallpaperHost.SetPlaybackPolicy(pol);
  m_wallpaperHost.EvaluatePlaybackPolicy(false, false);
}

fs::path LinuxStudioApp::FindCharacterPreviewFile(const CharacterEntry& ch) const {
  const fs::path dir(WideToUtf8(ch.fullPath));
  if (!ch.preview.empty()) {
    const fs::path p = ResolveCaseInsensitivePath(dir, WideToUtf8(ch.preview));
    if (!p.empty()) return p;
  }
  for (const char* name : {"preview.jpg", "preview.png", "preview.webp", "preview.gif"}) {
    const fs::path p = ResolveCaseInsensitivePath(dir, name);
    if (!p.empty()) return p;
  }
  return {};
}

void LinuxStudioApp::RefreshLibrary() {
  std::vector<std::wstring> roots;
  if (!m_config.weMyProjectsDir.empty()) roots.push_back(m_config.weMyProjectsDir);
  if (!m_config.weWorkshopDir.empty()) roots.push_back(m_config.weWorkshopDir);
  for (const auto& extra : m_config.extraFolders) roots.push_back(extra);

  const std::wstring prevPath = ToLowerWide(Utf8ToWide(m_activeCharDir.string()));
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
    m_activeCharDir = fs::path(WideToUtf8(m_allChars[0].fullPath));
  } else if (m_allChars.empty()) {
    m_activeCharDir.clear();
  }
  PushLibraryData();
  if (m_selectedIndex >= 0) {
    PushCharProperties(m_selectedIndex);
  } else if (m_webView && m_viewMode == ViewMode::Library) {
    PostJson({{"type", "charProperties"}, {"index", -1}, {"props", json::array()}});
  }
}

void LinuxStudioApp::SelectInitialCharacter() {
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

void LinuxStudioApp::SelectCharacter(int charIdx) {
  if (charIdx < 0 || charIdx >= static_cast<int>(m_allChars.size())) return;
  const auto& ch = m_allChars[charIdx];
  m_selectedIndex = charIdx;
  m_activeCharDir = fs::path(WideToUtf8(ch.fullPath));

  m_config.lastCharacterDir = ch.fullPath;
  SaveConfig(m_config);

  if (m_window) {
    const std::string title = "Shittim Chest Studio — " + WideToUtf8(ch.title);
    gtk_window_set_title(m_window, title.c_str());
  }

  if (m_viewMode == ViewMode::Library) {
    PushCharProperties(charIdx);
  } else {
    UpdateStudioOverlayState();
  }
}

void LinuxStudioApp::SelectCharacterByPath(const std::wstring& fullPath) {
  const std::wstring target = ToLowerWide(fullPath);
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    if (ToLowerWide(m_allChars[i].fullPath) == target) {
      SelectCharacter(i);
      PushLibraryData();
      return;
    }
  }
}

bool LinuxStudioApp::IsStudioViewportAlive() const {
  if (m_viewport.pid <= 0) return false;
  int st = 0;
  const pid_t r = ::waitpid(m_viewport.pid, &st, WNOHANG);
  if (r == 0) return true;
  if (r == m_viewport.pid || (r < 0 && errno == ECHILD)) {
    m_viewport.pid = -1;
    return false;
  }
  return true;
}

bool LinuxStudioApp::StartStudioViewport(const fs::path& charDir) {
  if (charDir.empty()) return false;
  const fs::path tplDir =
      m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  const auto savedProps = LoadProjectProperties(charDir, tplDir);
  const json propsPayload = BuildWePropertiesPayload(savedProps);

  if (IsStudioViewportAlive()) {
    json reply;
    if (SendViewportIpc({{"cmd", "dev.loadChar"}, {"charDir", charDir.string()}}, reply, 1200, 2500) &&
        reply.value("ok", false)) {
      json propsReply;
      SendViewportIpc({{"cmd", "setProps"}, {"props", propsPayload}}, propsReply, 500, 800);
      return true;
    }
  }
  StopStudioViewport();

  const fs::path playerExe = LinuxWallpaperHost::ResolveLinuxPlayerExe();
  std::error_code ec;
  if (playerExe.empty() || !fs::is_regular_file(playerExe, ec)) return false;

  const char* runtimeDir = std::getenv("XDG_RUNTIME_DIR");
  const std::string baseDir = (runtimeDir && *runtimeDir) ? std::string(runtimeDir) : std::string("/tmp");
  const std::string sockPath = baseDir + "/ba_l2d_studio_vp_" + std::to_string(::getpid()) + "_" +
                               std::to_string(++m_viewport.seq) + ".sock";
  ::unlink(sockPath.c_str());

  std::vector<std::string> args = {
      playerExe.string(),
      "--studio-viewport",
      "--fps", "60",
      "--char", charDir.string(),
      "--ipc", sockPath,
  };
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
    args.push_back("--scale");
    args.push_back(std::to_string(propVal));
  }
  if (readPropNum({"l2d_offset_x", "char_offset_x", "offset_x"}, propVal)) {
    args.push_back("--offset-x");
    args.push_back(std::to_string(propVal));
  }
  if (readPropNum({"l2d_offset_y", "char_offset_y", "offset_y"}, propVal)) {
    args.push_back("--offset-y");
    args.push_back(std::to_string(propVal));
  }
  if (UseDiscreteGpuForStudio(m_config.gpuPreference)) {
    args.push_back("--gpu");
    args.push_back("dgpu");
  }

  std::vector<char*> argv;
  argv.reserve(args.size() + 1);
  for (auto& a : args) argv.push_back(a.data());
  argv.push_back(nullptr);

  const pid_t pid = ::fork();
  if (pid < 0) return false;
  if (pid == 0) {
    ::execv(playerExe.c_str(), argv.data());
    ::_exit(127);
  }

  std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
  m_viewport.pid = pid;
  m_viewport.sockFd = -1;
  m_viewport.socketPath = sockPath;
  return true;
}

void LinuxStudioApp::StopStudioViewport() {
  std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
  if (m_viewport.sockFd >= 0) {
    const char quitLine[] = "{\"cmd\":\"quit\"}\n";
    (void)::send(m_viewport.sockFd, quitLine, sizeof(quitLine) - 1, MSG_NOSIGNAL);
    ::close(m_viewport.sockFd);
    m_viewport.sockFd = -1;
  }
  if (m_viewport.pid > 0) {
    ::kill(m_viewport.pid, SIGTERM);
    bool exited = false;
    for (int i = 0; i < 35; ++i) {
      int st = 0;
      const pid_t r = ::waitpid(m_viewport.pid, &st, WNOHANG);
      if (r == m_viewport.pid || (r < 0 && errno == ECHILD)) {
        exited = true;
        break;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!exited) {
      ::kill(m_viewport.pid, SIGKILL);
      int st = 0;
      ::waitpid(m_viewport.pid, &st, 0);
    }
    m_viewport.pid = -1;
  }
  if (!m_viewport.socketPath.empty()) {
    ::unlink(m_viewport.socketPath.c_str());
    m_viewport.socketPath.clear();
  }
}

bool LinuxStudioApp::SendViewportIpc(const json& cmd, json& outReply,
                                     int connectTimeoutMs, int readTimeoutMs) {
  std::lock_guard<std::mutex> lock(m_viewport.ioMutex);
  if (!IsStudioViewportAlive()) {
    if (m_viewport.sockFd >= 0) {
      ::close(m_viewport.sockFd);
      m_viewport.sockFd = -1;
    }
    outReply = {{"ok", false}, {"error", "viewport not running"}};
    return false;
  }

  if (m_viewport.sockFd < 0) {
    sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    if (m_viewport.socketPath.size() >= sizeof(addr.sun_path)) {
      outReply = {{"ok", false}, {"error", "socket path too long"}};
      return false;
    }
    std::strncpy(addr.sun_path, m_viewport.socketPath.c_str(), sizeof(addr.sun_path) - 1);

    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(connectTimeoutMs);
    while (true) {
      const int fd = ::socket(AF_UNIX, SOCK_STREAM, 0);
      if (fd < 0) {
        outReply = {{"ok", false}, {"error", "socket failed"}};
        return false;
      }
      if (::connect(fd, reinterpret_cast<const sockaddr*>(&addr), sizeof(addr)) == 0) {
        m_viewport.sockFd = fd;
        break;
      }
      ::close(fd);
      if (std::chrono::steady_clock::now() >= deadline) {
        outReply = {{"ok", false}, {"starting", true}, {"error", "connecting"}};
        return false;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
  }

  // Drain stale unread bytes before sending
  char discard[1024];
  while (::recv(m_viewport.sockFd, discard, sizeof(discard), MSG_DONTWAIT) > 0) {}

  std::string line = cmd.dump();
  line.push_back('\n');
  size_t sent = 0;
  while (sent < line.size()) {
    const ssize_t n = ::send(m_viewport.sockFd, line.data() + sent, line.size() - sent, MSG_NOSIGNAL);
    if (n <= 0) {
      if (n < 0 && errno == EINTR) continue;
      ::close(m_viewport.sockFd);
      m_viewport.sockFd = -1;
      outReply = {{"ok", false}, {"error", "socket send failed"}};
      return false;
    }
    sent += static_cast<size_t>(n);
  }

  std::string buf;
  buf.reserve(4096);
  char chunk[4096];
  const auto readDeadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(readTimeoutMs);
  while (true) {
    const auto now = std::chrono::steady_clock::now();
    if (now >= readDeadline) {
      outReply = {{"ok", false}, {"error", "ipc timeout"}};
      return false;
    }
    const int remMs = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(readDeadline - now).count());
    pollfd pfd{m_viewport.sockFd, POLLIN, 0};
    const int pr = ::poll(&pfd, 1, std::max(1, remMs));
    if (pr == 0) {
      outReply = {{"ok", false}, {"error", "ipc timeout"}};
      return false;
    }
    if (pr < 0) {
      if (errno == EINTR) continue;
      ::close(m_viewport.sockFd);
      m_viewport.sockFd = -1;
      outReply = {{"ok", false}, {"error", "poll error"}};
      return false;
    }
    const ssize_t n = ::recv(m_viewport.sockFd, chunk, sizeof(chunk), 0);
    if (n <= 0) {
      if (n < 0 && errno == EINTR) continue;
      ::close(m_viewport.sockFd);
      m_viewport.sockFd = -1;
      outReply = {{"ok", false}, {"error", "socket closed"}};
      return false;
    }
    buf.append(chunk, static_cast<size_t>(n));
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
  }
}

json LinuxStudioApp::HandleDevReadJson(const std::string& relPath) const {
  std::error_code ec;
  if (m_activeCharDir.empty() || !fs::is_directory(m_activeCharDir, ec)) {
    return {{"ok", false}, {"path", relPath}, {"error", "No active character"}};
  }
  if (!IsAllowedDevJsonPath(relPath)) {
    return {{"ok", false}, {"path", relPath}, {"error", "Disallowed path: " + relPath}};
  }
  const fs::path target = (m_activeCharDir / fs::path(relPath)).lexically_normal();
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

void LinuxStudioApp::SwitchToLibrary() {
  StopStudioViewport();
  m_viewMode = ViewMode::Library;
  if (m_webView) webkit_web_view_load_uri(m_webView, kLibraryUrl);
}

void LinuxStudioApp::SwitchToStudio(int charIdx) {
  if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
    SelectCharacter(charIdx);
  }
  if (m_activeCharDir.empty()) {
    SendToast("Select a character first.", "error");
    return;
  }
  if (StartStudioViewport(m_activeCharDir)) {
    const bool alreadyStudio = (m_viewMode == ViewMode::Studio);
    m_viewMode = ViewMode::Studio;
    if (m_webView) {
      if (!alreadyStudio) {
        webkit_web_view_load_uri(m_webView, kDevToolsUrl);
      } else {
        UpdateStudioOverlayState();
      }
    }
    return;
  }
  m_viewMode = ViewMode::Studio;
  if (m_webView) webkit_web_view_load_uri(m_webView, kEntryUrl);
}

void LinuxStudioApp::PushLibraryData() {
  if (!m_webView || m_viewMode != ViewMode::Library) return;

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
  PostJson({
      {"type", "libraryData"},
      {"platform", "linux"},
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
      {"chars", std::move(arr)},
  });
}

void LinuxStudioApp::PushWallpaperState() {
  if (!m_webView) return;

  const bool running = m_wallpaperHost.IsRunning();
  const fs::path wpDir = running ? m_wallpaperHost.GetCharacterDir() : fs::path{};
  std::string wpTitle = wpDir.filename().string();
  if (running) {
    const std::wstring key = ToLowerWide(Utf8ToWide(wpDir.string()));
    for (const auto& ch : m_allChars) {
      if (ToLowerWide(ch.fullPath) == key) {
        wpTitle = WideToUtf8(ch.title);
        break;
      }
    }
  }

  if (m_viewMode == ViewMode::Library) {
    PostJson({
        {"type", "wallpaperState"},
        {"state",
         {
             {"running", running},
             {"paused", running && m_wallpaperHost.IsManualPaused()},
             {"muted", m_config.wallpaperMuted},
             {"fps", m_config.wallpaperFps},
             {"charDir", wpDir.string()},
             {"title", wpTitle},
         }},
    });
  } else {
    UpdateStudioOverlayState();
  }
}

void LinuxStudioApp::PushCharProperties(int charIdx) {
  if (!m_webView || m_viewMode != ViewMode::Library) return;
  if (charIdx < 0 || charIdx >= static_cast<int>(m_allChars.size())) return;

  const fs::path charDir(WideToUtf8(m_allChars[charIdx].fullPath));
  const std::wstring tplW = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
  const auto props = LoadProjectProperties(charDir, fs::path(WideToUtf8(tplW)));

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
  PostJson({{"type", "charProperties"}, {"index", charIdx}, {"props", std::move(arr)}});
}

void LinuxStudioApp::UpdateStudioOverlayState() {
  if (!m_webView || m_viewMode != ViewMode::Studio) return;

  json chars = json::array();
  for (int i = 0; i < static_cast<int>(m_allChars.size()); ++i) {
    chars.push_back({{"index", i}, {"title", WideToUtf8(m_allChars[i].title)}});
  }
  const bool isLive = m_wallpaperHost.IsRunning() && !m_activeCharDir.empty() &&
                      MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(m_activeCharDir);
  PostJson({
      {"type", "studioOverlayState"},
      {"selectedIndex", m_selectedIndex},
      {"isLive", isLive},
      {"theme", m_uiTheme},
      {"chars", std::move(chars)},
  });
}

void LinuxStudioApp::StartWallpaperForIndex(int charIdx, const fs::path& explicitDir) {
  fs::path charDir = explicitDir;
  if (charDir.empty()) {
    if (charIdx >= 0 && charIdx < static_cast<int>(m_allChars.size())) {
      charDir = fs::path(WideToUtf8(m_allChars[charIdx].fullPath));
    } else if (!m_activeCharDir.empty()) {
      charDir = m_activeCharDir;
    } else if (!m_config.lastWallpaperDir.empty()) {
      charDir = fs::path(WideToUtf8(m_config.lastWallpaperDir));
    }
  }

  std::error_code ec;
  if (charDir.empty() || !fs::is_directory(charDir, ec)) {
    SendToast("Select a character first.", "error");
    return;
  }

  const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
  const fs::path prodDir(WideToUtf8(m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir));
  const fs::path tplDir(WideToUtf8(m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir));
  if (!m_wallpaperHost.Start(prodDir, tplDir, charDir, m_config.wallpaperFps,
                             m_config.wallpaperMuted, UseDiscreteGpuForWallpaper(m_config.gpuPreference))) {
    SendToast("Failed to start ba_l2d_linux wallpaper host.", "error");
    return;
  }

  m_config.lastWallpaperDir = Utf8ToWide(charDir.string());
  SaveConfig(m_config);
  PushWallpaperState();
}

void LinuxStudioApp::StopWallpaper() {
  m_wallpaperHost.Stop();
  PushWallpaperState();
}

void LinuxStudioApp::ApplyPropertiesToViews(const fs::path& charDir, const std::string& jsonPayload) {
  const json parsed = json::parse(jsonPayload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) return;
  const std::string safePayload = parsed.dump();
  const std::string key = MakeCharacterKey(charDir);
  if (m_webView && m_viewMode == ViewMode::Studio && !m_activeCharDir.empty() &&
      MakeCharacterKey(m_activeCharDir) == key) {
    EvalJs("window.wallpaperPropertyListener && window.wallpaperPropertyListener.applyUserProperties && "
           "window.wallpaperPropertyListener.applyUserProperties(" + safePayload + ");");
  }
  if (m_wallpaperHost.IsRunning() && MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == key) {
    m_wallpaperHost.applyUserProperties(safePayload);
  }
}

void LinuxStudioApp::ApplyFullscreen(bool enabled) {
  m_isFullscreen = enabled;
  if (m_window) {
    if (enabled) gtk_window_fullscreen(m_window);
    else gtk_window_unfullscreen(m_window);
  }
  PostJson({{"type", "fullscreenState"}, {"isFullscreen", m_isFullscreen}});
}

void LinuxStudioApp::OpenPathInFileManager(const fs::path& target) {
  if (target.empty()) return;
  const std::string p = target.string();
  gchar* argv[] = {const_cast<gchar*>("xdg-open"), const_cast<gchar*>(p.c_str()), nullptr};
  g_spawn_async(nullptr, argv, nullptr, G_SPAWN_SEARCH_PATH, nullptr, nullptr, nullptr, nullptr);
}

void LinuxStudioApp::HandleWebMessage(const json& msg) {
  const std::string type = msg.value("type", "");
  if (type.empty()) return;

  if (type == "devSave" || type == "saveDevConfig") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const SaveResult res = HandleDevSave(m_activeCharDir, msg);
    PostJson({{"type", "devSaveResult"}, {"id", idVal}, {"ok", res.ok}, {"path", res.path}, {"error", res.error}});
    return;
  }

  if (type == "devCmd") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const json payload = (msg.contains("payload") && msg["payload"].is_object()) ? msg["payload"] : json::object();
    const bool isPoll = (payload.value("cmd", "") == "dev.getState");
    json reply;
    SendViewportIpc(payload, reply, isPoll ? 20 : 1500, isPoll ? 150 : 2000);
    PostJson({{"type", "devCmdResult"}, {"id", idVal}, {"reply", std::move(reply)}});
    return;
  }

  if (type == "devResizePanel" || type == "devToggleUi") {
    return;
  }

  if (type == "devReadJson") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    json out = HandleDevReadJson(msg.value("path", ""));
    out["type"] = "devReadJsonResult";
    out["id"] = idVal;
    PostJson(out);
    return;
  }

  if (type == "devSaveJson") {
    const auto idVal = msg.contains("id") ? msg["id"] : json(nullptr);
    const SaveResult res = HandleDevSave(m_activeCharDir, msg);
    if (res.ok && msg.value("reload", false)) {
      json unused;
      SendViewportIpc({{"cmd", "dev.reloadChar"}}, unused, 1200, 2500);
    }
    PostJson({{"type", "devSaveJsonResult"}, {"id", idVal}, {"ok", res.ok}, {"path", res.path}, {"error", res.error}});
    return;
  }

  if (type == "uiReady" || type == "ready") {
    PushLibraryData();
    PushWallpaperState();
    if (m_selectedIndex >= 0) PushCharProperties(m_selectedIndex);
  } else if (type == "studioOverlayReady") {
    UpdateStudioOverlayState();
  } else if (type == "refreshLibrary") {
    RefreshLibrary();
    PushWallpaperState();
  } else if (type == "selectChar" || type == "selectCharacter") {
    if (msg.contains("index") && msg["index"].is_number_integer()) {
      SelectCharacter(msg["index"].get<int>());
    } else if (msg.contains("path") && msg["path"].is_string()) {
      SelectCharacterByPath(Utf8ToWide(msg["path"].get<std::string>()));
    } else if (msg.contains("charDir") && msg["charDir"].is_string()) {
      SelectCharacterByPath(Utf8ToWide(msg["charDir"].get<std::string>()));
    }
  } else if (type == "openStudio" || type == "switchStudioChar") {
    SwitchToStudio(msg.value("index", m_selectedIndex));
  } else if (type == "backToLibrary") {
    SwitchToLibrary();
  } else if (type == "reloadStudio") {
    if (m_viewMode == ViewMode::Studio) {
      if (IsStudioViewportAlive()) {
        json reply;
        SendViewportIpc({{"cmd", "dev.reloadChar"}}, reply, 1000, 2000);
      } else if (!m_activeCharDir.empty()) {
        StartStudioViewport(m_activeCharDir);
      }
    } else if (m_webView) {
      webkit_web_view_reload(m_webView);
    }
  } else if (type == "openFolder") {
    const int idx = msg.value("index", m_selectedIndex);
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      OpenPathInFileManager(fs::path(WideToUtf8(m_allChars[idx].fullPath)));
    } else if (!m_activeCharDir.empty()) {
      OpenPathInFileManager(m_activeCharDir);
    } else if (!m_config.weMyProjectsDir.empty()) {
      OpenPathInFileManager(fs::path(WideToUtf8(m_config.weMyProjectsDir)));
    } else {
      SendToast("No folder configured yet. Set a Projects folder in Settings.", "info");
    }
  } else if (type == "openPath") {
    const std::string p = msg.value("path", "");
    std::error_code ec;
    if (!p.empty() && fs::is_directory(fs::path(p), ec) && !ec) {
      OpenPathInFileManager(fs::path(p));
    }
  } else if (type == "setUiTheme") {
    const std::string th = msg.value("theme", std::string("arona"));
    m_uiTheme = (th == "plana") ? "plana" : "arona";
    if (m_config.uiTheme != m_uiTheme) {
      m_config.uiTheme = m_uiTheme;
      SaveConfig(m_config);
    }
    if (m_viewMode == ViewMode::Studio) {
      PostJson({{"type", "uiTheme"}, {"theme", m_uiTheme}});
    }
  } else if (type == "hideToTray") {
    if (m_window) {
      if (m_wallpaperHost.IsRunning()) {
        gtk_window_minimize(m_window);
      } else {
        gtk_window_close(m_window);
      }
    }
  } else if (type == "baTransitionHoldReady" || type == "baTransitionRevealDone") {
    // Acknowledged on Linux single-WebView host.
  } else if (type == "deleteCharacterConfirm") {
    const int idx = msg.value("index", -1);
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      PostJson({{"type", "modalError"}, {"modal", "delete"}, {"error", "Invalid wallpaper selection."}});
      return;
    }
    const CharacterEntry target = m_allChars[idx];
    const fs::path targetDir(WideToUtf8(target.fullPath));
    if (m_wallpaperHost.IsRunning() &&
        MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(targetDir)) {
      StopWallpaper();
    }
    if (MakeCharacterKey(m_activeCharDir) == MakeCharacterKey(targetDir)) {
      m_activeCharDir.clear();
    }
    GFile* gf = g_file_new_for_path(targetDir.c_str());
    GError* gerr = nullptr;
    const gboolean trashed = g_file_trash(gf, nullptr, &gerr);
    g_object_unref(gf);
    if (!trashed) {
      const std::string errMsg = gerr ? gerr->message : "Failed to move folder to Trash.";
      if (gerr) g_error_free(gerr);
      PostJson({{"type", "modalError"}, {"modal", "delete"}, {"error", errMsg}});
      return;
    }
    RefreshLibrary();
    PostJson({
        {"type", "modalSuccess"},
        {"modal", "delete"},
        {"message", "Moved \"" + WideToUtf8(target.title) + "\" to Trash."},
    });
  } else if (type == "exportActiveWE") {
    m_openExportOnLibraryReady = true;
    SwitchToLibrary();
  } else if (type == "setWallpaper") {
    const std::string dirStr = msg.value("charDir", "");
    StartWallpaperForIndex(msg.value("index", m_selectedIndex), dirStr.empty() ? fs::path{} : fs::path(dirStr));
  } else if (type == "stopWallpaper") {
    StopWallpaper();
  } else if (type == "toggleStudioWallpaper") {
    const bool isLive = m_wallpaperHost.IsRunning() && !m_activeCharDir.empty() &&
                        MakeCharacterKey(m_wallpaperHost.GetCharacterDir()) == MakeCharacterKey(m_activeCharDir);
    if (isLive) StopWallpaper();
    else StartWallpaperForIndex(m_selectedIndex);
  } else if (type == "togglePause" || type == "toggleWallpaperPause") {
    if (m_wallpaperHost.IsRunning()) {
      m_wallpaperHost.SetManualPaused(!m_wallpaperHost.IsManualPaused());
      PushWallpaperState();
    }
  } else if (type == "toggleMute" || type == "toggleWallpaperMute") {
    m_config.wallpaperMuted = !m_config.wallpaperMuted;
    SaveConfig(m_config);
    m_wallpaperHost.SetMuted(m_config.wallpaperMuted);
    PushWallpaperState();
  } else if (type == "setFps" || type == "setWallpaperFps") {
    const int fps = msg.contains("fps") ? msg.value("fps", 30) : msg.value("value", 30);
    m_config.wallpaperFps = fps;
    SaveConfig(m_config);
    m_wallpaperHost.SetFps(fps);
    PushWallpaperState();
  } else if (type == "setProp") {
    const int idx = msg.value("index", m_selectedIndex);
    const std::string key = msg.value("key", "");
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size()) && !key.empty() && msg.contains("value")) {
      const fs::path charDir(WideToUtf8(m_allChars[idx].fullPath));
      const std::string charKey = MakeCharacterKey(charDir);
      json overrides = LoadCharacterPropertyOverrides(charKey);
      overrides[key] = msg["value"];
      SaveCharacterPropertyOverrides(charKey, overrides);

      const std::wstring tplW = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, fs::path(WideToUtf8(tplW)));
      ApplyPropertiesToViews(charDir, BuildWePropertiesPayload(props).dump());
    }
  } else if (type == "applyProperties") {
    const int idx = msg.value("index", m_selectedIndex);
    fs::path charDir = m_activeCharDir;
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      charDir = fs::path(WideToUtf8(m_allChars[idx].fullPath));
    }
    if (msg.contains("props") && msg["props"].is_object()) {
      const std::string payload = msg["props"].dump();
      if (!charDir.empty()) ApplyPropertiesToViews(charDir, payload);
      else m_wallpaperHost.applyUserProperties(payload);
    } else if (msg.contains("payload") && msg["payload"].is_string()) {
      const std::string payload = msg["payload"].get<std::string>();
      if (!charDir.empty()) ApplyPropertiesToViews(charDir, payload);
      else m_wallpaperHost.applyUserProperties(payload);
    }
  } else if (type == "saveProjectProperties") {
    const int idx = msg.value("index", m_selectedIndex);
    fs::path charDir = m_activeCharDir;
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      charDir = fs::path(WideToUtf8(m_allChars[idx].fullPath));
    }
    if (!charDir.empty()) {
      const std::string charKey = MakeCharacterKey(charDir);
      json overrides = LoadCharacterPropertyOverrides(charKey);
      const json* incoming = nullptr;
      if (msg.contains("overrides") && msg["overrides"].is_object()) incoming = &msg["overrides"];
      else if (msg.contains("props") && msg["props"].is_object()) incoming = &msg["props"];
      if (incoming) {
        for (auto it = incoming->begin(); it != incoming->end(); ++it) {
          overrides[it.key()] = it.value();
        }
        SaveCharacterPropertyOverrides(charKey, overrides);
      }
      const std::wstring tplW = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, fs::path(WideToUtf8(tplW)));
      ApplyPropertiesToViews(charDir, BuildWePropertiesPayload(props).dump());
      if (idx >= 0) PushCharProperties(idx);
    }
  } else if (type == "resetProps") {
    const int idx = msg.value("index", m_selectedIndex);
    if (idx >= 0 && idx < static_cast<int>(m_allChars.size())) {
      const fs::path charDir(WideToUtf8(m_allChars[idx].fullPath));
      ResetCharacterPropertyOverrides(MakeCharacterKey(charDir));
      const std::wstring tplW = m_config.templateDir.empty() ? ResolveDefaultEnginePaths().templateDir : m_config.templateDir;
      const auto props = LoadProjectProperties(charDir, fs::path(WideToUtf8(tplW)));
      ApplyPropertiesToViews(charDir, BuildWePropertiesPayload(props).dump());
      PushCharProperties(idx);
    }
  } else if (type == "saveStudioSettings") {
    const std::string nextGpu = msg.value("gpuPreference", m_config.gpuPreference);
    const std::wstring nextProj = Utf8ToWide(msg.value("weMyProjectsDir", ""));
    const std::wstring nextWork = Utf8ToWide(msg.value("weWorkshopDir", ""));
    const bool nextFullscreen = msg.value("startFullscreen", m_config.startFullscreen);
    const bool hasStartup = msg.contains("launchOnStartup") && msg["launchOnStartup"].is_boolean();
    const bool nextStartup = hasStartup ? msg["launchOnStartup"].get<bool>() : IsLaunchOnStartupEnabled();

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

    const bool newWpDgpu = UseDiscreteGpuForWallpaper(m_config.gpuPreference);
    if (m_wallpaperHost.IsRunning() && oldWpDgpu != newWpDgpu) {
      StartWallpaperForIndex(-1, m_wallpaperHost.GetCharacterDir());
    }
    RefreshLibrary();
    SendToast("Shittim Chest settings saved.", "success");
  } else if (type == "setGpuPreference") {
    const std::string next = msg.value("value", "igpu");
    if ((next == "igpu" || next == "dgpu") && next != m_config.gpuPreference) {
      m_config.gpuPreference = next;
      SaveConfig(m_config);
      if (m_wallpaperHost.IsRunning()) {
        StartWallpaperForIndex(-1, m_wallpaperHost.GetCharacterDir());
      }
      PushLibraryData();
    }
  } else if (type == "browseSettingsFolder") {
    const std::string target = msg.value("target", "projects");
    const char* title = (target == "workshop")
                            ? "Select Steam Workshop folder"
                            : "Select Projects folder (myprojects)";
    PickFolderGtk(m_window, title, [this, target](const std::string& picked) {
      if (!picked.empty() && m_webView && m_viewMode == ViewMode::Library) {
        PostJson({{"type", "settingsFolderPicked"}, {"target", target}, {"path", picked}});
      }
    });
  } else if (type == "browseRawFolder") {
    PickFolderGtk(m_window, "Select Raw Extracted Character Folder", [this](const std::string& chosen) {
      if (!m_webView) return;
      const std::string baseName = chosen.empty() ? "" : fs::path(chosen).filename().string();
      PostJson({{"type", "rawFolderPicked"}, {"path", chosen}, {"folderName", baseName}});
    });
  } else if (type == "browseBaadDir") {
    PickFolderGtk(m_window, "Select BAAD Folder", [this](const std::string& chosen) {
      if (!chosen.empty()) {
        m_config.baadDir = Utf8ToWide(chosen);
        SaveConfig(m_config);
      }
      if (m_webView) PostJson({{"type", "toolPathPicked"}, {"target", "baadDir"}, {"path", chosen}});
    });
  } else if (type == "browseBundleFolder") {
    PickFolderGtk(m_window, "Select Local .bundle Folder (optional)", [this](const std::string& chosen) {
      if (!m_webView) return;
      const std::string baseName = chosen.empty() ? "" : fs::path(chosen).filename().string();
      PostJson({{"type", "toolPathPicked"}, {"target", "bundleDir"}, {"path", chosen}, {"folderName", baseName}});
    });
  } else if (type == "browsePreview") {
    PickFileGtk(m_window, "Select Preview Image", [this](const std::string& chosen) {
      if (m_webView) PostJson({{"type", "previewPicked"}, {"path", chosen}});
    });
  } else if (type == "browseAssetStudioCli") {
    PickFileGtk(m_window, "Locate AssetStudio CLI", [this](const std::string& chosen) {
      if (!chosen.empty()) {
        m_config.assetStudioCliPath = Utf8ToWide(chosen);
        SaveConfig(m_config);
      }
      if (m_webView) PostJson({{"type", "toolPathPicked"}, {"target", "assetStudioCli"}, {"path", chosen}});
    });
  } else if (type == "toggleFullscreen") {
    ApplyFullscreen(!m_isFullscreen);
  } else if (type == "updateAllConfirm") {
    const std::wstring prodW = m_config.engineProdDir.empty() ? ResolveDefaultEnginePaths().engineProdDir : m_config.engineProdDir;
    const BatchUpdateResult res = batchUpdateEngines(m_allChars, fs::path(WideToUtf8(prodW)));
    std::string summary = "Updated " + std::to_string(res.updated) + ", skipped " + std::to_string(res.skipped);
    if (!res.errors.empty()) {
      summary += ", errors: " + std::to_string(res.errors.size()) + " (" + res.errors.front() + ")";
    }
    SendToast(summary, res.errors.empty() ? "success" : "error");
  } else if (type == "exportWESubmit") {
    const int idx = msg.value("index", m_selectedIndex);
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    if (idx < 0 || idx >= static_cast<int>(m_allChars.size())) {
      PostJson({{"type", "modalError"}, {"modal", "export"}, {"error", "Select a character first."}});
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      PostJson({{"type", "modalError"}, {"modal", "export"}, {"error", "Invalid folder name."}});
      return;
    }
    if (m_config.weMyProjectsDir.empty()) {
      PostJson({{"type", "modalError"}, {"modal", "export"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    ExportOptions opts;
    opts.sourceCharDir = fs::path(WideToUtf8(m_allChars[idx].fullPath));
    opts.weMyProjectsDir = fs::path(WideToUtf8(m_config.weMyProjectsDir));
    opts.engineProdDir = fs::path(WideToUtf8(m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir));
    opts.templateDir = fs::path(WideToUtf8(m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir));
    opts.targetFolderName = folderName;
    opts.title = msg.value("title", "");
    const std::string prev = msg.value("previewPath", "");
    if (!prev.empty()) opts.optionalPreviewFile = fs::path(prev);
    opts.preserveWorkshopId = msg.value("preserveWorkshopId", true);

    const ExportResult res = exportToWallpaperEngine(opts);
    if (!res.ok) {
      PostJson({{"type", "modalError"}, {"modal", "export"}, {"error", res.error}});
      return;
    }
    RefreshLibrary();
    PostJson({
        {"type", "modalSuccess"},
        {"modal", "export"},
        {"message", "Exported to " + res.targetDir.filename().string()},
        {"actionPath", res.targetDir.string()},
    });
  } else if (type == "importNewSubmit") {
    const fs::path rawDir(msg.value("rawDir", ""));
    const std::wstring folderName = Utf8ToWide(msg.value("folderName", ""));
    std::error_code ec;
    if (rawDir.empty() || !fs::is_directory(rawDir, ec)) {
      PostJson({{"type", "modalError"}, {"modal", "import"}, {"error", "Raw character folder does not exist."}});
      return;
    }
    if (!IsSafeFolderName(folderName)) {
      PostJson({{"type", "modalError"}, {"modal", "import"}, {"error", "Invalid folder name."}});
      return;
    }
    if (m_config.weMyProjectsDir.empty()) {
      PostJson({{"type", "modalError"}, {"modal", "import"}, {"error", "Projects folder is not configured. Set it in Settings first."}});
      return;
    }
    const DefaultEnginePaths defPaths = ResolveDefaultEnginePaths();
    const fs::path weRoot(WideToUtf8(m_config.weMyProjectsDir));
    const fs::path targetDir = (weRoot / WideToUtf8(folderName)).lexically_normal();
    const fs::path engineProd(WideToUtf8(m_config.engineProdDir.empty() ? defPaths.engineProdDir : m_config.engineProdDir));
    const fs::path templateDir(WideToUtf8(m_config.templateDir.empty() ? defPaths.templateDir : m_config.templateDir));

    const ImportResult res = importNewCharacter(rawDir, targetDir, msg.value("title", ""), engineProd, templateDir,
                                                LinuxWallpaperHost::ResolveLinuxPlayerExe());
    if (!res.ok) {
      PostJson({{"type", "modalError"}, {"modal", "import"}, {"error", res.error}});
      return;
    }
    RefreshLibrary();
    SelectCharacterByPath(Utf8ToWide(res.targetDir.string()));
    PostJson({
        {"type", "modalSuccess"},
        {"modal", "import"},
        {"message", "Imported " + res.targetDir.filename().string()},
        {"actionPath", res.targetDir.string()},
    });
  }
}

#endif  // !_WIN32
