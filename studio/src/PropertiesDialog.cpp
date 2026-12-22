#include "PropertiesDialog.h"
#include "LibraryScanner.h"
#include "ProjectProperties.h"

#include <dwmapi.h>
#include <shlobj.h>
#include <wrl.h>
#include <WebView2.h>

#include <algorithm>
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
  std::vector<ProjectProperty> props;
  std::function<void(const std::string&)> onApply;

  bool done = false;
  bool changed = false;
};

std::wstring GetPropsWebViewDataDir() {
  PWSTR localAppData = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &localAppData)) || !localAppData) {
    return {};
  }
  fs::path p = fs::path(localAppData) / L"BA-L2D-Studio" / L"WebView2Props";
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

std::string BuildPropsHtml() {
  std::string html;
  html += R"HTML(<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<style>
  :root {
    --bg: #0c1626;
    --surface: #122036;
    --border: rgba(148, 197, 255, 0.16);
    --text: #eef6ff;
    --muted: #8ea4c2;
    --accent: #38bdf8;
    --accent-soft: rgba(56, 189, 248, 0.14);
  }
  * { box-sizing: border-box; user-select: none; }
  html, body {
    margin: 0; padding: 0; height: 100%; overflow: hidden;
    background: var(--bg); color: var(--text);
    font-family: "Segoe UI Variable", "Segoe UI", system-ui, sans-serif;
    font-size: 13px;
  }
  body { display: flex; flex-direction: column; }
  .head {
    display: flex; align-items: center; justify-content: space-between; gap: 10px;
    padding: 13px 16px; border-bottom: 1px solid var(--border);
    background: rgba(18, 32, 54, 0.92);
  }
  .head-title { margin: 0; font-size: 13.5px; font-weight: 700; letter-spacing: .01em; min-width: 0; overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
  .reset-link {
    background: none; border: 0; color: var(--accent); cursor: pointer;
    font-size: 12px; font-weight: 600; padding: 4px 6px; border-radius: 6px;
  }
  .reset-link:hover { background: var(--accent-soft); }
  .scroll {
    flex: 1; min-height: 0; overflow-y: auto; padding: 12px 16px 20px;
  }
  .scroll::-webkit-scrollbar { width: 7px; }
  .scroll::-webkit-scrollbar-track { background: transparent; }
  .scroll::-webkit-scrollbar-thumb { background: rgba(148, 197, 255, 0.22); border-radius: 99px; }
  .scroll::-webkit-scrollbar-thumb:hover { background: rgba(148, 197, 255, 0.36); }
  .prop-list { display: flex; flex-direction: column; gap: 11px; }
  .prop-section {
    font-size: 11px; font-weight: 700; letter-spacing: .08em; text-transform: uppercase;
    color: var(--accent); border-bottom: 1px solid var(--border);
    padding-bottom: 5px; margin-top: 8px;
  }
  .prop-section:first-child { margin-top: 0; }
  .prop-row { display: flex; flex-direction: column; gap: 6px; }
  .prop-row-inline { display: flex; align-items: center; justify-content: space-between; gap: 10px; }
  .prop-label { color: var(--text); font-size: 12.5px; line-height: 1.3; }
  .prop-val { color: var(--muted); font-size: 12px; font-variant-numeric: tabular-nums; }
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
    font-size: 12.5px; outline: none;
  }
  .prop-text:focus { border-color: var(--accent); }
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
    return String(s || "").replace(/^[\s—\-]+|[\s—\-]+$/g, "").trim();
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
        const h = document.createElement("div");
        h.className = "prop-section";
        h.textContent = stripHeaderDashes(p.text || p.key);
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
          post({ type: "setProp", key: p.key, value: nv });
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
          post({ type: "setProp", key: p.key, value: hexToWeColor(inp.value) });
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

void InitPropsWebView(WebPropsDialogState* st) {
  const std::wstring dataDir = GetPropsWebViewDataDir();
  CreateCoreWebView2EnvironmentWithOptions(
      nullptr, dataDir.empty() ? nullptr : dataDir.c_str(), nullptr,
      Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
          [st](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(hr) || !env || !st || st->done || !IsWindow(st->hwnd)) return S_OK;
            st->env = env;
            env->CreateCoreWebView2Controller(
                st->hwnd,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [st](HRESULT hr2, ICoreWebView2Controller* ctrl) -> HRESULT {
                      if (FAILED(hr2) || !ctrl || !st || st->done || !IsWindow(st->hwnd)) return S_OK;
                      st->controller = ctrl;
                      ctrl->get_CoreWebView2(&st->webview);

                      ComPtr<ICoreWebView2Controller2> ctrl2;
                      if (SUCCEEDED(ctrl->QueryInterface(IID_PPV_ARGS(&ctrl2)))) {
                        COREWEBVIEW2_COLOR bg{255, 12, 22, 38};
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
                                  if (!st || st->done) return S_OK;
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
                                    PushPropsToWebView(st, "init");
                                  } else if (type == "close") {
                                    PostMessageW(st->hwnd, WM_CLOSE, 0, 0);
                                  } else if (type == "setProp") {
                                    const std::string key = msg.value("key", "");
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
                                      json overrides = LoadCharacterPropertyOverrides(st->charKey);
                                      overrides[key] = msg["value"];
                                      SaveCharacterPropertyOverrides(st->charKey, overrides);
                                      st->changed = true;
                                      if (st->onApply) st->onApply(BuildWePropertiesPayload(st->props).dump());

                                      bool visChanged = false;
                                      for (size_t i = 0; i < st->props.size(); ++i) {
                                        if (EvaluateCondition(st->props[i].condition, st->props) != prevVis[i]) {
                                          visChanged = true;
                                          break;
                                        }
                                      }
                                      if (visChanged) PushPropsToWebView(st, "props");
                                    }
                                  } else if (type == "resetProps") {
                                    ResetCharacterPropertyOverrides(st->charKey);
                                    st->props = LoadProjectProperties(st->charDir, st->templateDir);
                                    st->changed = true;
                                    if (st->onApply) st->onApply(BuildWePropertiesPayload(st->props).dump());
                                    PushPropsToWebView(st, "props");
                                  }
                                  return S_OK;
                                }).Get(),
                            nullptr);

                        LayoutWebView(st);
                        ctrl->put_IsVisible(TRUE);
                        st->webview->NavigateToString(Utf8ToWide(BuildPropsHtml()).c_str());
                      }
                      return S_OK;
                    }).Get());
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
    case WM_SIZE:
      LayoutWebView(st);
      return 0;
    case WM_CLOSE:
      if (st) st->done = true;
      DestroyWindow(hwnd);
      return 0;
    case WM_DESTROY:
      if (st) {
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
                          std::function<void(const std::string& jsonPayload)> onApply) {
  WebPropsDialogState st;
  st.charDir = charDir;
  st.templateDir = templateDir;
  st.charKey = MakeCharacterKey(charDir);
  st.title = title;
  st.props = LoadProjectProperties(charDir, templateDir);
  st.onApply = std::move(onApply);
  st.bgBrush = CreateSolidBrush(RGB(12, 22, 38));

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
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(
        hInst, MAKEINTRESOURCEW(kAppIconId), IMAGE_ICON,
        GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.hbrBackground = st.bgBrush;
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
  st.hwnd = CreateWindowExW(
      WS_EX_APPWINDOW, kClassName, windowTitle.c_str(),
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
      x, y, kDlgWidth, kDlgHeight,
      ownerVisible ? owner : nullptr, nullptr, hInst, &st);
  if (!st.hwnd) {
    DeleteObject(st.bgBrush);
    return false;
  }

  BOOL dark = TRUE;
  DwmSetWindowAttribute(st.hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));

  if (ownerVisible) EnableWindow(owner, FALSE);
  ShowWindow(st.hwnd, SW_SHOW);
  SetForegroundWindow(st.hwnd);
  UpdateWindow(st.hwnd);

  InitPropsWebView(&st);

  MSG msg;
  while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  if (ownerVisible) {
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
  }
  DeleteObject(st.bgBrush);
  return st.changed;
}
