#include "PropertiesDialog.h"
#include "LibraryScanner.h"
#include "ProjectProperties.h"

#include <dwmapi.h>
#include <shlobj.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {

constexpr int kDlgWidth = 420;
constexpr int kDlgHeight = 640;

struct WebPropsDialogState {
  HWND hwnd = nullptr;
  HBRUSH bgBrush = nullptr;
  ComPtr<ICoreWebView2Environment> env;
  ComPtr<ICoreWebView2Controller> controller;
  ComPtr<ICoreWebView2> webview;

  fs::path charDir;
  fs::path templateDir;
  std::string charKey;
  std::wstring title;
  std::string theme = "arona";
  std::vector<ProjectProperty> props;
  std::function<void(const std::string&)> onApply;

  bool done = false;
  bool changed = false;
  bool dirtyOverrides = false;

  ~WebPropsDialogState() {
    if (bgBrush) {
      DeleteObject(bgBrush);
      bgBrush = nullptr;
    }
  }
};

std::wstring GetPropsWebViewDataDir() {
  PWSTR localAppData = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)) || !localAppData) {
    return {};
  }
  fs::path p = fs::path(localAppData) / L"Shittim-Chest-Studio" / L"WebView2Props";
  CoTaskMemFree(localAppData);
  std::error_code ec;
  fs::create_directories(p, ec);
  return p.wstring();
}

json BuildPropsArray(const std::vector<ProjectProperty>& props) {
  json arr = json::array();
  for (const auto& p : props) {
    arr.push_back({
        {"key", p.key},
        {"text", p.text},
        {"type", p.type},
        {"min", p.minVal},
        {"max", p.maxVal},
        {"step", p.step},
        {"value", p.currentValue},
        {"visible", EvaluateCondition(p.condition, props)},
    });
  }
  return arr;
}

std::string BuildPropsHtml(const std::string& theme) {
  const bool isPlana = (theme == "plana");
  std::string html;
  html += "<!doctype html>\n<html lang=\"en\" data-theme=\"";
  html += isPlana ? "plana" : "arona";
  html += R"HTML(">
<head>
<meta charset="utf-8">
<link rel="preconnect" href="https://fonts.googleapis.com">
<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>
<link href="https://fonts.googleapis.com/css2?family=IBM+Plex+Sans:wght@400;500;600&family=Outfit:wght@500;600;700&display=swap" rel="stylesheet">
<style>
  :root, html[data-theme="arona"] {
    --font-display: "Outfit", "Segoe UI Variable Display", "Segoe UI", sans-serif;
    --font-body: "IBM Plex Sans", "Segoe UI", system-ui, -apple-system, sans-serif;
    --bg: #f4f9ff;
    --head-bg: #eaf4ff;
    --surface: #ffffff;
    --border: rgba(18, 136, 246, 0.18);
    --text: #14263d;
    --muted: #5b7594;
    --accent: #1288f6;
    --accent-hover: #0a74db;
    --accent-soft: rgba(18, 136, 246, 0.13);
    --accent-ring: rgba(18, 136, 246, 0.36);
    --scroll-thumb: rgba(18, 136, 246, 0.26);
    --scroll-thumb-hover: rgba(18, 136, 246, 0.42);
    color-scheme: light;
  }
  html[data-theme="plana"] {
    --bg: #0d0a16;
    --head-bg: #130f20;
    --surface: #191329;
    --border: rgba(244, 114, 182, 0.20);
    --text: #f3ecfa;
    --muted: #a695ba;
    --accent: #ec63b5;
    --accent-hover: #f472b6;
    --accent-soft: rgba(236, 99, 181, 0.18);
    --accent-ring: rgba(236, 99, 181, 0.42);
    --scroll-thumb: rgba(244, 114, 182, 0.30);
    --scroll-thumb-hover: rgba(244, 114, 182, 0.48);
    color-scheme: dark;
  }
  * { box-sizing: border-box; user-select: none; }
  :focus-visible { outline: 2px solid var(--accent); outline-offset: 2px; }
  html, body {
    margin: 0; padding: 0; height: 100%; overflow: hidden;
    background: var(--bg); color: var(--text);
    font-family: var(--font-body);
    font-size: 13px;
  }
  body { display: flex; flex-direction: column; }
  .head {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    padding: 13px 16px; border-bottom: 1px solid var(--border);
    background: var(--head-bg);
  }
  .head-title { margin: 0; font-family: var(--font-display); font-size: 14px; font-weight: 700; letter-spacing: .01em; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .reset-link {
    background: none; border: 0; color: var(--accent); cursor: pointer;
    font-family: var(--font-display); font-size: 12px; font-weight: 600; padding: 4px 8px; border-radius: 6px;
  }
  .reset-link:hover { background: var(--accent-soft); color: var(--accent-hover); }
  .scroll {
    flex: 1; min-height: 0; overflow-y: auto; padding: 12px 16px 20px;
    scrollbar-width: thin; scrollbar-color: var(--scroll-thumb) transparent;
  }
  .scroll::-webkit-scrollbar { width: 6px; }
  .scroll::-webkit-scrollbar-track { background: transparent; }
  .scroll::-webkit-scrollbar-thumb { background: var(--scroll-thumb); border-radius: 99px; }
  .scroll::-webkit-scrollbar-thumb:hover { background: var(--scroll-thumb-hover); }
  .prop-list { display: flex; flex-direction: column; gap: 11px; }
  .prop-section {
    font-family: var(--font-display); font-size: 11px; font-weight: 700; letter-spacing: .08em; text-transform: uppercase;
    color: var(--accent); border-bottom: 1px solid var(--border);
    padding-bottom: 5px; margin-top: 8px;
  }
  .prop-section:first-child { margin-top: 0; }
  .prop-note {
    font-size: 11.5px; line-height: 1.45; color: var(--muted);
    background: var(--accent-soft); border-left: 2px solid var(--accent);
    border-radius: 0 6px 6px 0; padding: 6px 9px;
  }
  .prop-row { display: flex; flex-direction: column; gap: 6px; }
  .prop-row-inline { display: flex; align-items: center; justify-content: space-between; gap: 10px; }
  .prop-label { color: var(--text); font-size: 12.5px; line-height: 1.3; }
  .prop-val {
    color: var(--muted); font-size: 12px; font-variant-numeric: tabular-nums;
    cursor: text; border-radius: 5px; padding: 1px 5px;
    transition: background-color .12s ease, color .12s ease;
  }
  .prop-val:hover { background: var(--accent-soft); color: var(--accent); }
  .inline-val-input {
    width: 60px; height: 22px; padding: 0 6px; box-sizing: border-box;
    border-radius: 5px; border: 1px solid var(--accent);
    background: var(--surface); color: var(--text);
    font-family: ui-monospace, "Cascadia Mono", Consolas, monospace;
    font-size: 12px; text-align: right; font-variant-numeric: tabular-nums;
    outline: none; box-shadow: 0 0 0 2px var(--accent-ring); user-select: text;
  }
  .prop-range {
    width: 100%; height: 5px; border-radius: 99px; cursor: pointer;
    accent-color: var(--accent); margin: 0;
  }
  .we-check { display: inline-flex; align-items: center; cursor: pointer; }
  .we-check input {
    width: 16px; height: 16px; accent-color: var(--accent); cursor: pointer; margin: 0;
  }
  .color-wrap { display: inline-flex; align-items: center; gap: 8px; }
  .color-hex { font-family: Consolas, monospace; font-size: 11.5px; color: var(--muted); }
  .color-swatch {
    width: 28px; height: 22px; padding: 0; border: 1px solid var(--border);
    border-radius: 5px; background: transparent; cursor: pointer;
  }
  .prop-text {
    width: 100%; padding: 6px 9px; border-radius: 7px;
    border: 1px solid var(--border); background: var(--surface); color: var(--text);
    font-family: var(--font-body); font-size: 12.5px; outline: none;
    user-select: text;
  }
  .prop-text:focus { border-color: var(--accent); box-shadow: 0 0 0 2px var(--accent-ring); }
  .empty { color: var(--muted); text-align: center; padding: 36px 12px; }
</style>
</head>
<body>
  <div class="head">
    <h3 class="head-title" id="hdrTitle">Wallpaper settings</h3>
    <button type="button" class="reset-link" id="btnReset">Reset defaults</button>
  </div>
  <div class="scroll">
    <div class="prop-list" id="propList"></div>
  </div>
<script>
(() => {
  const propList = document.getElementById("propList");
  const hdrTitle = document.getElementById("hdrTitle");
  let props = [];

  function post(obj) {
    if (window.chrome && window.chrome.webview) window.chrome.webview.postMessage(obj);
  }
  function stripHeaderDashes(s) {
    return String(s || "").replace(/<[^>]*>/g, "").replace(/^[\s─━═—–\-=]+|[\s─━═—–\-=]+$/g, "").trim();
  }
  function weColorToHex(s) {
    const parts = String(s || "1 1 1").trim().split(/\s+/).map(Number);
    const toH = (v) => Math.max(0, Math.min(255, Math.round((Number.isFinite(v) ? v : 1) * 255))).toString(16).padStart(2, "0");
    return "#" + toH(parts[0]) + toH(parts[1]) + toH(parts[2]);
  }
  function hexToWeColor(hex) {
    const m = /^#?([0-9a-f]{6})$/i.exec(String(hex || ""));
    if (!m) return "1 1 1";
    const n = parseInt(m[1], 16);
    const f = (v) => (v / 255).toFixed(4);
    return `${f((n >> 16) & 255)} ${f((n >> 8) & 255)} ${f(n & 255)}`;
  }
  function fmtNum(v, step) {
    const s = Number(step) || 1;
    const dec = s < 0.01 ? 3 : (s < 0.1 ? 2 : (s < 1 ? 1 : 0));
    return Number(v || 0).toFixed(dec);
  }

  function render() {
    propList.innerHTML = "";
    const vis = props.filter((p) => p.visible !== false);
    if (!vis.length) {
      propList.innerHTML = `<div class="empty">No configurable wallpaper settings.</div>`;
      return;
    }
    for (const p of vis) {
      if (p.type === "text") {
        const clean = stripHeaderDashes(p.text || p.key);
        if (!clean) continue;
        const h = document.createElement("div");
        if (/^note\s*:/i.test(clean)) {
          h.className = "prop-note";
        } else {
          h.className = "prop-section";
        }
        h.textContent = clean;
        propList.appendChild(h);
        continue;
      }
      if (p.type === "bool") {
        const row = document.createElement("div");
        row.className = "prop-row-inline";
        const lbl = document.createElement("span");
        lbl.className = "prop-label";
        lbl.textContent = p.text || p.key;
        const wrap = document.createElement("label");
        wrap.className = "we-check";
        const cb = document.createElement("input");
        cb.type = "checkbox";
        cb.checked = Boolean(p.value);
        cb.addEventListener("change", () => post({ type: "setProp", key: p.key, value: cb.checked }));
        wrap.appendChild(cb);
        row.append(lbl, wrap);
        propList.appendChild(row);
      } else if (p.type === "slider") {
        const row = document.createElement("div");
        row.className = "prop-row";
        const top = document.createElement("div");
        top.className = "prop-row-inline";
        const lbl = document.createElement("span");
        lbl.className = "prop-label";
        lbl.textContent = p.text || p.key;
        const valEl = document.createElement("span");
        valEl.className = "prop-val";
        valEl.textContent = fmtNum(p.value, p.step);
        top.append(lbl, valEl);
        const inp = document.createElement("input");
        inp.className = "prop-range";
        inp.type = "range";
        inp.min = String(p.min ?? 0);
        inp.max = String(p.max ?? 100);
        inp.step = String(p.step ?? 1);
        inp.value = String(p.value ?? p.min ?? 0);
        inp.addEventListener("input", () => {
          const nv = Number(inp.value);
          valEl.textContent = fmtNum(nv, p.step);
          post({ type: "setProp", key: p.key, value: nv, commit: false });
        });
        inp.addEventListener("change", () => {
          const nv = Number(inp.value);
          valEl.textContent = fmtNum(nv, p.step);
          post({ type: "setProp", key: p.key, value: nv, commit: true });
        });
        row.append(top, inp);
        propList.appendChild(row);
      } else if (p.type === "color") {
        const row = document.createElement("div");
        row.className = "prop-row-inline";
        const lbl = document.createElement("span");
        lbl.className = "prop-label";
        lbl.textContent = p.text || p.key;
        const cw = document.createElement("div");
        cw.className = "color-wrap";
        const hex = weColorToHex(p.value);
        const hexLbl = document.createElement("span");
        hexLbl.className = "color-hex";
        hexLbl.textContent = hex;
        const inp = document.createElement("input");
        inp.type = "color";
        inp.className = "color-swatch";
        inp.value = hex;
        inp.addEventListener("input", () => {
          hexLbl.textContent = inp.value;
          post({ type: "setProp", key: p.key, value: hexToWeColor(inp.value), commit: false });
        });
        inp.addEventListener("change", () => {
          hexLbl.textContent = inp.value;
          post({ type: "setProp", key: p.key, value: hexToWeColor(inp.value), commit: true });
        });
        cw.append(hexLbl, inp);
        row.append(lbl, cw);
        propList.appendChild(row);
      } else if (p.type === "textinput") {
        const row = document.createElement("div");
        row.className = "prop-row";
        const lbl = document.createElement("span");
        lbl.className = "prop-label";
        lbl.textContent = p.text || p.key;
        const inp = document.createElement("input");
        inp.type = "text";
        inp.className = "prop-text";
        inp.value = String(p.value || "");
        inp.addEventListener("change", () => post({ type: "setProp", key: p.key, value: inp.value }));
        row.append(lbl, inp);
        propList.appendChild(row);
      }
    }
  }

  propList.addEventListener("click", (e) => {
    const valEl = e.target && e.target.closest ? e.target.closest(".prop-val") : null;
    if (!valEl || valEl.dataset.editing === "1") return;
    const row = valEl.closest(".prop-row");
    const range = row ? row.querySelector('input[type="range"]') : null;
    if (!range || range.disabled) return;
    e.preventDefault();
    e.stopPropagation();

    const cur = Number(range.value);
    const inp = document.createElement("input");
    inp.type = "text";
    inp.inputMode = "decimal";
    inp.className = "inline-val-input";
    inp.value = Number.isFinite(cur) ? String(cur) : "";

    valEl.dataset.editing = "1";
    valEl.style.display = "none";
    valEl.insertAdjacentElement("afterend", inp);
    inp.focus();
    inp.select();

    let finished = false;
    const finish = (commit) => {
      if (finished) return;
      finished = true;
      if (commit) {
        const cleaned = inp.value.trim().replace(",", ".").replace(/[^\d.eE+-]/g, "");
        let num = Number(cleaned);
        if (cleaned !== "" && Number.isFinite(num)) {
          const mn = Number(range.min);
          const mx = Number(range.max);
          if (range.min !== "" && Number.isFinite(mn) && num < mn) num = mn;
          if (range.max !== "" && Number.isFinite(mx) && num > mx) num = mx;
          range.value = String(num);
          range.dispatchEvent(new Event("input", { bubbles: true }));
          range.dispatchEvent(new Event("change", { bubbles: true }));
        }
      }
      inp.remove();
      valEl.style.display = "";
      delete valEl.dataset.editing;
    };

    inp.addEventListener("keydown", (ke) => {
      if (ke.key === "Enter") { ke.preventDefault(); ke.stopPropagation(); finish(true); }
      else if (ke.key === "Escape") { ke.preventDefault(); ke.stopPropagation(); finish(false); }
      else { ke.stopPropagation(); }
    });
    inp.addEventListener("blur", () => finish(true));
  });

  document.getElementById("btnReset").addEventListener("click", () => post({ type: "resetProps" }));
  window.addEventListener("keydown", (e) => { if (e.key === "Escape") post({ type: "close" }); });

  if (window.chrome && window.chrome.webview) {
    window.chrome.webview.addEventListener("message", (ev) => {
      const msg = ev && ev.data;
      if (!msg) return;
      if (msg.type === "init" || msg.type === "props") {
        if (msg.title) hdrTitle.textContent = msg.title;
        props = Array.isArray(msg.props) ? msg.props : [];
        render();
      }
    });
    post({ type: "ready" });
  }
})();
</script>
</body>
</html>)HTML";
  return html;
}

void PushPropsToWebView(WebPropsDialogState* st, const char* type) {
  if (!st || !st->webview) return;
  json msg = {
      {"type", type},
      {"title", WideToUtf8(st->title)},
      {"props", BuildPropsArray(st->props)},
  };
  st->webview->PostWebMessageAsJson(Utf8ToWide(msg.dump()).c_str());
}

void LayoutWebView(WebPropsDialogState* st) {
  if (!st || !st->hwnd || !st->controller) return;
  RECT rc{};
  GetClientRect(st->hwnd, &rc);
  st->controller->put_Bounds(rc);
}

void FlushPropsOverrides(WebPropsDialogState* st) {
  if (!st || !st->dirtyOverrides) return;
  json overrides = LoadCharacterPropertyOverrides(st->charKey);
  for (const auto& p : st->props) {
    if (p.type != "text") overrides[p.key] = p.currentValue;
  }
  SaveCharacterPropertyOverrides(st->charKey, overrides);
  st->dirtyOverrides = false;
}

void AttachPropsController(const std::shared_ptr<WebPropsDialogState>& st, ICoreWebView2Environment* env) {
  if (!st || !env || st->done || !IsWindow(st->hwnd)) return;
  st->env = env;
  env->CreateCoreWebView2Controller(
      st->hwnd,
      Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
          [st](HRESULT hr2, ICoreWebView2Controller* ctrl) -> HRESULT {
            if (FAILED(hr2) || !ctrl) return S_OK;
            if (st->done || !IsWindow(st->hwnd)) {
              ctrl->Close();
              return S_OK;
            }
            st->controller = ctrl;
            ctrl->get_CoreWebView2(&st->webview);

            ComPtr<ICoreWebView2Controller2> ctrl2;
            if (SUCCEEDED(ctrl->QueryInterface(IID_PPV_ARGS(&ctrl2))) && ctrl2) {
              const bool isPlana = (st->theme == "plana");
              const COREWEBVIEW2_COLOR bg = isPlana
                  ? COREWEBVIEW2_COLOR{255, 13, 10, 22}
                  : COREWEBVIEW2_COLOR{255, 244, 249, 255};
              ctrl2->put_DefaultBackgroundColor(bg);
            }

            if (st->webview) {
              ComPtr<ICoreWebView2Settings> settings;
              if (SUCCEEDED(st->webview->get_Settings(&settings)) && settings) {
                settings->put_AreDefaultContextMenusEnabled(FALSE);
                settings->put_AreDevToolsEnabled(FALSE);
                settings->put_IsStatusBarEnabled(FALSE);
                settings->put_IsZoomControlEnabled(FALSE);
              }

              st->webview->add_WebMessageReceived(
                  Callback<ICoreWebView2WebMessageReceivedEventHandler>(
                      [st](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                        if (st->done) return S_OK;
                        LPWSTR raw = nullptr;
                        if (FAILED(args->get_WebMessageAsJson(&raw)) || !raw) return S_OK;
                        const std::string text = WideToUtf8(raw);
                        CoTaskMemFree(raw);
                        json msg;
                        try {
                          msg = json::parse(text);
                        } catch (...) {
                          return S_OK;
                        }
                        const std::string type = msg.value("type", "");
                        if (type == "ready") {
                          PushPropsToWebView(st.get(), "init");
                        } else if (type == "close") {
                          PostMessageW(st->hwnd, WM_CLOSE, 0, 0);
                        } else if (type == "setProp") {
                          const std::string key = msg.value("key", "");
                          const bool commit = msg.value("commit", true);
                          if (!key.empty() && msg.contains("value")) {
                            std::vector<bool> prevVis;
                            prevVis.reserve(st->props.size());
                            for (const auto& p : st->props) prevVis.push_back(EvaluateCondition(p.condition, st->props));

                            for (auto& p : st->props) {
                              if (p.key == key) {
                                p.currentValue = msg["value"];
                                break;
                              }
                            }
                            st->changed = true;
                            st->dirtyOverrides = true;
                            if (commit) {
                              json overrides = LoadCharacterPropertyOverrides(st->charKey);
                              overrides[key] = msg["value"];
                              SaveCharacterPropertyOverrides(st->charKey, overrides);
                              st->dirtyOverrides = false;
                            }
                            if (st->onApply) st->onApply(BuildWePropertiesPayload(st->props).dump());

                            bool visChanged = false;
                            for (size_t i = 0; i < st->props.size(); ++i) {
                              if (EvaluateCondition(st->props[i].condition, st->props) != prevVis[i]) {
                                visChanged = true;
                                break;
                              }
                            }
                            if (visChanged) PushPropsToWebView(st.get(), "props");
                          }
                        } else if (type == "resetProps") {
                          ResetCharacterPropertyOverrides(st->charKey);
                          st->props = LoadProjectProperties(st->charDir, st->templateDir);
                          st->changed = true;
                          st->dirtyOverrides = false;
                          if (st->onApply) st->onApply(BuildWePropertiesPayload(st->props).dump());
                          PushPropsToWebView(st.get(), "props");
                        }
                        return S_OK;
                      }).Get(),
                  nullptr);

              LayoutWebView(st.get());
              ctrl->put_IsVisible(TRUE);
              st->webview->NavigateToString(Utf8ToWide(BuildPropsHtml(st->theme)).c_str());
            }
            return S_OK;
          }).Get());
}

void InitPropsWebView(const std::shared_ptr<WebPropsDialogState>& st, ICoreWebView2Environment* sharedEnv) {
  if (sharedEnv) {
    AttachPropsController(st, sharedEnv);
    return;
  }
  const std::wstring dataDir = GetPropsWebViewDataDir();
  CreateCoreWebView2EnvironmentWithOptions(
      nullptr, dataDir.empty() ? nullptr : dataDir.c_str(), nullptr,
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [st](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env || st->done || !IsWindow(st->hwnd)) return S_OK;
            AttachPropsController(st, env);
            return S_OK;
          }).Get());
}

LRESULT CALLBACK PropsDialogWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  auto* st = reinterpret_cast<WebPropsDialogState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  switch (msg) {
    case WM_NCCREATE: {
      auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
      SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
      return DefWindowProcW(hwnd, msg, wp, lp);
    }
    case WM_ERASEBKGND:
      if (st && st->bgBrush) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        FillRect(reinterpret_cast<HDC>(wp), &rc, st->bgBrush);
        return 1;
      }
      break;
    case WM_SIZE:
      LayoutWebView(st);
      return 0;
    case WM_CLOSE:
      if (st) {
        FlushPropsOverrides(st);
        st->done = true;
      }
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      if (st) {
        FlushPropsOverrides(st);
        st->done = true;
        if (st->controller) {
          st->controller->Close();
          st->controller.Reset();
        }
        st->webview.Reset();
        st->env.Reset();
      }
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

bool ShowPropertiesDialog(HWND owner,
                          const fs::path& charDir,
                          const fs::path& templateDir,
                          const std::wstring& title,
                          std::function<void(const std::string& jsonPayload)> onApply,
                          const std::string& theme,
                          ICoreWebView2Environment* sharedEnv) {
  auto st = std::make_shared<WebPropsDialogState>();
  st->charDir = charDir;
  st->templateDir = templateDir;
  st->charKey = MakeCharacterKey(charDir);
  st->title = title;
  st->theme = (theme == "plana") ? "plana" : "arona";
  st->props = LoadProjectProperties(charDir, templateDir);
  st->onApply = std::move(onApply);
  const bool isPlana = (st->theme == "plana");
  st->bgBrush = CreateSolidBrush(isPlana ? RGB(13, 10, 22) : RGB(244, 249, 255));

  HINSTANCE hInst = GetModuleHandleW(nullptr);
  static bool registered = false;
  constexpr WORD kAppIconId = 101;
  constexpr wchar_t kClassName[] = L"BA_L2D_PropsDialog_WebView";
  if (!registered) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = PropsDialogWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR | LR_SHARED));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR | LR_SHARED));
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kClassName;
    RegisterClassExW(&wc);
    registered = true;
  }

  int x = CW_USEDEFAULT;
  int y = CW_USEDEFAULT;
  RECT workArea{};
  if (SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0)) {
    x = workArea.right - kDlgWidth - 20;
    y = workArea.bottom - kDlgHeight - 20;
  }

  const std::wstring windowTitle = L"Wallpaper Settings — " + title;
  const bool ownerVisible = owner && IsWindowVisible(owner);
  st->hwnd = CreateWindowExW(
      WS_EX_APPWINDOW, kClassName, windowTitle.c_str(),
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
      x, y, kDlgWidth, kDlgHeight,
      ownerVisible ? owner : nullptr, nullptr, hInst, st.get());
  if (!st->hwnd) {
    return false;
  }

  BOOL dark = isPlana ? TRUE : FALSE;
  DwmSetWindowAttribute(st->hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));

  if (ownerVisible) EnableWindow(owner, FALSE);
  ShowWindow(st->hwnd, SW_SHOW);
  SetForegroundWindow(st->hwnd);
  UpdateWindow(st->hwnd);

  InitPropsWebView(st, sharedEnv);

  MSG msg;
  while (!st->done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  if (ownerVisible) {
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
  }
  return st->changed;
}
