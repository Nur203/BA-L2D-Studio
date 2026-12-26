#include "gfx/ShittimWallpaperRunner.h"

#include "audio/AudioEngine.h"
#include "core/CharacterConfig.h"
#include "gfx/ClassroomSceneD3D11.h"
#include "gfx/ClickFxD3D11.h"
#include "gfx/D3D11Context.h"
#include "gfx/SubtitleRendererD3D11.h"
#include "ipc/PipeServer.h"
#include "win/WallpaperHost.h"

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <mmsystem.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace ba {
namespace {

constexpr UINT kWmAppIpcWake = WM_APP + 2;
constexpr float kDismissDragThresholdPx = 8.0f;

std::filesystem::path getExeDir() {
    wchar_t buf[MAX_PATH]{};
    const DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0) return std::filesystem::current_path();
    return std::filesystem::path(buf).parent_path();
}

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

bool isPlanaTheme(const std::string& theme) {
    return toLowerAscii(theme) == "plana";
}

bool pointInRect(float px, float py, float rx, float ry, float rw, float rh) {
    return px >= rx && px <= (rx + rw) && py >= ry && py <= (ry + rh);
}

std::vector<std::string> splitSubtitleLines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        const size_t nl = text.find('\n', start);
        std::string line = (nl == std::string::npos) ? text.substr(start) : text.substr(start, nl - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(std::move(line));
        if (nl == std::string::npos) break;
        start = nl + 1;
    }
    return lines;
}

double nowQpcSec(int64_t qpcFreq) {
    LARGE_INTEGER li{};
    QueryPerformanceCounter(&li);
    return (qpcFreq > 0) ? (static_cast<double>(li.QuadPart) / static_cast<double>(qpcFreq)) : 0.0;
}

HANDLE createHighResTimer() {
    HANDLE t = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!t) t = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    return t;
}

struct ScopedTimerPeriod {
    ScopedTimerPeriod() { timeBeginPeriod(1); }
    ~ScopedTimerPeriod() { timeEndPeriod(1); }
    ScopedTimerPeriod(const ScopedTimerPeriod&) = delete;
    ScopedTimerPeriod& operator=(const ScopedTimerPeriod&) = delete;
};

void paceFrame(HANDLE timer,
               HANDLE wakeEvent,
               int64_t& nextFrameQpc,
               int64_t qpcFreq,
               int targetFps,
               const std::function<void()>& onPump,
               const std::function<bool()>& shouldAbort) {
    if (targetFps <= 0 || qpcFreq <= 0) {
        nextFrameQpc = 0;
        return;
    }
    const int64_t intervalQpc = std::max<int64_t>(1, qpcFreq / targetFps);
    LARGE_INTEGER nowLi{};
    QueryPerformanceCounter(&nowLi);
    if (nextFrameQpc == 0 || (nowLi.QuadPart - nextFrameQpc) > intervalQpc * 2) {
        nextFrameQpc = nowLi.QuadPart + intervalQpc;
    } else {
        nextFrameQpc += intervalQpc;
    }
    if (nextFrameQpc - nowLi.QuadPart <= 0) return;

    for (;;) {
        if (shouldAbort && shouldAbort()) return;
        QueryPerformanceCounter(&nowLi);
        const int64_t remQpc = nextFrameQpc - nowLi.QuadPart;
        if (remQpc <= 0) break;
        const double remMs = (static_cast<double>(remQpc) * 1000.0) / static_cast<double>(qpcFreq);
        if (timer && remMs > 1.5) {
            LARGE_INTEGER due{};
            due.QuadPart = -static_cast<LONGLONG>((remMs - 1.0) * 10000.0);
            if (due.QuadPart < 0 && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
                HANDLE waits[2] = {timer, wakeEvent};
                const DWORD nWaits = wakeEvent ? 2u : 1u;
                const DWORD w = MsgWaitForMultipleObjectsEx(
                    nWaits, waits, static_cast<DWORD>(remMs + 2.0), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
                if (w == WAIT_OBJECT_0 + nWaits || (wakeEvent && w == WAIT_OBJECT_0 + 1)) {
                    if (onPump) onPump();
                    if (shouldAbort && shouldAbort()) return;
                }
                continue;
            }
        }
        SwitchToThread();
    }
}

void pumpWin32Messages() {
    MSG msg{};
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

struct ShittimSession {
    D3D11Context gfx;
    ClassroomSceneD3D11 scene;
    AudioEngine audio;
    SubtitleRendererD3D11 subtitleRenderer;
    ClickFxD3D11 clickFx;

    std::filesystem::path shittimDir;
    std::filesystem::path devtoolsJsonPath;
    bool isPlana = false;
    int targetFps = 30;
    bool vsync = true;
    bool muted = false;
    bool voiceMuted = false;
    float voiceVolume = 0.85f;
    float bgmVolume = 0.35f;
    bool bgmEnabled = true;
    std::string activeBgmTrackId = "aoharu";
    bool showSubtitles = true;
    bool clickFxEnabled = true;
    bool manualPaused = false;
    bool effectivePaused = false;
    bool wasPaused = false;
    double pausedAtSec = 0.0;
    bool running = true;

    // Close-up outside-hitbox quick click dismiss tracking
    bool pointerDown = false;
    bool dismissCandidate = false;
    float downX = 0.0f;
    float downY = 0.0f;

    // Expression reset + subtitle overlay state
    bool pendingExprResetOnVoiceEnd = false;
    std::string activeSubtitleText;
    std::string activeSpeaker;
    std::string activeVoiceFile;
    std::vector<std::string> subtitleLines;
    std::string subtitleDisplayMode = "bubble"; // "bubble" or "memorial"
    std::string subtitleStyleMode = "comic";    // "comic" or "clean"
    bool subtitleTargetVisible = false;
    float subtitleFade = 0.0f;
    double subtitleHideAtSec = 0.0;
    SubtitleStyleConfig subtitleStyle{};
    HWND activeHwnd = nullptr;

    int64_t qpcFreq = 0;

    float queryDpiScale(float vpH) const {
        if (activeHwnd) {
            using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
            static const auto pGetDpiForWindow = reinterpret_cast<GetDpiForWindowFn>(
                GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
            if (pGetDpiForWindow) {
                const UINT dpi = pGetDpiForWindow(activeHwnd);
                if (dpi >= 48 && dpi <= 480) {
                    return std::clamp(static_cast<float>(dpi) / 96.0f, 0.75f, 3.0f);
                }
            }
        }
        return std::clamp(vpH / 1080.0f, 0.75f, 2.0f);
    }

    bool init(HWND hwnd, uint32_t width, uint32_t height, const ShittimRunnerOptions& opts) {
        activeHwnd = hwnd;
        LARGE_INTEGER freqLi{};
        QueryPerformanceFrequency(&freqLi);
        qpcFreq = freqLi.QuadPart;

        shittimDir = opts.shittimDir;
        devtoolsJsonPath = opts.devtoolsJsonPath;
        isPlana = isPlanaTheme(opts.theme);
        targetFps = std::clamp(opts.targetFps, 0, 240);
        vsync = opts.vsync;
        muted = opts.muted;
        showSubtitles = opts.showSubtitles;
        clickFxEnabled = opts.clickFxEnabled;
        subtitleDisplayMode = (opts.subtitleDisplayMode == "memorial") ? "memorial" : "bubble";
        subtitleStyleMode = (opts.subtitleStyle == "clean" || opts.subtitleStyle == "pill") ? "clean" : "comic";
        bgmEnabled = opts.bgmEnabled;
        bgmVolume = std::isfinite(opts.bgmVolume) ? std::clamp(opts.bgmVolume, 0.0f, 1.0f) : 0.35f;
        activeBgmTrackId = opts.bgmTrack.empty() ? "aoharu" : opts.bgmTrack;

        if (!gfx.init(hwnd, width, height, opts.gpuPref)) {
            std::fprintf(stderr, "[Shittim] D3D11Context::init failed\n");
            return false;
        }

        const std::filesystem::path exeDir = getExeDir();
        const std::filesystem::path spineShader = exeDir / "shaders" / "spine_d3d11.hlsl";
        const std::filesystem::path clickShader = exeDir / "shaders" / "click_fx_d3d11.hlsl";

        if (!scene.Init(gfx.device(), shittimDir, spineShader)) {
            std::fprintf(stderr, "[Shittim] ClassroomSceneD3D11::Init failed\n");
            return false;
        }
        scene.SetStageCenterNorm(0.50f);
        scene.Resize(gfx.width(), gfx.height());
        scene.LoadDevToolsConfig(devtoolsJsonPath);

        if (!scene.LoadTheme(isPlana)) {
            std::fprintf(stderr, "[Shittim] ClassroomSceneD3D11::LoadTheme(%s) failed: %s\n",
                         isPlana ? "plana" : "arona", scene.StatusSummary().c_str());
            return false;
        }

        subtitleRenderer.init(gfx.device());
        clickFx.init(gfx.device(), gfx.width(), gfx.height(), clickShader);
        clickFx.setEnabled(clickFxEnabled);

        audio.init();
        syncAudioFromFraming();
        audio.setVolume(bgmEnabled ? bgmVolume : 0.0f);
        audio.setMuted(muted);
        if (bgmEnabled) {
            const std::filesystem::path bgm = scene.ResolveBgmTrack(activeBgmTrackId);
            if (!bgm.empty()) {
                audio.playBgm(bgm, true);
            }
        }

        syncIdleScheduler();
        return true;
    }

    void shutdown() {
        audio.shutdown();
        clickFx.shutdown();
        subtitleRenderer.shutdown();
        scene.Shutdown();
        gfx.shutdown();
    }

    void syncAudioFromFraming() {
        const auto& f = scene.GetFramingConfig();
        voiceVolume = std::clamp(f.voiceVolume, 0.0f, 1.0f);
        voiceMuted = f.voiceMuted;
        audio.setVoiceVolume(voiceMuted ? 0.0f : voiceVolume);
    }

    void syncIdleScheduler() {
        if (effectivePaused || muted || voiceMuted) {
            scene.CancelIdleVoiceScheduler();
        } else if (!scene.IsCloseUpActive()) {
            scene.ScheduleClassroomIdleVoices();
        }
    }

    void clearSubtitle(bool immediate = false) {
        subtitleTargetVisible = false;
        if (immediate) {
            subtitleFade = 0.0f;
            activeSubtitleText.clear();
            activeSpeaker.clear();
            activeVoiceFile.clear();
            subtitleLines.clear();
        }
    }

    void handleReaction(const ClassroomTalkReaction& rx) {
        if (!rx.voiceFile.empty() && !muted && !voiceMuted) {
            audio.playVoice(rx.voiceFile);
            scene.StartVoiceLipSync(rx.voiceFile);
        }
        if (rx.clearExprAfter) {
            pendingExprResetOnVoiceEnd = true;
        }
        if (showSubtitles && !rx.subtitle.empty()) {
            subtitleLines = splitSubtitleLines(rx.subtitle);
            if (!subtitleLines.empty()) {
                activeSubtitleText = rx.subtitle;
                const std::string voiceBase = !rx.voiceFilename.empty()
                                                  ? std::filesystem::path(rx.voiceFilename).filename().string()
                                                  : (!rx.voiceFile.empty() ? rx.voiceFile.filename().string() : std::string{});
                activeVoiceFile = voiceBase;
                if (!rx.speaker.empty()) {
                    activeSpeaker = rx.speaker;
                } else {
                    const std::string vLow = toLowerAscii(voiceBase);
                    if (vLow.rfind("plana", 0) == 0 || vLow.rfind("np0035", 0) == 0) {
                        activeSpeaker = "Plana";
                    } else if (vLow.rfind("arona", 0) == 0) {
                        activeSpeaker = "Arona";
                    } else {
                        activeSpeaker = isPlana ? "Plana" : "Arona";
                    }
                }
                subtitleFade = 0.0f;
                subtitleTargetVisible = true;
                const float dur = audio.voiceDurationMs() > 100.0f
                                      ? (audio.voiceDurationMs() * 0.001f + 0.35f)
                                      : rx.durationSec;
                subtitleHideAtSec = nowQpcSec(qpcFreq) + static_cast<double>(std::max(1.0f, dur));
            }
        }
    }

    void onPointerDown(float x, float y, double tsSec) {
        pointerDown = true;
        downX = x;
        downY = y;
        dismissCandidate = false;

        if (scene.IsCloseUpInteractive()) {
            const auto hb = scene.GetCloseUpHitboxes();
            const bool inPat = hb.valid && pointInRect(x, y, hb.patX, hb.patY, hb.patW, hb.patH);
            const bool inTalk = hb.valid && pointInRect(x, y, hb.talkX, hb.talkY, hb.talkW, hb.talkH);
            if (!inPat && !inTalk) {
                dismissCandidate = true;
            }
        }

        if (auto rx = scene.OnPointerDown(x, y)) {
            handleReaction(*rx);
        }
        if (clickFxEnabled) {
            clickFx.onPointerDown(x, y, 1u, tsSec);
        }
    }

    void onPointerMove(float x, float y, bool leftDown, double tsSec) {
        if (dismissCandidate) {
            const float dx = x - downX;
            const float dy = y - downY;
            if ((dx * dx + dy * dy) >= (kDismissDragThresholdPx * kDismissDragThresholdPx)) {
                dismissCandidate = false;
            }
        }
        scene.OnPointerMove(x, y);
        if (clickFxEnabled && (leftDown || pointerDown)) {
            clickFx.onPointerMove(x, y, 1u, tsSec);
        }
    }

    void onPointerUp(float x, float y, double tsSec) {
        const bool shouldDismiss = dismissCandidate && scene.IsCloseUpInteractive();
        pointerDown = false;
        dismissCandidate = false;

        if (shouldDismiss) {
            scene.CancelPointerInteraction();
            audio.stopVoice();
            clearSubtitle(false);
            pendingExprResetOnVoiceEnd = false;
            scene.DismissCloseUp();
        } else if (auto rx = scene.OnPointerUp(x, y)) {
            handleReaction(*rx);
        }
        if (clickFxEnabled) {
            clickFx.onPointerUp(1u, tsSec);
        }
    }

    void onPointerCancel() {
        pointerDown = false;
        dismissCandidate = false;
        scene.CancelPointerInteraction();
        clickFx.clearPointers();
    }

    void setEffectivePaused(bool paused) {
        if (effectivePaused == paused) return;
        effectivePaused = paused;
        audio.setPaused(paused);
        clickFx.setPaused(paused);
        if (paused) {
            onPointerCancel();
            pausedAtSec = nowQpcSec(qpcFreq);
        } else {
            if (pausedAtSec > 0.0) {
                const double pauseDur = std::max(0.0, nowQpcSec(qpcFreq) - pausedAtSec);
                if (subtitleTargetVisible) {
                    subtitleHideAtSec += pauseDur;
                }
                pausedAtSec = 0.0;
            }
            wasPaused = true;
        }
    }

    void onResize(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0) return;
        gfx.resize(w, h);
        scene.Resize(gfx.width(), gfx.height());
        clickFx.resize(gfx.width(), gfx.height());
    }

    bool switchTheme(const std::string& nextTheme) {
        const bool nextPlana = isPlanaTheme(nextTheme);
        if (nextPlana == isPlana && scene.IsLoaded()) return true;
        onPointerCancel();
        audio.stopVoice();
        clearSubtitle(true);
        pendingExprResetOnVoiceEnd = false;
        isPlana = nextPlana;
        const bool ok = scene.LoadTheme(isPlana);
        if (ok) {
            syncAudioFromFraming();
            syncIdleScheduler();
        }
        return ok;
    }

    bool reloadDevtools(const std::filesystem::path& pathOverride) {
        if (!pathOverride.empty()) {
            devtoolsJsonPath = pathOverride;
        }
        const bool loaded = scene.LoadDevToolsConfig(devtoolsJsonPath);
        syncAudioFromFraming();
        syncIdleScheduler();
        return loaded;
    }

    nlohmann::json handleIpcCommand(const nlohmann::json& msg, WallpaperHost* host) {
        const std::string cmd = msg.value("cmd", "");
        if (cmd == "status") {
            return {
                {"ok", true},
                {"cmd", "status"},
                {"pid", GetCurrentProcessId()},
                {"mode", "shittim"},
                {"theme", isPlana ? "plana" : "arona"},
                {"loaded", scene.IsLoaded()},
                {"closeUp", scene.IsCloseUpActive()},
                {"paused", effectivePaused},
                {"muted", muted},
                {"fpsTarget", targetFps},
                {"showSubtitles", showSubtitles},
                {"subtitleDisplayMode", subtitleDisplayMode},
                {"subtitleStyle", subtitleStyleMode},
                {"clickFx", clickFxEnabled},
                {"bgmEnabled", bgmEnabled},
                {"bgmTrack", activeBgmTrackId},
                {"bgmVolume", bgmVolume},
                {"voiceVolume", voiceVolume},
                {"attachMode", host ? host->attachModeName() : "Windowed"}
            };
        }
        if (cmd == "setPaused") {
            const bool val = msg.value("value", false);
            manualPaused = val;
            if (host) {
                host->setManualPaused(val);
            } else {
                setEffectivePaused(val);
            }
            return {{"ok", true}, {"cmd", "setPaused"}, {"value", effectivePaused}};
        }
        if (cmd == "setMuted") {
            muted = msg.value("value", false);
            audio.setMuted(muted);
            if (muted) audio.stopVoice();
            syncIdleScheduler();
            return {{"ok", true}, {"cmd", "setMuted"}, {"value", audio.isMuted()}};
        }
        if (cmd == "setFps") {
            targetFps = std::clamp(msg.value("value", 30), 0, 240);
            if (host) host->setTargetFpsHint(targetFps);
            return {{"ok", true}, {"cmd", "setFps"}, {"value", targetFps}};
        }
        if (cmd == "setProps") {
            const nlohmann::json& p = (msg.contains("props") && msg["props"].is_object()) ? msg["props"] : msg;
            if (auto it = p.find("showSubtitles"); it != p.end() && it->is_boolean()) {
                showSubtitles = it->get<bool>();
                if (!showSubtitles) clearSubtitle(true);
            }
            if (auto it = p.find("clickFx"); it != p.end() && it->is_boolean()) {
                clickFxEnabled = it->get<bool>();
                clickFx.setEnabled(clickFxEnabled);
            }
            if (auto it = p.find("voiceVolume"); it != p.end() && it->is_number()) {
                voiceVolume = std::clamp(it->get<float>(), 0.0f, 1.0f);
                audio.setVoiceVolume(voiceMuted ? 0.0f : voiceVolume);
            }
            bool bgmStateChanged = false;
            bool bgmTrackChanged = false;
            if (auto it = p.find("bgmEnabled"); it != p.end() && it->is_boolean()) {
                bgmEnabled = it->get<bool>();
                bgmStateChanged = true;
            }
            if (auto it = p.find("bgmVolume"); it != p.end() && it->is_number()) {
                const float v = it->get<float>();
                if (std::isfinite(v)) {
                    bgmVolume = std::clamp(v, 0.0f, 1.0f);
                    bgmStateChanged = true;
                }
            }
            if (auto it = p.find("bgmTrack"); it != p.end() && it->is_string()) {
                const std::string nextTrack = it->get<std::string>();
                if (!nextTrack.empty() && nextTrack != activeBgmTrackId) {
                    activeBgmTrackId = nextTrack;
                    bgmTrackChanged = true;
                }
            }
            if (bgmStateChanged || bgmTrackChanged) {
                audio.setVolume(bgmEnabled ? bgmVolume : 0.0f);
                if (!bgmEnabled) {
                    if (bgmTrackChanged) audio.stopBgm();
                } else if (bgmTrackChanged || !audio.isBgmLoaded()) {
                    const std::filesystem::path nextBgm = scene.ResolveBgmTrack(activeBgmTrackId);
                    if (!nextBgm.empty()) {
                        audio.playBgm(nextBgm, true);
                        audio.setVolume(bgmVolume);
                    }
                }
            }
            if (auto it = p.find("subtitleDisplayMode"); it != p.end() && it->is_string()) {
                const std::string v = it->get<std::string>();
                subtitleDisplayMode = (v == "memorial") ? "memorial" : "bubble";
            }
            if (auto it = p.find("subtitleStyle"); it != p.end() && it->is_string()) {
                const std::string v = it->get<std::string>();
                subtitleStyleMode = (v == "clean" || v == "pill") ? "clean" : "comic";
            }
            return {{"ok", true}, {"cmd", "setProps"}};
        }
        if (cmd == "setShittimTheme") {
            const std::string t = msg.value("theme", "");
            if (t.empty()) {
                return {{"ok", false}, {"cmd", "setShittimTheme"}, {"error", "missing theme"}};
            }
            const bool ok = switchTheme(t);
            return {{"ok", ok}, {"cmd", "setShittimTheme"}, {"theme", isPlana ? "plana" : "arona"}};
        }
        if (cmd == "reloadDevtools") {
            std::filesystem::path pathOverride;
            if (auto it = msg.find("path"); it != msg.end() && it->is_string() && !it->get<std::string>().empty()) {
                const std::string p = it->get<std::string>();
                pathOverride = std::filesystem::path(reinterpret_cast<const char8_t*>(p.c_str()));
            }
            const bool loaded = reloadDevtools(pathOverride);
            return {{"ok", true}, {"cmd", "reloadDevtools"}, {"loaded", loaded}};
        }
        if (cmd == "quit") {
            running = false;
            return {{"ok", true}, {"cmd", "quit"}};
        }
        return {{"ok", false}, {"cmd", cmd}, {"error", "unknown command"}};
    }

    void stepAndRender(float dt) {
        audio.update(dt);

        const bool voicePlaying = audio.isVoicePlaying();
        scene.SetVoiceSpeaking(voicePlaying);
        if (voicePlaying) {
            scene.SetVoicePlaybackTime(audio.voicePositionSec());
        } else if (pendingExprResetOnVoiceEnd) {
            pendingExprResetOnVoiceEnd = false;
            scene.ClearExpression(true);
        }

        scene.Update(dt);

        if (scene.ConsumeHideBubbleSignal()) {
            clearSubtitle(true);
        }
        if (auto pending = scene.ConsumePendingReaction()) {
            handleReaction(*pending);
        }

        const double nowSec = nowQpcSec(qpcFreq);
        if (subtitleTargetVisible && nowSec >= subtitleHideAtSec && !voicePlaying) {
            subtitleTargetVisible = false;
        }
        const float clampedDt = std::clamp(dt, 0.0f, 0.05f);
        if (subtitleTargetVisible) {
            subtitleFade = std::min(1.0f, subtitleFade + clampedDt / 0.24f);
        } else {
            subtitleFade = std::max(0.0f, subtitleFade - clampedDt / 0.22f);
            if (subtitleFade <= 0.001f) {
                activeSubtitleText.clear();
                activeSpeaker.clear();
                activeVoiceFile.clear();
                subtitleLines.clear();
            }
        }

        if (clickFxEnabled) {
            clickFx.update(dt);
        }

        const float clearColor[4] = {0.06f, 0.09f, 0.15f, 1.0f};
        gfx.beginFrame(clearColor);
        scene.Draw(gfx.context(), gfx.backbufferRtv());

        const float vpW = static_cast<float>(std::max(1u, gfx.width()));
        const float vpH = static_cast<float>(std::max(1u, gfx.height()));
        const bool allowSub = showSubtitles &&
                              (!scene.IsCloseUpActive() || scene.GetFramingConfig().closeupShowBubble);
        const float tFade = std::clamp(subtitleFade, 0.0f, 1.0f);
        const float easedFade = tFade * tFade * (3.0f - 2.0f * tFade);
        const float subAlpha = std::clamp(easedFade * scene.GetBubbleOpacity(), 0.0f, 1.0f);
        if (allowSub && subAlpha > 0.001f && !subtitleLines.empty()) {
            if (subtitleDisplayMode == "memorial") {
                subtitleRenderer.draw(gfx.context(), gfx.backbufferRtv(), vpW, vpH,
                                      subtitleLines, subAlpha, subtitleStyle);
            } else {
                const float dpiScale = queryDpiScale(vpH);
                const auto anchor = scene.GetBubbleAnchor(0.0f, vpW, activeSpeaker, activeVoiceFile, dpiScale);
                if (anchor.valid) {
                    SpeechBubbleStyle bStyle;
                    bStyle.speaker = activeSpeaker;
                    bStyle.style = subtitleStyleMode;
                    bStyle.tailSide = static_cast<int>(anchor.tailSide);
                    bStyle.isPlana = (toLowerAscii(activeSpeaker) == "plana") ||
                                     (activeSpeaker.empty() && isPlana);
                    bStyle.themeIsPlana = isPlana;
                    bStyle.isCloseUp = anchor.isCloseUp;
                    bStyle.dpiScale = dpiScale;
                    bStyle.viewportW = vpW;
                    subtitleRenderer.drawSpeechBubble(gfx.context(), gfx.backbufferRtv(), vpW, vpH,
                                                      activeSubtitleText, anchor.x, anchor.y,
                                                      subAlpha, bStyle);
                }
            }
        }

        if (clickFxEnabled) {
            clickFx.draw(gfx.context(), gfx.backbufferRtv());
        }

        gfx.present(targetFps == 0 || targetFps == 60);
    }
};

int runWallpaperHosted(const ShittimRunnerOptions& opts) {
    ShittimSession sess;
    WallpaperHost host;

    WallpaperHostCallbacks cbs;
    cbs.onPointerDownTimed = [&](float x, float y, double ts) { sess.onPointerDown(x, y, ts); };
    cbs.onPointerMoveTimed = [&](float x, float y, bool leftDown, double ts) {
        sess.onPointerMove(x, y, leftDown, ts);
    };
    cbs.onPointerUpTimed = [&](float x, float y, double ts) { sess.onPointerUp(x, y, ts); };
    cbs.onPointerCancel = [&]() { sess.onPointerCancel(); };
    cbs.onEffectivePauseChanged = [&](bool paused) { sess.setEffectivePaused(paused); };
    cbs.onResize = [&](uint32_t w, uint32_t h) { sess.onResize(w, h); };
    cbs.onQuit = [&]() { sess.running = false; };

    HWND studioHwnd = reinterpret_cast<HWND>(opts.studioHwnd);
    if (!host.start(GetModuleHandleW(nullptr), studioHwnd, cbs, true)) {
        std::fprintf(stderr, "{\"ok\":false,\"error\":\"WallpaperHost::start failed\"}\n");
        return 1;
    }
    host.setTargetFpsHint(std::clamp(opts.targetFps, 0, 240));
    if (opts.externalPolicy) {
        host.setAutoPauseEnabled(false);
    }

    if (!sess.init(host.hwnd(), host.width(), host.height(), opts)) {
        sess.shutdown();
        host.stop();
        return 1;
    }
    sess.setEffectivePaused(host.isEffectivelyPaused());

    PipeServer pipe;
    if (!opts.ipcPipeName.empty()) {
        pipe.start(PipeServer::normalizePipeName(opts.ipcPipeName), host.hwnd(), kWmAppIpcWake);
    }

    std::printf("{\"event\":\"ready\",\"pid\":%lu,\"mode\":\"shittim\",\"theme\":\"%s\",\"pipe\":\"%s\",\"attachMode\":\"%s\",\"loaded\":true}\n",
                static_cast<unsigned long>(GetCurrentProcessId()),
                sess.isPlana ? "plana" : "arona",
                pipe.isRunning() ? pipe.pipeNameUtf8().c_str() : "",
                host.attachModeName());
    std::fflush(stdout);

    HANDLE paceTimer = createHighResTimer();
    LARGE_INTEGER lastLi{};
    QueryPerformanceCounter(&lastLi);
    int64_t nextFrameQpc = 0;

    auto pumpWallpaperLoop = [&]() {
        pumpWin32Messages();
        if (pipe.isRunning()) {
            for (const auto& cmd : pipe.drainCommands()) {
                pipe.sendResponse(sess.handleIpcCommand(cmd, &host));
            }
        }
    };

    while (sess.running) {
        pumpWallpaperLoop();
        if (!sess.running) break;

        if (sess.effectivePaused) {
            if (!sess.wasPaused) {
                sess.gfx.trim();
                sess.wasPaused = true;
            }
            HANDLE wakeEvt = pipe.isRunning() ? pipe.wakeEvent() : nullptr;
            MsgWaitForMultipleObjectsEx(wakeEvt ? 1u : 0u, wakeEvt ? &wakeEvt : nullptr,
                                        250, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            continue;
        }

        LARGE_INTEGER nowLi{};
        QueryPerformanceCounter(&nowLi);
        float dt = static_cast<float>(static_cast<double>(nowLi.QuadPart - lastLi.QuadPart) /
                                      static_cast<double>(sess.qpcFreq));
        lastLi = nowLi;
        if (sess.wasPaused) {
            sess.wasPaused = false;
            nextFrameQpc = 0;
            dt = 0.0f;
        } else {
            dt = std::clamp(dt, 0.001f, 0.05f);
        }

        sess.stepAndRender(dt);
        paceFrame(paceTimer, pipe.isRunning() ? pipe.wakeEvent() : nullptr,
                  nextFrameQpc, sess.qpcFreq, sess.targetFps,
                  pumpWallpaperLoop, [&]() { return !sess.running || sess.effectivePaused; });
    }

    if (pipe.isRunning()) pipe.stop();
    if (paceTimer) CloseHandle(paceTimer);
    sess.shutdown();
    host.stop();
    return 0;
}

int runWindowed(const ShittimRunnerOptions& opts) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[Shittim] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    const int initW = std::max(320, opts.width);
    const int initH = std::max(240, opts.height);
    const std::string title = isPlanaTheme(opts.theme)
                                  ? "BA-L2D-Windows — Shittim Chest (Plana)"
                                  : "BA-L2D-Windows — Shittim Chest (Arona)";
    SDL_Window* window = SDL_CreateWindow(
        title.c_str(), initW, initH, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) {
        std::fprintf(stderr, "[Shittim] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    HWND hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (!hwnd) {
        std::fprintf(stderr, "[Shittim] Failed to retrieve Win32 HWND from SDL3 window\n");
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    int pixelW = initW;
    int pixelH = initH;
    SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);

    ShittimSession sess;
    if (!sess.init(hwnd, static_cast<uint32_t>(std::max(1, pixelW)),
                   static_cast<uint32_t>(std::max(1, pixelH)), opts)) {
        sess.shutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    PipeServer pipe;
    if (!opts.ipcPipeName.empty()) {
        pipe.start(PipeServer::normalizePipeName(opts.ipcPipeName), hwnd, kWmAppIpcWake);
    }

    std::printf("{\"event\":\"ready\",\"pid\":%lu,\"mode\":\"shittim\",\"theme\":\"%s\",\"pipe\":\"%s\",\"attachMode\":\"Windowed\",\"loaded\":true}\n",
                static_cast<unsigned long>(GetCurrentProcessId()),
                sess.isPlana ? "plana" : "arona",
                pipe.isRunning() ? pipe.pipeNameUtf8().c_str() : "");
    std::fflush(stdout);

    HANDLE paceTimer = createHighResTimer();
    LARGE_INTEGER lastLi{};
    QueryPerformanceCounter(&lastLi);
    int64_t nextFrameQpc = 0;

    auto mapMouseToPixels = [&](float wx, float wy, float& px, float& py) {
        int winW = 1, winH = 1, pixW = 1, pixH = 1;
        SDL_GetWindowSize(window, &winW, &winH);
        SDL_GetWindowSizeInPixels(window, &pixW, &pixH);
        const float sx = (winW > 0) ? (static_cast<float>(pixW) / static_cast<float>(winW)) : 1.0f;
        const float sy = (winH > 0) ? (static_cast<float>(pixH) / static_cast<float>(winH)) : 1.0f;
        px = wx * sx;
        py = wy * sy;
    };

    auto pumpWindowedLoop = [&]() {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
                case SDL_EVENT_QUIT:
                case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
                    sess.running = false;
                    break;
                case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                case SDL_EVENT_WINDOW_RESIZED: {
                    int pw = 0, ph = 0;
                    SDL_GetWindowSizeInPixels(window, &pw, &ph);
                    if (pw > 0 && ph > 0) {
                        sess.onResize(static_cast<uint32_t>(pw), static_cast<uint32_t>(ph));
                    }
                    break;
                }
                case SDL_EVENT_WINDOW_MINIMIZED:
                    sess.setEffectivePaused(true);
                    break;
                case SDL_EVENT_WINDOW_RESTORED:
                    if (!sess.manualPaused) sess.setEffectivePaused(false);
                    break;
                case SDL_EVENT_WINDOW_FOCUS_LOST:
                    sess.onPointerCancel();
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN:
                    if (ev.button.button == SDL_BUTTON_LEFT && !sess.effectivePaused) {
                        float px = 0.0f, py = 0.0f;
                        mapMouseToPixels(ev.button.x, ev.button.y, px, py);
                        sess.onPointerDown(px, py, nowQpcSec(sess.qpcFreq));
                    }
                    break;
                case SDL_EVENT_MOUSE_MOTION:
                    if (!sess.effectivePaused) {
                        float px = 0.0f, py = 0.0f;
                        mapMouseToPixels(ev.motion.x, ev.motion.y, px, py);
                        const bool leftDown = (ev.motion.state & SDL_BUTTON_LMASK) != 0;
                        sess.onPointerMove(px, py, leftDown, nowQpcSec(sess.qpcFreq));
                    }
                    break;
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    if (ev.button.button == SDL_BUTTON_LEFT && !sess.effectivePaused) {
                        float px = 0.0f, py = 0.0f;
                        mapMouseToPixels(ev.button.x, ev.button.y, px, py);
                        sess.onPointerUp(px, py, nowQpcSec(sess.qpcFreq));
                    }
                    break;
                case SDL_EVENT_KEY_DOWN:
                    if (ev.key.key == SDLK_ESCAPE) {
                        if (sess.scene.IsCloseUpActive()) {
                            sess.audio.stopVoice();
                            sess.clearSubtitle(false);
                            sess.scene.DismissCloseUp();
                        } else {
                            sess.running = false;
                        }
                    }
                    break;
                default:
                    break;
            }
        }
        if (pipe.isRunning()) {
            for (const auto& cmd : pipe.drainCommands()) {
                pipe.sendResponse(sess.handleIpcCommand(cmd, nullptr));
            }
        }
    };

    while (sess.running) {
        pumpWindowedLoop();
        if (!sess.running) break;

        if (sess.effectivePaused) {
            if (!sess.wasPaused) {
                sess.gfx.trim();
                sess.wasPaused = true;
            }
            HANDLE wakeEvt = pipe.isRunning() ? pipe.wakeEvent() : nullptr;
            MsgWaitForMultipleObjectsEx(wakeEvt ? 1u : 0u, wakeEvt ? &wakeEvt : nullptr,
                                        100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            continue;
        }

        LARGE_INTEGER nowLi{};
        QueryPerformanceCounter(&nowLi);
        float dt = static_cast<float>(static_cast<double>(nowLi.QuadPart - lastLi.QuadPart) /
                                      static_cast<double>(sess.qpcFreq));
        lastLi = nowLi;
        if (sess.wasPaused) {
            sess.wasPaused = false;
            nextFrameQpc = 0;
            dt = 0.0f;
        } else {
            dt = std::clamp(dt, 0.001f, 0.05f);
        }

        sess.stepAndRender(dt);
        paceFrame(paceTimer, pipe.isRunning() ? pipe.wakeEvent() : nullptr,
                  nextFrameQpc, sess.qpcFreq, sess.targetFps,
                  pumpWindowedLoop, [&]() { return !sess.running || sess.effectivePaused; });
    }

    if (pipe.isRunning()) pipe.stop();
    if (paceTimer) CloseHandle(paceTimer);
    sess.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

}  // namespace

int RunShittimWallpaper(const ShittimRunnerOptions& opts) {
    ScopedTimerPeriod timerPeriod;
    if (opts.wallpaperMode) {
        return runWallpaperHosted(opts);
    }
    return runWindowed(opts);
}

}  // namespace ba
