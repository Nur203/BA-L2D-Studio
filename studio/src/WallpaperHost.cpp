#include "WallpaperHost.h"
#include "LibraryScanner.h"
#include "ProjectProperties.h"

#include <WebView2EnvironmentOptions.h>
#include <audiopolicy.h>
#include <dwmapi.h>
#include <endpointvolume.h>
#include <mmdeviceapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <tlhelp32.h>
#include <windowsx.h>
#include <wtsapi32.h>

#include <algorithm>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <unordered_map>

namespace fs = std::filesystem;
using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;

namespace {

constexpr UINT WM_APP_MOUSE = WM_APP + 1;
constexpr wchar_t kWallpaperOrigin[] = L"https://ba-wallpaper.local/";
constexpr wchar_t kWallpaperEntry[] = L"https://ba-wallpaper.local/index.html";
constexpr wchar_t kWallpaperWndClass[] = L"BAL2DStudioWallpaperWnd";

constexpr wchar_t kHostInitScript[] = LR"JS(
(() => {
  if (window.__baHostInstalled) return;
  window.__baHostInstalled = true;

  const origRAF = window.requestAnimationFrame.bind(window);
  const origCAF = window.cancelAnimationFrame.bind(window);
  const origSetInterval = window.setInterval.bind(window);
  const origClearInterval = window.clearInterval.bind(window);

  const audioContexts = new Set();
  const wrapAudioCtx = (Orig) => {
    if (!Orig) return Orig;
    return function(...args) {
      const ctx = new Orig(...args);
      audioContexts.add(ctx);
      return ctx;
    };
  };
  if (window.AudioContext) {
    const OrigAC = window.AudioContext;
    window.AudioContext = wrapAudioCtx(OrigAC);
    window.AudioContext.prototype = OrigAC.prototype;
  }
  if (window.webkitAudioContext) {
    const OrigWAC = window.webkitAudioContext;
    window.webkitAudioContext = wrapAudioCtx(OrigWAC);
    window.webkitAudioContext.prototype = OrigWAC.prototype;
  }

  let targetFps = 30;
  let paused = false;
  let muted = false;
  let nextRafId = 1;
  let rafTimer = 0;
  let rafHandle = 0;
  let nextFrameDue = 0;
  const rafQueue = new Map();
  const pausedIntervals = new Map();
  let nextIntervalId = 1;

  const cancelPendingPump = () => {
    if (rafTimer) { clearTimeout(rafTimer); rafTimer = 0; }
    if (rafHandle) { origCAF(rafHandle); rafHandle = 0; }
  };

  const applyMediaState = () => {
    const shouldSilence = paused || muted;
    document.querySelectorAll("audio,video").forEach((el) => {
      try {
        el.muted = shouldSilence;
        if (paused && !el.paused) el.pause();
      } catch (_) {}
    });
    audioContexts.forEach((ctx) => {
      try {
        if (shouldSilence) {
          if (ctx.state === "running") ctx.suspend().catch(() => {});
        } else {
          if (ctx.state === "suspended") ctx.resume().catch(() => {});
        }
      } catch (_) {}
    });
  };

  const flushRafFrame = (ts) => {
    rafHandle = 0;
    if (paused || rafQueue.size === 0) return;
    const entries = [...rafQueue.entries()];
    rafQueue.clear();
    for (const [, cb] of entries) {
      try { cb(ts); } catch (e) { console.error(e); }
    }
    if (!paused && rafQueue.size > 0) scheduleRafPump();
  };

  const onVsync = (ts) => {
    rafHandle = 0;
    if (paused || rafQueue.size === 0) return;
    if (targetFps > 0) {
      const now = performance.now();
      if (now + 2.0 < nextFrameDue) {
        rafHandle = origRAF(onVsync);
        return;
      }
      const intervalMs = 1000 / targetFps;
      if (nextFrameDue === 0 || now - nextFrameDue > intervalMs * 2) {
        nextFrameDue = now + intervalMs;
      } else {
        nextFrameDue += intervalMs;
      }
    }
    flushRafFrame(ts);
  };

  const scheduleRafPump = () => {
    if (paused || rafTimer || rafHandle || rafQueue.size === 0) return;
    if (targetFps <= 0) {
      rafHandle = origRAF(flushRafFrame);
      return;
    }
    const intervalMs = 1000 / targetFps;
    if (nextFrameDue === 0) nextFrameDue = performance.now() + intervalMs;
    const remaining = nextFrameDue - performance.now();
    if (remaining > 8) {
      rafTimer = setTimeout(() => {
        rafTimer = 0;
        if (!paused && rafQueue.size > 0) rafHandle = origRAF(onVsync);
      }, Math.max(1, Math.floor(remaining - 6)));
    } else {
      rafHandle = origRAF(onVsync);
    }
  };

  window.requestAnimationFrame = (cb) => {
    const id = nextRafId++;
    rafQueue.set(id, cb);
    if (!paused) scheduleRafPump();
    return id;
  };
  window.cancelAnimationFrame = (id) => {
    rafQueue.delete(id);
    if (rafQueue.size === 0) cancelPendingPump();
  };

  window.setInterval = (fn, ms, ...args) => {
    const id = nextIntervalId++;
    const rec = { fn, ms, args, native: 0 };
    if (!paused) rec.native = origSetInterval(fn, ms, ...args);
    pausedIntervals.set(id, rec);
    return id;
  };
  window.clearInterval = (id) => {
    const rec = pausedIntervals.get(id);
    if (rec) {
      if (rec.native) origClearInterval(rec.native);
      pausedIntervals.delete(id);
    }
  };

  let pendingProps = null;
  let pendingGeneralProps = null;
  let listenerVal = window.wallpaperPropertyListener;
  const flushPendingProps = () => {
    if (pendingGeneralProps && listenerVal && typeof listenerVal.applyGeneralProperties === "function") {
      const gp = pendingGeneralProps;
      pendingGeneralProps = null;
      try { listenerVal.applyGeneralProperties(gp); } catch (_) {}
    }
    if (pendingProps && listenerVal && typeof listenerVal.applyUserProperties === "function") {
      const p = pendingProps;
      pendingProps = null;
      try { listenerVal.applyUserProperties(p); } catch (_) {}
    }
  };
  try {
    Object.defineProperty(window, "wallpaperPropertyListener", {
      configurable: true,
      get() { return listenerVal; },
      set(v) {
        listenerVal = v;
        if (pendingProps || pendingGeneralProps) setTimeout(flushPendingProps, 0);
      },
    });
  } catch (_) {}

  const notifyGeneralFps = (fps) => {
    const gp = { fps };
    if (listenerVal && typeof listenerVal.applyGeneralProperties === "function") {
      try { listenerVal.applyGeneralProperties(gp); } catch (_) {}
    } else {
      pendingGeneralProps = gp;
    }
  };

  window.__baHostSetFps = (fps) => {
    targetFps = Number(fps) || 0;
    cancelPendingPump();
    nextFrameDue = 0;
    notifyGeneralFps(targetFps);
    if (!paused && rafQueue.size > 0) scheduleRafPump();
  };

  window.__baHostSetPaused = (next) => {
    const p = !!next;
    if (p === paused) return;
    paused = p;
    cancelPendingPump();
    nextFrameDue = 0;
    if (paused) {
      pausedIntervals.forEach((rec) => {
        if (rec.native) { origClearInterval(rec.native); rec.native = 0; }
      });
    } else {
      pausedIntervals.forEach((rec) => {
        if (!rec.native) rec.native = origSetInterval(rec.fn, rec.ms, ...rec.args);
      });
      if (rafQueue.size > 0) scheduleRafPump();
    }
    applyMediaState();
    try {
      window.wallpaperPropertyListener?.setPaused?.(paused);
    } catch (_) {}
  };

  window.__baHostSetMuted = (next) => {
    muted = !!next;
    applyMediaState();
  };

  window.__baHostPointer = (type, x, y, buttons) => {
    try {
      const target = document.elementFromPoint(x, y) || document.querySelector("canvas") || document.body;
      const init = {
        bubbles: true,
        cancelable: true,
        clientX: x,
        clientY: y,
        pointerId: 1,
        pointerType: "mouse",
        isPrimary: true,
        button: 0,
        buttons: buttons || 0,
      };
      target.dispatchEvent(new PointerEvent(type, init));
      if (type === "pointerup") {
        window.dispatchEvent(new PointerEvent(type, init));
      }
    } catch (_) {}
  };

  window.__baHostApplyProps = (props) => {
    if (!props || typeof props !== "object") return;
    if (listenerVal && typeof listenerVal.applyUserProperties === "function") {
      try { listenerVal.applyUserProperties(props); } catch (_) {}
    } else {
      pendingProps = Object.assign({}, pendingProps || {}, props);
    }
  };
})();
)JS";

bool IsOwnAudioProcess(DWORD pid, DWORD studioPid, DWORD playerPid,
                       const std::unordered_map<DWORD, DWORD>& parentMap) {
  if (pid == 0 || pid == studioPid || (playerPid != 0 && pid == playerPid)) return true;

  // Walk parent PID chain (catches WebView2 AudioService msedgewebview2.exe children & player children)
  DWORD cur = pid;
  for (int hop = 0; hop < 8; ++hop) {
    auto it = parentMap.find(cur);
    if (it == parentMap.end() || it->second == 0 || it->second == cur) break;
    cur = it->second;
    if (cur == studioPid || (playerPid != 0 && cur == playerPid)) return true;
  }

  // Also ignore our own binaries and virtual audio loopback/processor services
  // (e.g. NVIDIA Broadcast, Voicemeeter, FxSound, Nahimic) that mirror system/wallpaper audio.
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc) {
    wchar_t pathBuf[MAX_PATH]{};
    DWORD len = MAX_PATH;
    const BOOL ok = QueryFullProcessImageNameW(hProc, 0, pathBuf, &len);
    CloseHandle(hProc);
    if (ok && len > 0) {
      std::wstring name = fs::path(pathBuf).filename().wstring();
      for (wchar_t& ch : name) ch = static_cast<wchar_t>(towlower(ch));
      if (name == L"ba_l2d_windows.exe" || name == L"shittim-chest-studio.exe" ||
          name == L"nvidia broadcast.exe" || name == L"audiodg.exe" ||
          name == L"fxsound.exe" || name == L"voicemeeter.exe" ||
          name == L"voicemeeterpro.exe" || name == L"voicemeeter8.exe" ||
          name == L"voicemeeter8x64.exe" || name == L"steelseriessonar.exe" ||
          name == L"sonar.exe" || name == L"nahimicsvc32.exe" ||
          name == L"nahimicsvc64.exe" || name == L"nahimicservice.exe" ||
          name == L"dtsapo4service.exe" || name == L"rtkauduservice64.exe") {
        return true;
      }
    }
  }
  return false;
}

bool IsOtherAppPlayingAudio(DWORD studioPid, DWORD playerPid) {
  ComPtr<IMMDeviceEnumerator> enumerator;
  if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                              IID_PPV_ARGS(&enumerator))) || !enumerator) {
    return false;
  }
  ComPtr<IMMDevice> device;
  if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) || !device) {
    return false;
  }
  ComPtr<IAudioSessionManager2> mgr;
  if (FAILED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                              reinterpret_cast<void**>(mgr.GetAddressOf()))) || !mgr) {
    return false;
  }
  ComPtr<IAudioSessionEnumerator> sessions;
  if (FAILED(mgr->GetSessionEnumerator(&sessions)) || !sessions) {
    return false;
  }
  int count = 0;
  if (FAILED(sessions->GetCount(&count)) || count <= 0) {
    return false;
  }

  std::unordered_map<DWORD, DWORD> parentMap;
  bool snapshotBuilt = false;
  auto ensureParentMap = [&]() {
    if (snapshotBuilt) return;
    snapshotBuilt = true;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
      do {
        parentMap[pe.th32ProcessID] = pe.th32ParentProcessID;
      } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
  };

  for (int i = 0; i < count; ++i) {
    ComPtr<IAudioSessionControl> ctrl;
    if (FAILED(sessions->GetSession(i, &ctrl)) || !ctrl) continue;
    AudioSessionState st = AudioSessionStateInactive;
    if (FAILED(ctrl->GetState(&st)) || st != AudioSessionStateActive) continue;

    ComPtr<ISimpleAudioVolume> vol;
    BOOL sessionMuted = FALSE;
    if (SUCCEEDED(ctrl.As(&vol)) && vol && SUCCEEDED(vol->GetMute(&sessionMuted)) && sessionMuted) {
      continue;
    }

    ComPtr<IAudioSessionControl2> ctrl2;
    if (FAILED(ctrl.As(&ctrl2)) || !ctrl2) continue;
    if (ctrl2->IsSystemSoundsSession() == S_OK) continue;
    DWORD pid = 0;
    if (FAILED(ctrl2->GetProcessId(&pid)) || pid == 0) continue;

    LPWSTR sid = nullptr;
    bool selfSid = false;
    if (SUCCEEDED(ctrl2->GetSessionIdentifier(&sid)) && sid) {
      std::wstring s(sid);
      CoTaskMemFree(sid);
      for (wchar_t& ch : s) ch = static_cast<wchar_t>(towlower(ch));
      if (s.find(L"ba_l2d_windows.exe") != std::wstring::npos ||
          s.find(L"shittim-chest-studio.exe") != std::wstring::npos) {
        selfSid = true;
      }
    }
    if (selfSid) continue;

    ComPtr<IAudioMeterInformation> meter;
    float peak = 0.0f;
    if (FAILED(ctrl.As(&meter)) || !meter || FAILED(meter->GetPeakValue(&peak)) || peak <= 0.001f) {
      continue;
    }

    ensureParentMap();
    if (IsOwnAudioProcess(pid, studioPid, playerPid, parentMap)) continue;
    return true;
  }
  return false;
}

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

std::wstring GetUserDataDir(bool preferDiscreteGpu) {
  PWSTR local = nullptr;
  if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local)) || !local) {
    return {};
  }
  fs::path p = fs::path(local) / L"Shittim-Chest-Studio" / (preferDiscreteGpu ? L"WebView2_dgpu" : L"WebView2_igpu");
  CoTaskMemFree(local);
  return p.wstring();
}

std::wstring GetWndClass(HWND hwnd) {
  wchar_t cls[128]{};
  if (!hwnd || !GetClassNameW(hwnd, cls, 128)) return {};
  return cls;
}

HWND FindLegacyWorkerW() {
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

std::wstring QuoteWin32Arg(const std::wstring& arg) {
  if (arg.empty()) return L"\"\"";
  if (arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
  std::wstring out;
  out.push_back(L'"');
  size_t backslashes = 0;
  for (wchar_t ch : arg) {
    if (ch == L'\\') {
      ++backslashes;
      continue;
    }
    if (ch == L'"') {
      out.append(backslashes * 2 + 1, L'\\');
      out.push_back(L'"');
    } else {
      out.append(backslashes, L'\\');
      out.push_back(ch);
    }
    backslashes = 0;
  }
  out.append(backslashes * 2, L'\\');
  out.push_back(L'"');
  return out;
}

bool IsHandleAlive(HANDLE proc) {
  return proc != nullptr && WaitForSingleObject(proc, 0) == WAIT_TIMEOUT;
}

void ClosePipeHandle(HANDLE& pipe, uint64_t& ownedGen) {
  if (pipe != INVALID_HANDLE_VALUE) {
    CloseHandle(pipe);
    pipe = INVALID_HANDLE_VALUE;
  }
  ownedGen = 0;
}

bool ConnectPipeHandle(HANDLE& pipe,
                       uint64_t& ownedGen,
                       uint64_t gen,
                       const std::wstring& pipeName,
                       HANDLE proc,
                       const std::atomic<uint64_t>* activeGen,
                       DWORD timeoutMs) {
  if (pipe != INVALID_HANDLE_VALUE && ownedGen == gen) return true;
  ClosePipeHandle(pipe, ownedGen);
  if (pipeName.empty()) return false;
  const ULONGLONG start = GetTickCount64();
  for (;;) {
    if (activeGen && activeGen->load() != gen) return false;
    if (!IsHandleAlive(proc)) return false;
    HANDLE h = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                           OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
      pipe = h;
      ownedGen = gen;
      return true;
    }
    if (GetLastError() == ERROR_PIPE_BUSY) {
      WaitNamedPipeW(pipeName.c_str(), 50);
    } else {
      Sleep(25);
    }
    if (GetTickCount64() - start >= timeoutMs) return false;
  }
}

void DrainPipeHandle(HANDLE pipe) {
  if (pipe == INVALID_HANDLE_VALUE) return;
  char buf[1024];
  for (int i = 0; i < 64; ++i) {
    DWORD avail = 0;
    if (!PeekNamedPipe(pipe, nullptr, 0, nullptr, &avail, nullptr) || avail == 0) break;
    HANDLE evt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!evt) break;
    OVERLAPPED ov{};
    ov.hEvent = evt;
    DWORD read = 0;
    const DWORD toRead = std::min<DWORD>(avail, sizeof(buf));
    BOOL ok = ReadFile(pipe, buf, toRead, &read, &ov);
    if (!ok) {
      if (GetLastError() == ERROR_IO_PENDING) {
        if (WaitForSingleObject(evt, 50) == WAIT_TIMEOUT) {
          CancelIoEx(pipe, &ov);
          DWORD unused = 0;
          GetOverlappedResult(pipe, &ov, &unused, TRUE);
          CloseHandle(evt);
          break;
        }
        GetOverlappedResult(pipe, &ov, &read, FALSE);
      } else {
        CloseHandle(evt);
        break;
      }
    }
    CloseHandle(evt);
    if (read == 0) break;
  }
}

bool SendPipeJsonLine(HANDLE& pipe,
                      uint64_t& ownedGen,
                      uint64_t gen,
                      const std::wstring& pipeName,
                      HANDLE proc,
                      const std::atomic<uint64_t>* activeGen,
                      const std::string& jsonLine,
                      DWORD connectTimeoutMs,
                      DWORD waitReplyMs = 0) {
  std::string line = jsonLine;
  if (line.empty() || line.back() != '\n') line.push_back('\n');

  for (int attempt = 0; attempt < 2; ++attempt) {
    if (activeGen && activeGen->load() != gen) return false;
    if (!IsHandleAlive(proc)) {
      ClosePipeHandle(pipe, ownedGen);
      return false;
    }
    if (!ConnectPipeHandle(pipe, ownedGen, gen, pipeName, proc, activeGen, connectTimeoutMs)) return false;
    DrainPipeHandle(pipe);

    HANDLE writeEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!writeEvt) return false;

    bool writeOk = true;
    size_t offset = 0;
    while (offset < line.size()) {
      ResetEvent(writeEvt);
      OVERLAPPED ov{};
      ov.hEvent = writeEvt;
      DWORD written = 0;
      const DWORD chunk = static_cast<DWORD>(std::min<size_t>(line.size() - offset, 64u * 1024u));
      BOOL ok = WriteFile(pipe, line.data() + offset, chunk, &written, &ov);
      if (!ok) {
        if (GetLastError() == ERROR_IO_PENDING) {
          if (WaitForSingleObject(writeEvt, 500) == WAIT_TIMEOUT) {
            CancelIoEx(pipe, &ov);
            DWORD unused = 0;
            GetOverlappedResult(pipe, &ov, &unused, TRUE);
            writeOk = false;
            break;
          }
          if (!GetOverlappedResult(pipe, &ov, &written, FALSE)) {
            writeOk = false;
            break;
          }
        } else {
          writeOk = false;
          break;
        }
      }
      if (written == 0) {
        writeOk = false;
        break;
      }
      offset += written;
    }
    CloseHandle(writeEvt);

    if (!writeOk) {
      ClosePipeHandle(pipe, ownedGen);
      if (attempt == 0 && IsHandleAlive(proc) && (!activeGen || activeGen->load() == gen)) continue;
      return false;
    }

    if (waitReplyMs > 0) {
      HANDLE readEvt = CreateEventW(nullptr, TRUE, FALSE, nullptr);
      if (readEvt) {
        const ULONGLONG deadline = GetTickCount64() + waitReplyMs;
        char buf[512];
        while (GetTickCount64() < deadline) {
          const ULONGLONG rem = deadline - GetTickCount64();
          ResetEvent(readEvt);
          OVERLAPPED ov{};
          ov.hEvent = readEvt;
          DWORD read = 0;
          BOOL ok = ReadFile(pipe, buf, sizeof(buf), &read, &ov);
          if (!ok) {
            if (GetLastError() == ERROR_IO_PENDING) {
              if (WaitForSingleObject(readEvt, static_cast<DWORD>(rem)) == WAIT_TIMEOUT) {
                CancelIoEx(pipe, &ov);
                DWORD unused = 0;
                GetOverlappedResult(pipe, &ov, &unused, TRUE);
                break;
              }
              if (!GetOverlappedResult(pipe, &ov, &read, FALSE) || read == 0) break;
            } else {
              break;
            }
          } else if (read == 0) {
            break;
          }
          if (memchr(buf, '\n', read) != nullptr) break;
        }
        CloseHandle(readEvt);
      }
    }
    return true;
  }
  return false;
}

}  // namespace

WallpaperHost* WallpaperHost::s_activeInstance = nullptr;

WallpaperHost::~WallpaperHost() {
  Stop(true);
  ShutdownIpcWorker();
}

bool WallpaperHost::IsRunning() const {
  return m_running && (!m_nativeMode || m_autoStopped || IsNativeProcessAlive());
}

bool WallpaperHost::IsNativeProcessAlive() const {
  return m_nativeProcess != nullptr && WaitForSingleObject(m_nativeProcess, 0) == WAIT_TIMEOUT;
}

void WallpaperHost::EnsureIpcWorker() {
  if (m_ipcThread.joinable()) return;
  m_ipcStop = false;
  m_ipcThread = std::thread([this]() { IpcWorkerLoop(); });
}

void WallpaperHost::ShutdownIpcWorker() {
  if (!m_ipcThread.joinable()) return;
  {
    std::lock_guard<std::mutex> lk(m_ipcMutex);
    m_ipcStop = true;
  }
  m_ipcCv.notify_all();
  m_ipcThread.join();
  ClosePipeHandle(m_nativePipe, m_nativePipeOwnedGen);
}

void WallpaperHost::EnqueueNativeCmd(const std::string& coalesceKey, std::string jsonLine, DWORD connectTimeoutMs) {
  EnsureIpcWorker();
  const uint64_t gen = m_nativeGen.load();
  {
    std::lock_guard<std::mutex> lk(m_ipcMutex);
    if (!coalesceKey.empty()) {
      for (auto it = m_ipcQueue.begin(); it != m_ipcQueue.end();) {
        if (it->kind == NativeIpcTask::Kind::Command && it->generation == gen &&
            it->coalesceKey == coalesceKey) {
          it = m_ipcQueue.erase(it);
        } else {
          ++it;
        }
      }
    }
    NativeIpcTask task;
    task.kind = NativeIpcTask::Kind::Command;
    task.generation = gen;
    task.coalesceKey = coalesceKey;
    task.jsonLine = std::move(jsonLine);
    task.connectTimeoutMs = connectTimeoutMs;
    m_ipcQueue.push_back(std::move(task));
  }
  m_ipcCv.notify_one();
}

void WallpaperHost::IpcWorkerLoop() {
  for (;;) {
    NativeIpcTask task;
    {
      std::unique_lock<std::mutex> lk(m_ipcMutex);
      m_ipcCv.wait(lk, [this]() { return m_ipcStop || !m_ipcQueue.empty(); });
      if (m_ipcQueue.empty()) {
        if (m_ipcStop) break;
        continue;
      }
      task = std::move(m_ipcQueue.front());
      m_ipcQueue.pop_front();
      m_ipcBusy = true;
    }

    if (task.kind == NativeIpcTask::Kind::StopProcess) {
      if (IsHandleAlive(task.proc) && !task.pipeName.empty()) {
        if (m_nativePipe != INVALID_HANDLE_VALUE && m_nativePipeOwnedGen == task.generation) {
          SendPipeJsonLine(m_nativePipe, m_nativePipeOwnedGen, task.generation, task.pipeName,
                           task.proc, nullptr, "{\"cmd\":\"quit\"}\n", 400, 200);
          ClosePipeHandle(m_nativePipe, m_nativePipeOwnedGen);
        } else {
          HANDLE tempPipe = INVALID_HANDLE_VALUE;
          uint64_t tempGen = 0;
          SendPipeJsonLine(tempPipe, tempGen, task.generation, task.pipeName,
                           task.proc, nullptr, "{\"cmd\":\"quit\"}\n", 400, 200);
          ClosePipeHandle(tempPipe, tempGen);
        }
      } else if (m_nativePipe != INVALID_HANDLE_VALUE && m_nativePipeOwnedGen == task.generation) {
        ClosePipeHandle(m_nativePipe, m_nativePipeOwnedGen);
      }

      if (task.proc) {
        if (WaitForSingleObject(task.proc, 1500) == WAIT_TIMEOUT) {
          if (task.job) {
            TerminateJobObject(task.job, 0);
          } else {
            TerminateProcess(task.proc, 0);
          }
          WaitForSingleObject(task.proc, 500);
        }
        CloseHandle(task.proc);
      }
      if (task.job) {
        CloseHandle(task.job);
      }
    } else if (!m_ipcStop && task.generation == m_nativeGen.load()) {
      HANDLE activeProc = nullptr;
      std::wstring activePipeName;
      {
        std::lock_guard<std::mutex> lk(m_ipcMutex);
        if (m_ipcActiveGen == task.generation) {
          activeProc = m_ipcActiveProc;
          activePipeName = m_ipcActivePipeName;
        }
      }
      if (activeProc && !activePipeName.empty()) {
        SendPipeJsonLine(m_nativePipe, m_nativePipeOwnedGen, task.generation, activePipeName,
                         activeProc, &m_nativeGen, task.jsonLine, task.connectTimeoutMs, 0);
      }
    }

    {
      std::lock_guard<std::mutex> lk(m_ipcMutex);
      m_ipcBusy = false;
    }
    m_ipcDoneCv.notify_all();
  }
  ClosePipeHandle(m_nativePipe, m_nativePipeOwnedGen);
}

bool WallpaperHost::StartNative(const fs::path& playerExe,
                                const fs::path& templateDir,
                                const fs::path& characterDir,
                                int fps,
                                bool muted,
                                bool preferDiscreteGpu,
                                HWND studioHwnd) {
  const uint64_t gen = m_nativeGen.fetch_add(1) + 1;
  m_nativePipeName = L"\\\\.\\pipe\\BA_L2D_Player_" + std::to_wstring(GetCurrentProcessId()) +
                     L"_" + std::to_wstring(gen);

  const std::string shittimTheme = ShittimThemeFromPath(characterDir.wstring());
  const bool wantShittim = !shittimTheme.empty();

  std::wstring cmdLine = QuoteWin32Arg(playerExe.wstring());
  if (wantShittim) {
    cmdLine += L" --shittim-theme " + Utf8ToWide(shittimTheme);
    if (!m_shittimDir.empty()) {
      cmdLine += L" --shittim-dir " + QuoteWin32Arg(m_shittimDir.wstring());
    }
    if (!m_devtoolsJsonPath.empty()) {
      cmdLine += L" --devtools-json " + QuoteWin32Arg(m_devtoolsJsonPath.wstring());
    }
    cmdLine += L" --bgm-enabled " + std::wstring(m_shittimBgmEnabled ? L"1" : L"0");
    cmdLine += L" --bgm-track " + QuoteWin32Arg(Utf8ToWide(m_shittimBgmTrack));
    cmdLine += L" --bgm-volume " + Utf8ToWide(nlohmann::json(m_shittimBgmVolume).dump());
    cmdLine += L" --wallpaper";
  } else {
    cmdLine += L" --renderer gpu";
    cmdLine += L" --wallpaper " + QuoteWin32Arg(characterDir.wstring());
  }
  cmdLine += L" --fps " + std::to_wstring(fps);
  cmdLine += L" --muted " + std::wstring(muted ? L"1" : L"0");
  cmdLine += L" --ipc " + QuoteWin32Arg(m_nativePipeName);
  if (!wantShittim && !templateDir.empty()) {
    cmdLine += L" --template-dir " + QuoteWin32Arg(templateDir.wstring());
  }
  if (studioHwnd) {
    cmdLine += L" --studio-hwnd " + std::to_wstring(reinterpret_cast<uintptr_t>(studioHwnd));
  }
  cmdLine += L" --subtitle-mode " + Utf8ToWide(m_shittimSubtitleDisplayMode);
  cmdLine += L" --external-policy";
  if (preferDiscreteGpu) {
    cmdLine += L" --gpu dgpu";
  }

  HANDLE job = CreateJobObjectW(nullptr, nullptr);
  if (job) {
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION jeli{};
    jeli.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(job, JobObjectExtendedLimitInformation, &jeli, sizeof(jeli))) {
      CloseHandle(job);
      job = nullptr;
    }
  }

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  const std::wstring workDir = playerExe.parent_path().wstring();
  BOOL created = CreateProcessW(playerExe.c_str(), cmdLine.data(), nullptr, nullptr, FALSE,
                                CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr,
                                workDir.empty() ? nullptr : workDir.c_str(), &si, &pi);
  if (!created) {
    if (job) CloseHandle(job);
    m_nativePipeName.clear();
    return false;
  }

  if (job && !AssignProcessToJobObject(job, pi.hProcess)) {
    CloseHandle(job);
    job = nullptr;
  }

  ResumeThread(pi.hThread);
  CloseHandle(pi.hThread);

  m_nativeJob = job;
  m_nativeProcess = pi.hProcess;
  m_nativePid = pi.dwProcessId;
  m_nativeExe = playerExe.wstring();
  m_nativeMode = true;
  m_nativeShittimMode = wantShittim;
  m_nativeShittimTheme = shittimTheme;
  m_autoStopped = false;
  m_running = true;
  m_templateDir = templateDir;
  m_charDir = characterDir;
  m_fps = fps;
  m_muted = muted;
  m_autoMuted = false;
  m_lastEffectiveMuted = muted;
  m_preferDiscreteGpu = preferDiscreteGpu;
  m_manualPaused = false;
  m_autoPaused = false;
  m_sessionLocked = false;
  m_lastEffectivePaused = false;
  m_studioHwnd = studioHwnd;
  EnsureIpcWorker();
  {
    std::lock_guard<std::mutex> lk(m_ipcMutex);
    m_ipcActiveGen = gen;
    m_ipcActiveProc = pi.hProcess;
    m_ipcActivePipeName = m_nativePipeName;
  }
  if (wantShittim) {
    const nlohmann::json propsMsg = {
        {"cmd", "setProps"},
        {"props",
         {{"showSubtitles", m_shittimShowSubtitles},
          {"clickFx", m_shittimClickFx},
          {"subtitleDisplayMode", m_shittimSubtitleDisplayMode},
          {"subtitleStyle", m_shittimSubtitleStyle},
          {"bgmTrack", m_shittimBgmTrack},
          {"bgmVolume", m_shittimBgmVolume},
          {"bgmEnabled", m_shittimBgmEnabled}}},
    };
    EnqueueNativeCmd("setProps", propsMsg.dump() + "\n", 2500);
  } else {
    const nlohmann::json propsMsg = {
        {"cmd", "setProps"},
        {"props", {{"subtitleStyle", m_shittimSubtitleStyle}}},
    };
    EnqueueNativeCmd("setProps", propsMsg.dump() + "\n", 2500);
  }
  return true;
}

void WallpaperHost::StopNative(bool waitForExit) {
  const uint64_t prevGen = m_nativeGen.fetch_add(1);
  HANDLE proc = m_nativeProcess;
  HANDLE job = m_nativeJob;
  std::wstring pipeName = std::move(m_nativePipeName);
  m_nativeProcess = nullptr;
  m_nativeJob = nullptr;
  m_nativePid = 0;
  m_nativePipeName.clear();
  m_nativeMode = false;
  m_nativeShittimMode = false;
  m_nativeShittimTheme.clear();

  if (proc || job || !pipeName.empty()) {
    EnsureIpcWorker();
    {
      std::lock_guard<std::mutex> lk(m_ipcMutex);
      m_ipcActiveGen = 0;
      m_ipcActiveProc = nullptr;
      m_ipcActivePipeName.clear();
      for (auto it = m_ipcQueue.begin(); it != m_ipcQueue.end();) {
        if (it->kind == NativeIpcTask::Kind::Command) {
          it = m_ipcQueue.erase(it);
        } else {
          ++it;
        }
      }
      NativeIpcTask stopTask;
      stopTask.kind = NativeIpcTask::Kind::StopProcess;
      stopTask.generation = prevGen;
      stopTask.proc = proc;
      stopTask.job = job;
      stopTask.pipeName = std::move(pipeName);
      m_ipcQueue.push_back(std::move(stopTask));
    }
    m_ipcCv.notify_one();
  } else if (m_ipcThread.joinable()) {
    std::lock_guard<std::mutex> lk(m_ipcMutex);
    m_ipcActiveGen = 0;
    m_ipcActiveProc = nullptr;
    m_ipcActivePipeName.clear();
  }

  if (waitForExit && m_ipcThread.joinable()) {
    std::unique_lock<std::mutex> lk(m_ipcMutex);
    m_ipcDoneCv.wait(lk, [this]() { return !m_ipcBusy && m_ipcQueue.empty(); });
  }
}

bool WallpaperHost::Start(HINSTANCE hInstance,
                          const fs::path& engineProdDir,
                          const fs::path& templateDir,
                          const fs::path& characterDir,
                          int fps,
                          bool muted,
                          bool preferDiscreteGpu,
                          HWND studioHwnd) {
  const std::string shittimTheme = ShittimThemeFromPath(characterDir.wstring());
  const bool wantShittim = !shittimTheme.empty();

  if (m_running && m_nativeMode && !m_autoStopped && !IsNativeProcessAlive()) {
    Stop();
  }
  if (m_running && (m_preferDiscreteGpu != preferDiscreteGpu || m_autoStopped)) {
    Stop();
  }
  if (m_running && m_nativeMode && (m_nativeShittimMode != wantShittim)) {
    Stop();
  }
  if (m_running && !m_nativeMode && wantShittim) {
    Stop();
  }
  if (m_running) {
    m_engineProdDir = engineProdDir;
    m_templateDir = templateDir;
    m_studioHwnd = studioHwnd;
    if (m_nativeMode) {
      if (m_fps != fps) SetFps(fps);
      if (m_muted != muted) SetMuted(muted);
      if (m_nativeShittimMode && wantShittim) {
        if (m_nativeShittimTheme != shittimTheme) {
          m_nativeShittimTheme = shittimTheme;
          m_charDir = characterDir;
          const nlohmann::json msg = {{"cmd", "setShittimTheme"}, {"theme", shittimTheme}};
          EnqueueNativeCmd("setShittimTheme", msg.dump() + "\n", 2500);
        }
        if (IsNativeProcessAlive()) return true;
        Stop();
      } else {
        if (SwitchCharacter(characterDir) && IsNativeProcessAlive()) return true;
        Stop();
      }
    } else {
      m_fps = fps;
      m_muted = muted;
      SwitchCharacter(characterDir);
      SyncPageState();
      return true;
    }
  }

  const std::wstring nativeExe = ResolveNativePlayerExe();
  if (!nativeExe.empty()) {
    m_engineProdDir = engineProdDir;
    return StartNative(nativeExe, templateDir, characterDir, fps, muted, preferDiscreteGpu, studioHwnd);
  }
  if (wantShittim) {
    return false;
  }
  m_nativeMode = false;

  m_engineProdDir = engineProdDir;
  m_templateDir = templateDir;
  m_charDir = characterDir;
  m_fps = fps;
  m_muted = muted;
  m_preferDiscreteGpu = preferDiscreteGpu;
  m_manualPaused = false;
  m_autoPaused = false;
  m_sessionLocked = false;
  m_lastEffectivePaused = false;
  m_studioHwnd = studioHwnd;

  static bool registered = false;
  if (!registered) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.hInstance = hInstance;
    wc.lpszClassName = kWallpaperWndClass;
    wc.lpfnWndProc = &WallpaperHost::WndProcStatic;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);
    registered = true;
  }

  MONITORINFO mi{};
  mi.cbSize = sizeof(mi);
  HMONITOR mon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
  if (GetMonitorInfoW(mon, &mi)) {
    m_monitorRect = mi.rcMonitor;
  } else {
    m_monitorRect = {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
  }

  const int w = m_monitorRect.right - m_monitorRect.left;
  const int h = m_monitorRect.bottom - m_monitorRect.top;

  m_hwnd = CreateWindowExW(
      WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
      kWallpaperWndClass, L"",
      WS_POPUP,
      m_monitorRect.left, m_monitorRect.top, w, h,
      nullptr, nullptr, hInstance, this);
  if (!m_hwnd) return false;

  AttachToDesktop();
  ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);

  WTSRegisterSessionNotification(m_hwnd, NOTIFY_FOR_THIS_SESSION);

  s_activeInstance = this;
  m_mouseHook = SetWindowsHookExW(WH_MOUSE_LL, &WallpaperHost::MouseHookProc, hInstance, 0);
  m_running = true;

  InitWebView();
  return true;
}

void WallpaperHost::Stop(bool waitForExit) {
  m_autoStopped = false;
  m_autoMuted = false;
  if (m_nativeMode || m_nativeProcess || m_nativeJob) {
    m_running = false;
    StopNative(waitForExit);
    return;
  }
  if (waitForExit && m_ipcThread.joinable()) {
    std::unique_lock<std::mutex> lk(m_ipcMutex);
    m_ipcDoneCv.wait(lk, [this]() { return !m_ipcBusy && m_ipcQueue.empty(); });
  }
  if (!m_running && !m_hwnd && !m_controller) return;
  m_running = false;

  if (m_mouseHook) {
    UnhookWindowsHookEx(m_mouseHook);
    m_mouseHook = nullptr;
  }
  if (s_activeInstance == this) s_activeInstance = nullptr;

  if (m_controller) {
    m_controller->Close();
    m_controller.Reset();
  }
  m_webview.Reset();
  m_env.Reset();

  if (m_hwnd) {
    WTSUnRegisterSessionNotification(m_hwnd);
    DestroyWindow(m_hwnd);
    m_hwnd = nullptr;
  }
  m_draggingOnDesktop = false;
}

bool WallpaperHost::SwitchCharacter(const fs::path& characterDir) {
  m_charDir = characterDir;
  if (m_nativeMode) {
    if (!m_running || !IsNativeProcessAlive()) return false;
    const nlohmann::json msg = {{"cmd", "load"}, {"charDir", WideToUtf8(characterDir.wstring())}};
    EnqueueNativeCmd("load", msg.dump() + "\n", 2500);
    return true;
  }
  if (m_webview) {
    m_webview->Navigate(kWallpaperEntry);
  }
  return true;
}

void WallpaperHost::SetManualPaused(bool paused) {
  m_manualPaused = paused;
  if (m_nativeMode) {
    if (m_running && !m_autoStopped) {
      const bool eff = m_manualPaused || m_autoPaused || m_sessionLocked;
      m_lastEffectivePaused = eff;
      const nlohmann::json msg = {{"cmd", "setPaused"}, {"value", eff}};
      EnqueueNativeCmd("setPaused", msg.dump() + "\n", 1500);
    }
    return;
  }
  ApplyEffectivePause();
}

void WallpaperHost::SetMuted(bool muted) {
  m_muted = muted;
  const bool effMuted = m_muted || m_autoMuted;
  m_lastEffectiveMuted = effMuted;
  if (m_nativeMode) {
    if (m_running && !m_autoStopped) {
      const nlohmann::json msg = {{"cmd", "setMuted"}, {"value", effMuted}};
      EnqueueNativeCmd("setMuted", msg.dump() + "\n", 1500);
    }
    return;
  }
  if (m_webview) {
    const std::wstring js = std::wstring(L"window.__baHostSetMuted && window.__baHostSetMuted(") +
                            (effMuted ? L"true" : L"false") + L");";
    m_webview->ExecuteScript(js.c_str(), nullptr);
  }
}

void WallpaperHost::SetPlaybackPolicy(const WallpaperPlaybackPolicy& policy) {
  m_policy = policy;
}

void WallpaperHost::EvaluatePlaybackPolicy(bool displayAsleep, bool sessionLocked) {
  m_displayAsleep = displayAsleep;
  m_sessionLocked = sessionLocked;
  if (!m_running) return;

  auto actionRank = [](const std::string& a) -> int {
    if (a == "stop") return 3;
    if (a == "pause") return 2;
    if (a == "mute") return 1;
    return 0;
  };

  int bestRank = 0;
  if (displayAsleep) {
    bestRank = std::max(bestRank, actionRank(m_policy.displayAsleep));
  }

  SYSTEM_POWER_STATUS sps{};
  if (GetSystemPowerStatus(&sps) && sps.ACLineStatus == 0) {
    bestRank = std::max(bestRank, actionRank(m_policy.onBattery));
  }

  // Classify foreground window on primary monitor
  HWND fg = GetForegroundWindow();
  if (fg && fg != m_hwnd && fg != m_studioHwnd && IsWindowVisible(fg) && !IsIconic(fg)) {
    DWORD fgPid = 0;
    GetWindowThreadProcessId(fg, &fgPid);
    if (fgPid != GetCurrentProcessId()) {
      DWORD cloaked = 0;
      const bool isCloaked = SUCCEEDED(DwmGetWindowAttribute(fg, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked != 0;
      wchar_t clsBuf[128]{};
      GetClassNameW(fg, clsBuf, 128);
      const std::wstring cls(clsBuf);
      const bool isShell = (cls == L"Progman" || cls == L"WorkerW" ||
                            cls == L"Shell_TrayWnd" || cls == L"Shell_SecondaryTrayWnd" ||
                            cls == L"NotifyIconOverflowWindow");
      if (!isCloaked && !isShell) {
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        HMONITOR wpMon = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
        HMONITOR fgMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
        if (fgMon == wpMon && GetMonitorInfoW(wpMon, &mi)) {
          const RECT& monRect = mi.rcMonitor;
          const RECT& workRect = mi.rcWork;
          bool isFullscreen = false;
          bool isMaximized = IsZoomed(fg) != FALSE;
          QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
          if (SUCCEEDED(SHQueryUserNotificationState(&quns)) &&
              quns == QUNS_RUNNING_D3D_FULL_SCREEN) {
            isFullscreen = true;
          }
          RECT r{};
          if (!isFullscreen && GetWindowRect(fg, &r)) {
            RECT inter{};
            if (IntersectRect(&inter, &r, &monRect)) {
              const double monArea = static_cast<double>(monRect.right - monRect.left) *
                                     static_cast<double>(monRect.bottom - monRect.top);
              const double intArea = static_cast<double>(inter.right - inter.left) *
                                     static_cast<double>(inter.bottom - inter.top);
              if (monArea > 0.0 && (intArea / monArea) >= 0.98) {
                isFullscreen = true;
              }
            }
            if (!isFullscreen && !isMaximized && IntersectRect(&inter, &r, &workRect)) {
              const double workArea = static_cast<double>(workRect.right - workRect.left) *
                                      static_cast<double>(workRect.bottom - workRect.top);
              const double intArea = static_cast<double>(inter.right - inter.left) *
                                     static_cast<double>(inter.bottom - inter.top);
              if (workArea > 0.0 && (intArea / workArea) >= 0.95) {
                isMaximized = true;
              }
            }
          }
          if (isFullscreen) {
            bestRank = std::max(bestRank, actionRank(m_policy.otherFullscreen));
          } else if (isMaximized) {
            bestRank = std::max(bestRank, actionRank(m_policy.otherMaximized));
          } else {
            bestRank = std::max(bestRank, actionRank(m_policy.otherFocused));
          }
        }
      }
    }
  }

  const int audioRank = actionRank(m_policy.otherPlayingAudio);
  if (audioRank > bestRank) {
    const ULONGLONG now = GetTickCount64();
    const bool playingNow = IsOtherAppPlayingAudio(GetCurrentProcessId(), m_nativePid);
    if (playingNow) {
      m_lastOtherAudioTick = now;
    }
    if (playingNow || (m_lastOtherAudioTick != 0 && (now - m_lastOtherAudioTick) < 1500)) {
      bestRank = std::max(bestRank, audioRank);
    }
  }

  if (m_nativeMode) {
    if (bestRank >= 3) {
      if (!m_autoStopped) {
        const bool wasShittim = m_nativeShittimMode;
        const std::string wasTheme = m_nativeShittimTheme;
        StopNative();
        m_nativeMode = true;
        m_nativeShittimMode = wasShittim;
        m_nativeShittimTheme = wasTheme;
        m_autoStopped = true;
      }
      return;
    }
    if (m_autoStopped) {
      const bool prevManualPaused = m_manualPaused;
      const bool prevMuted = m_muted;
      const std::wstring exe = m_nativeExe.empty() ? ResolveNativePlayerExe() : m_nativeExe;
      if (!exe.empty() && StartNative(exe, m_templateDir, m_charDir, m_fps, prevMuted || (bestRank == 1),
                                      m_preferDiscreteGpu, m_studioHwnd)) {
        m_manualPaused = prevManualPaused;
        m_muted = prevMuted;
        m_autoStopped = false;
        m_lastEffectivePaused = false;
        m_lastEffectiveMuted = prevMuted || (bestRank == 1);
      } else {
        return;
      }
    }
    if (!IsNativeProcessAlive()) return;
    m_autoPaused = (bestRank == 2);
    m_autoMuted = (bestRank == 1);
    const bool effPaused = m_manualPaused || m_autoPaused || m_sessionLocked;
    const bool effMuted = m_muted || m_autoMuted;
    if (effPaused != m_lastEffectivePaused) {
      m_lastEffectivePaused = effPaused;
      const nlohmann::json msg = {{"cmd", "setPaused"}, {"value", effPaused}};
      EnqueueNativeCmd("setPaused", msg.dump() + "\n", 1500);
    }
    if (effMuted != m_lastEffectiveMuted) {
      m_lastEffectiveMuted = effMuted;
      const nlohmann::json msg = {{"cmd", "setMuted"}, {"value", effMuted}};
      EnqueueNativeCmd("setMuted", msg.dump() + "\n", 1500);
    }
    return;
  }

  // WebView2 fallback mode
  m_autoPaused = (bestRank >= 2);
  m_autoMuted = (bestRank == 1);
  ApplyEffectivePause();
  const bool effMuted = m_muted || m_autoMuted;
  if (effMuted != m_lastEffectiveMuted) {
    m_lastEffectiveMuted = effMuted;
    if (m_webview) {
      const std::wstring js = std::wstring(L"window.__baHostSetMuted && window.__baHostSetMuted(") +
                              (effMuted ? L"true" : L"false") + L");";
      m_webview->ExecuteScript(js.c_str(), nullptr);
    }
  }
}

void WallpaperHost::SetFps(int fps) {
  m_fps = fps;
  if (m_nativeMode) {
    if (m_running) {
      const nlohmann::json msg = {{"cmd", "setFps"}, {"value", m_fps}};
      EnqueueNativeCmd("setFps", msg.dump() + "\n", 1500);
    }
    return;
  }
  if (m_webview) {
    const std::wstring js = L"window.__baHostSetFps && window.__baHostSetFps(" +
                            std::to_wstring(m_fps) + L");";
    m_webview->ExecuteScript(js.c_str(), nullptr);
  }
}

void WallpaperHost::SetShittimPaths(const fs::path& shittimDir, const fs::path& devtoolsJsonPath) {
  m_shittimDir = shittimDir;
  m_devtoolsJsonPath = devtoolsJsonPath;
}

void WallpaperHost::ReloadShittimDevtools(const fs::path& devtoolsJsonPath) {
  if (!devtoolsJsonPath.empty()) {
    m_devtoolsJsonPath = devtoolsJsonPath;
  }
  if (m_running && m_nativeMode && m_nativeShittimMode && !m_autoStopped) {
    nlohmann::json msg = {{"cmd", "reloadDevtools"}};
    if (!m_devtoolsJsonPath.empty()) {
      msg["path"] = WideToUtf8(m_devtoolsJsonPath.wstring());
    }
    EnqueueNativeCmd("reloadDevtools", msg.dump() + "\n", 2000);
  }
}

void WallpaperHost::SetShittimProps(bool showSubtitles,
                                    bool clickFx,
                                    const std::string& subtitleDisplayMode,
                                    const std::string& subtitleStyle,
                                    const std::string& bgmTrack,
                                    float bgmVolume,
                                    bool bgmEnabled) {
  (void)subtitleStyle;
  m_shittimShowSubtitles = showSubtitles;
  m_shittimClickFx = clickFx;
  m_shittimSubtitleDisplayMode = (subtitleDisplayMode == "memorial") ? "memorial" : "bubble";
  m_shittimSubtitleStyle = "comic";
  m_shittimBgmTrack = bgmTrack.empty() ? "aoharu" : bgmTrack;
  m_shittimBgmVolume = std::clamp(bgmVolume, 0.0f, 1.0f);
  m_shittimBgmEnabled = bgmEnabled;
  if (m_running && m_nativeMode && !m_autoStopped) {
    nlohmann::json props = {
        {"subtitleStyle", m_shittimSubtitleStyle},
    };
    if (m_nativeShittimMode) {
      props["subtitleDisplayMode"] = m_shittimSubtitleDisplayMode;
      props["showSubtitles"] = m_shittimShowSubtitles;
      props["clickFx"] = m_shittimClickFx;
      props["bgmTrack"] = m_shittimBgmTrack;
      props["bgmVolume"] = m_shittimBgmVolume;
      props["bgmEnabled"] = m_shittimBgmEnabled;
    } else {
      const auto charOverrides = LoadCharacterPropertyOverrides(MakeCharacterKey(m_charDir));
      if (!charOverrides.contains("subtitle_display_mode")) {
        props["subtitleDisplayMode"] = m_shittimSubtitleDisplayMode;
      }
    }
    const nlohmann::json msg = {{"cmd", "setProps"}, {"props", std::move(props)}};
    EnqueueNativeCmd("setProps", msg.dump() + "\n", 1500);
  }
}

void WallpaperHost::applyUserProperties(const std::string& jsonPayload) {
  if (jsonPayload.empty()) return;
  if (m_nativeMode) {
    if (!m_running) return;
    nlohmann::json props = nlohmann::json::parse(jsonPayload, nullptr, false);
    if (!props.is_discarded() && props.is_object()) {
      const nlohmann::json msg = {{"cmd", "setProps"}, {"props", std::move(props)}};
      EnqueueNativeCmd("setProps", msg.dump() + "\n", 1500);
    }
    return;
  }
  if (!m_webview) return;
  nlohmann::json parsed = nlohmann::json::parse(jsonPayload, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) return;
  const std::wstring js = L"window.__baHostApplyProps && window.__baHostApplyProps(" +
                          Utf8ToWide(parsed.dump()) + L");";
  m_webview->ExecuteScript(js.c_str(), nullptr);
}

bool WallpaperHost::AttachToDesktop() {
  HWND progman = FindWindowW(L"Progman", nullptr);
  if (!progman) return false;

  DWORD_PTR result = 0;
  SendMessageTimeoutW(progman, 0x052C, 0x0D, 0x01, SMTO_NORMAL, 1000, &result);
  SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &result);

  const int w = m_monitorRect.right - m_monitorRect.left;
  const int h = m_monitorRect.bottom - m_monitorRect.top;

  // Win 11 24H2+: SHELLDLL_DefView (and optional WorkerW) are direct children of Progman.
  HWND defView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
  if (defView) {
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    SetParent(m_hwnd, progman);
    SetWindowPos(m_hwnd, defView, 0, 0, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    return true;
  }

  // Legacy Win 10 / pre-24H2 Win 11: top-level WorkerW behind SHELLDLL_DefView.
  HWND worker = FindLegacyWorkerW();
  if (worker) {
    SetWindowLongPtrW(m_hwnd, GWL_STYLE, WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS);
    SetParent(m_hwnd, worker);
    SetWindowPos(m_hwnd, HWND_TOP, 0, 0, w, h, SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    return true;
  }

  return false;
}

void WallpaperHost::InitWebView() {
  const std::wstring userDataDir = GetUserDataDir(m_preferDiscreteGpu);
  ComPtr<ICoreWebView2EnvironmentOptions> envOpts;
  if (m_preferDiscreteGpu) {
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
            if (FAILED(hr) || !env || !m_running) return hr;
            m_env = env;
            return env->CreateCoreWebView2Controller(
                m_hwnd,
                Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                    [this](HRESULT chr, ICoreWebView2Controller* controller) -> HRESULT {
                      if (FAILED(chr) || !controller || !m_running) return chr;
                      m_controller = controller;
                      controller->get_CoreWebView2(&m_webview);
                      RECT rc{};
                      GetClientRect(m_hwnd, &rc);
                      controller->put_Bounds(rc);
                      controller->put_IsVisible(TRUE);
                      ConfigureWebView();
                      m_webview->Navigate(kWallpaperEntry);
                      return S_OK;
                    })
                    .Get());
          })
          .Get());
}

void WallpaperHost::ConfigureWebView() {
  if (!m_webview) return;

  m_webview->AddWebResourceRequestedFilter(L"https://ba-wallpaper.local/*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);

  EventRegistrationToken tok{};
  m_webview->add_WebResourceRequested(
      Callback<ICoreWebView2WebResourceRequestedEventHandler>(
          [this](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
            HandleWebResourceRequested(args);
            return S_OK;
          })
          .Get(),
      &tok);

  const wchar_t* gpuScript = m_preferDiscreteGpu
                                 ? L"window.__baGpuPreference = 'high-performance';"
                                 : L"window.__baGpuPreference = 'low-power';";
  m_webview->AddScriptToExecuteOnDocumentCreated(gpuScript, nullptr);
  m_webview->AddScriptToExecuteOnDocumentCreated(kHostInitScript, nullptr);

  m_webview->add_NavigationCompleted(
      Callback<ICoreWebView2NavigationCompletedEventHandler>(
          [this](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) -> HRESULT {
            SyncPageState();
            return S_OK;
          })
          .Get(),
      &tok);
}

void WallpaperHost::HandleWebResourceRequested(ICoreWebView2WebResourceRequestedEventArgs* args) {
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

  if (!uri.starts_with(kWallpaperOrigin)) return;
  std::wstring_view tail(uri);
  tail.remove_prefix(wcslen(kWallpaperOrigin));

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

  const fs::path baseDir = IsEngineAsset(rel) ? m_engineProdDir : m_charDir;
  const fs::path filePath = (baseDir / fs::path(rel)).lexically_normal();
  std::error_code ec;
  const fs::path canonBase = fs::weakly_canonical(baseDir, ec);
  const fs::path canonFile = fs::weakly_canonical(filePath, ec);
  std::wstring baseStr = ToLowerWide((ec ? baseDir.lexically_normal() : canonBase).wstring());
  std::wstring fileStr = ToLowerWide((ec ? filePath : canonFile).wstring());
  if (!baseStr.empty() && baseStr.back() != L'\\' && baseStr.back() != L'/') baseStr.push_back(L'\\');
  if (fileStr.size() <= baseStr.size() || !fileStr.starts_with(baseStr)) {
    respondStatus(403, L"Forbidden");
    return;
  }
  if (!fs::is_regular_file(filePath, ec)) {
    respondStatus(404, L"Not Found");
    return;
  }

  ComPtr<IStream> stream;
  if (FAILED(SHCreateStreamOnFileEx(filePath.c_str(), STGM_READ | STGM_SHARE_DENY_WRITE,
                                    FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &stream))) {
    respondStatus(404, L"Not Found");
    return;
  }

  const std::wstring headers = std::wstring(L"Content-Type: ") + MimeForPath(filePath) +
                               L"\r\nAccess-Control-Allow-Origin: *\r\nCache-Control: no-store";
  ComPtr<ICoreWebView2WebResourceResponse> resp;
  if (SUCCEEDED(m_env->CreateWebResourceResponse(stream.Get(), 200, L"OK", headers.c_str(), &resp))) {
    args->put_Response(resp.Get());
  }
}

void WallpaperHost::SyncPageState() {
  if (!m_webview) return;
  m_lastEffectivePaused = IsEffectivelyPaused();
  const std::wstring js =
      L"window.__baHostSetFps && window.__baHostSetFps(" + std::to_wstring(m_fps) + L");" +
      L"window.__baHostSetMuted && window.__baHostSetMuted(" + (m_muted ? L"true" : L"false") + L");" +
      L"window.__baHostSetPaused && window.__baHostSetPaused(" + (m_lastEffectivePaused ? L"true" : L"false") + L");";
  m_webview->ExecuteScript(js.c_str(), nullptr);

  const auto props = LoadProjectProperties(m_charDir, m_templateDir);
  if (!props.empty()) {
    applyUserProperties(BuildWePropertiesPayload(props).dump());
  }
}

void WallpaperHost::ApplyEffectivePause() {
  const bool eff = IsEffectivelyPaused();
  if (eff == m_lastEffectivePaused) return;
  m_lastEffectivePaused = eff;
  if (m_webview) {
    const std::wstring js = std::wstring(L"window.__baHostSetPaused && window.__baHostSetPaused(") +
                            (eff ? L"true" : L"false") + L");";
    m_webview->ExecuteScript(js.c_str(), nullptr);
  }
}

bool WallpaperHost::IsPointOnDesktop(POINT pt) const {
  HWND hit = WindowFromPoint(pt);
  if (!hit) return false;
  if (hit == m_hwnd || IsChild(m_hwnd, hit)) return true;
  const std::wstring cls = GetWndClass(hit);
  return cls == L"SysListView32" || cls == L"SHELLDLL_DefView" ||
         cls == L"Progman" || cls == L"WorkerW";
}

void WallpaperHost::HandleMouseMessage(WPARAM wp, int screenX, int screenY) {
  if (!m_webview || IsEffectivelyPaused()) return;
  const POINT pt{screenX, screenY};
  const int lx = screenX - m_monitorRect.left;
  const int ly = screenY - m_monitorRect.top;

  const wchar_t* type = nullptr;
  int buttons = 0;

  if (wp == WM_LBUTTONDOWN) {
    if (!IsPointOnDesktop(pt)) return;
    m_draggingOnDesktop = true;
    type = L"pointerdown";
    buttons = 1;
  } else if (wp == WM_LBUTTONUP) {
    if (!m_draggingOnDesktop && !IsPointOnDesktop(pt)) return;
    m_draggingOnDesktop = false;
    type = L"pointerup";
    buttons = 0;
  } else if (wp == WM_MOUSEMOVE) {
    if (!m_draggingOnDesktop && !IsPointOnDesktop(pt)) return;
    type = L"pointermove";
    buttons = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) ? 1 : 0;
  } else {
    return;
  }

  const std::wstring js = std::wstring(L"window.__baHostPointer && window.__baHostPointer('") +
                          type + L"'," + std::to_wstring(lx) + L"," + std::to_wstring(ly) +
                          L"," + std::to_wstring(buttons) + L");";
  m_webview->ExecuteScript(js.c_str(), nullptr);
}

LRESULT CALLBACK WallpaperHost::MouseHookProc(int nCode, WPARAM wp, LPARAM lp) {
  if (nCode == HC_ACTION && s_activeInstance && s_activeInstance->m_running &&
      !s_activeInstance->IsEffectivelyPaused()) {
    if (wp == WM_LBUTTONDOWN || wp == WM_LBUTTONUP || wp == WM_MOUSEMOVE) {
      const auto* ms = reinterpret_cast<MSLLHOOKSTRUCT*>(lp);
      bool send = true;
      if (wp == WM_MOUSEMOVE) {
        const ULONGLONG now = GetTickCount64();
        if (now - s_activeInstance->m_lastMoveTick < 16) send = false;
        else s_activeInstance->m_lastMoveTick = now;
      }
      if (send && s_activeInstance->m_hwnd) {
        PostMessageW(s_activeInstance->m_hwnd, WM_APP_MOUSE, wp, MAKELPARAM(ms->pt.x, ms->pt.y));
      }
    }
  }
  return CallNextHookEx(nullptr, nCode, wp, lp);
}

LRESULT CALLBACK WallpaperHost::WndProcStatic(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  WallpaperHost* self = nullptr;
  if (msg == WM_NCCREATE) {
    self = static_cast<WallpaperHost*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    self->m_hwnd = hwnd;
  } else {
    self = reinterpret_cast<WallpaperHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
  }
  return self ? self->WndProc(hwnd, msg, wp, lp) : DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT WallpaperHost::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
    case WM_APP_MOUSE:
      HandleMouseMessage(wp, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
      return 0;

    case WM_WTSSESSION_CHANGE:
      if (wp == WTS_SESSION_LOCK) {
        m_sessionLocked = true;
        ApplyEffectivePause();
      } else if (wp == WTS_SESSION_UNLOCK) {
        m_sessionLocked = false;
        ApplyEffectivePause();
      }
      return 0;

    case WM_SIZE:
      if (m_controller) {
        RECT rc{};
        GetClientRect(hwnd, &rc);
        m_controller->put_Bounds(rc);
      }
      return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}
