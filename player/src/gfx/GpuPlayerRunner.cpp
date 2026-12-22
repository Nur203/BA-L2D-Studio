#include "gfx/GpuPlayerRunner.h"

#include "audio/AudioEngine.h"
#include "core/CharacterConfig.h"
#include "core/PerfMonitor.h"
#include "core/ProjectProperties.h"
#include "gfx/ClickFxGpu.h"
#include "gfx/GpuContext.h"
#include "gfx/GpuTextureLoader.h"
#include "gfx/PostProcessGpu.h"
#include "gfx/SpineRendererGpu.h"
#include "gfx/SubtitleRendererGpu.h"
#include "gfx/VfxLayersGpu.h"
#include "platform/IIpcServer.h"
#include "spine/SpineCharacter.h"
#include "spine/TouchPhysics.h"

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>

#ifdef _WIN32
#include "ipc/PipeServer.h"
#include "win/WallpaperHost.h"
#include <windows.h>
#else
#include "ipc/UnixSocketServer.h"
#include "linux/LinuxWallpaperHost.h"
#include <unistd.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <thread>

namespace ba {

namespace {

bool tryReadPropBool(const nlohmann::json& v, bool& out) {
    if (v.is_boolean()) { out = v.get<bool>(); return true; }
    if (v.is_number_integer()) { out = (v.get<int64_t>() != 0); return true; }
    if (v.is_string()) {
        const auto s = v.get<std::string>();
        out = (s == "1" || s == "true" || s == "TRUE");
        return true;
    }
    return false;
}

bool tryReadPropFloat(const nlohmann::json& v, float& out) {
    if (v.is_number()) { out = v.get<float>(); return true; }
    if (v.is_string()) {
        char* endPtr = nullptr;
        const float f = std::strtof(v.get<std::string>().c_str(), &endPtr);
        if (endPtr && *endPtr == '\0' && std::isfinite(f)) { out = f; return true; }
    }
    return false;
}

uint64_t currentPid() {
#ifdef _WIN32
    return static_cast<uint64_t>(GetCurrentProcessId());
#else
    return static_cast<uint64_t>(::getpid());
#endif
}

struct GpuRuntimeState {
    GpuContext gpu;
    PostProcessGpu postProcess;
    SpineRendererGpu spineRenderer;
    VfxLayersGpu vfxLayers;
    ClickFxGpu clickFx;
    SubtitleRendererGpu subtitleRenderer;
    AudioEngine audio;
    TouchPhysics touchPhysics;
    SpineCharacter character;
    CharacterConfig charCfg;

    uint32_t width = 1280;
    uint32_t height = 720;
    bool loaded = false;
    bool enablePostProcess = false;
    bool paused = false;
    bool muted = false;
    bool showFps = false;
    bool skipIntro = false;
    int targetFps = 60;
    bool diag = false;
    int diagFrame = 0;
    GpuRunnerOptions opt;

    bool initRenderers(SDL_Window* window, uint32_t w, uint32_t h, const GpuRunnerOptions& options,
                       const char* preferredDriver = nullptr) {
        opt = options;
        diag = (SDL_getenv("BA_DIAG_WALLPAPER") != nullptr);
        width = std::max(1u, w);
        height = std::max(1u, h);
        muted = options.muted || options.smokeTest;
        showFps = options.showFps;
        skipIntro = options.skipIntro;
        targetFps = options.targetFps;

        const char* driver = (preferredDriver && *preferredDriver)
            ? preferredDriver
            : (options.gpuDriver.empty() ? nullptr : options.gpuDriver.c_str());
        if (!gpu.init(window, width, height, options.preferDiscreteGpu, false, driver, targetFps == 0)) {
            return false;
        }
        if (!postProcess.init(gpu.device(), gpu.swapchainFormat(), width, height)) {
            std::fprintf(stderr, "[GpuRunner] PostProcessGpu::init failed\n");
            return false;
        }
        if (!spineRenderer.init(gpu.device(), postProcess.sceneFormat(), postProcess.msaaSampleCountEnum())) {
            std::fprintf(stderr, "[GpuRunner] SpineRendererGpu::init failed\n");
            return false;
        }
        if (!vfxLayers.init(gpu.device(), postProcess.sceneFormat(), postProcess.msaaSampleCountEnum())) {
            std::fprintf(stderr, "[GpuRunner] VfxLayersGpu::init failed\n");
            return false;
        }
        if (!clickFx.init(gpu.device(), gpu.swapchainFormat(), width, height)) {
            std::fprintf(stderr, "[GpuRunner] ClickFxGpu::init failed\n");
            return false;
        }
        if (!subtitleRenderer.init(gpu.device(), gpu.swapchainFormat())) {
            std::fprintf(stderr, "[GpuRunner] SubtitleRendererGpu::init failed\n");
            return false;
        }
        if (!options.smokeTest) {
            audio.init();
            audio.setMuted(muted);
        }
        return true;
    }

    void shutdownAll() {
        if (gpu.device()) {
            SDL_WaitForGPUIdle(gpu.device());
        }
        // Unload Spine atlases BEFORE destroying SDL_GPUDevice so GpuTextureLoader::unload runs cleanly
        character.unload();
        touchPhysics.reset();
        subtitleRenderer.shutdown();
        clickFx.shutdown();
        vfxLayers.shutdown();
        spineRenderer.shutdown();
        postProcess.shutdown();
        audio.shutdown();
        gpu.shutdown();
    }

    void applyUserProperties(const nlohmann::json& propsJson) {
        if (!propsJson.is_object()) return;

        auto unwrap = [&](const char* key) -> const nlohmann::json* {
            auto it = propsJson.find(key);
            if (it == propsJson.end()) return nullptr;
            if (it->is_object() && it->contains("value")) return &(*it)["value"];
            return &(*it);
        };
        auto unwrapFirst = [&](std::initializer_list<const char*> keys) -> const nlohmann::json* {
            for (const char* k : keys) {
                if (const auto* v = unwrap(k)) return v;
            }
            return nullptr;
        };

        bool transformChanged = false;
        bool bVal = false;
        float fVal = 0.0f;

        if (const auto* v = unwrapFirst({"ba_click_fx", "enable_click_fx", "click_fx"})) {
            if (tryReadPropBool(*v, bVal)) clickFx.setEnabled(bVal);
        }
        if (const auto* v = unwrapFirst({"ba_click_fx_click", "click_fx_click"})) {
            if (tryReadPropBool(*v, bVal)) clickFx.setClickEnabled(bVal);
        }
        if (const auto* v = unwrapFirst({"ba_click_fx_trail", "click_fx_trail", "trail"})) {
            if (tryReadPropBool(*v, bVal)) clickFx.setTrailEnabled(bVal);
        }
        if (const auto* v = unwrap("eco_mode")) {
            if (tryReadPropBool(*v, bVal)) {
                charCfg.postProcess.ecoMode = bVal;
                if (loaded) character.mutableConfig().postProcess.ecoMode = bVal;
                clickFx.setEcoMode(bVal);
            }
        }
        if (const auto* v = unwrap("show_fps")) {
            if (tryReadPropBool(*v, bVal)) showFps = bVal;
        }
        if (const auto* v = unwrap("skip_intro")) {
            if (tryReadPropBool(*v, bVal)) {
                skipIntro = bVal;
                if (skipIntro && loaded && character.isStartAnimPlaying()) {
                    character.skipActiveIntro();
                    postProcess.stopIntro(character.config().postProcess);
                }
            }
        }
        if (const auto* v = unwrap("muted")) {
            if (tryReadPropBool(*v, bVal)) {
                muted = bVal;
                audio.setMuted(muted);
            }
        }
        if (const auto* v = unwrap("bgm_volume")) {
            if (tryReadPropFloat(*v, fVal)) {
                const float vol = (fVal > 1.0f) ? (fVal * 0.01f) : fVal;
                audio.setVolume(std::clamp(vol, 0.0f, 1.0f));
            }
        }
        if (const auto* v = unwrap("voice_volume")) {
            if (tryReadPropFloat(*v, fVal)) {
                const float vol = (fVal > 1.0f) ? (fVal * 0.01f) : fVal;
                audio.setVoiceVolume(std::clamp(vol, 0.0f, 1.0f));
            }
        }

        ViewportCameraConfig cam = loaded ? character.cameraConfig() : ViewportCameraConfig{};
        if (const auto* v = unwrapFirst({"l2d_scale", "char_scale"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dScale = std::clamp(fVal, 0.2f, 4.0f); transformChanged = true; }
        }
        if (const auto* v = unwrapFirst({"l2d_offset_x", "char_offset_x", "offset_x"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dOffsetX = fVal; transformChanged = true; }
        }
        if (const auto* v = unwrapFirst({"l2d_offset_y", "char_offset_y", "offset_y"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dOffsetY = fVal; transformChanged = true; }
        }
        if (const auto* v = unwrapFirst({"enable_parallax", "parallax"})) {
            if (tryReadPropBool(*v, bVal)) { cam.enableParallax = bVal; transformChanged = true; }
        }
        if (const auto* v = unwrap("parallax_strength")) {
            if (tryReadPropFloat(*v, fVal)) { cam.parallaxStrength = fVal; transformChanged = true; }
        }
        if (loaded && transformChanged) {
            character.setCameraConfig(cam);
        }

        auto& subStyle = loaded ? character.mutableConfig().defaultSubtitleStyle : charCfg.defaultSubtitleStyle;
        if (const auto* v = unwrap("subtitle_show")) {
            if (tryReadPropBool(*v, bVal)) subStyle.show = bVal;
        }
        if (const auto* v = unwrap("subtitle_size")) {
            if (tryReadPropFloat(*v, fVal)) subStyle.size = std::clamp(fVal, 8.0f, 96.0f);
        }
        if (const auto* v = unwrap("subtitle_pos_x")) {
            if (tryReadPropFloat(*v, fVal)) subStyle.posX = fVal;
        }
        if (const auto* v = unwrap("subtitle_pos_y")) {
            if (tryReadPropFloat(*v, fVal)) subStyle.posY = fVal;
        }
        if (const auto* v = unwrap("subtitle_color")) {
            if (v->is_string()) {
                parseWeColorFloat3(v->get<std::string>(), subStyle.color);
            }
        }
        charCfg.defaultSubtitleStyle = subStyle;

        if (const auto* v = unwrap("enable_vfx")) {
            if (tryReadPropBool(*v, bVal)) {
                vfxLayers.enableBokeh = bVal;
                vfxLayers.enableGlitter = bVal;
            }
        }
        if (const auto* v = unwrapFirst({"bokeh_show", "bokeh"})) {
            if (tryReadPropBool(*v, bVal)) vfxLayers.enableBokeh = bVal;
        }
        if (const auto* v = unwrap("bokeh_opacity")) {
            if (tryReadPropFloat(*v, fVal)) vfxLayers.userBokehOpacity = std::clamp(fVal, 0.0f, 1.0f);
        }
        if (const auto* v = unwrapFirst({"glitter_show", "glitter"})) {
            if (tryReadPropBool(*v, bVal)) vfxLayers.enableGlitter = bVal;
        }
        if (const auto* v = unwrap("glitter_opacity")) {
            if (tryReadPropFloat(*v, fVal)) vfxLayers.userGlitterOpacity = std::clamp(fVal, 0.0f, 1.0f);
        }

        auto& pp = loaded ? character.mutableConfig().postProcess : charCfg.postProcess;
        if (const auto* v = unwrapFirst({"pp_chromatic_aberration", "postprocess_ca"})) {
            if (tryReadPropBool(*v, bVal)) pp.toggleCA = bVal;
        }
        if (const auto* v = unwrapFirst({"pp_color_adjustments", "postprocess_color_adj"})) {
            if (tryReadPropBool(*v, bVal)) pp.toggleColorAdj = bVal;
        }
        if (const auto* v = unwrapFirst({"pp_depth_of_field", "postprocess_dof"})) {
            if (tryReadPropBool(*v, bVal)) pp.toggleDOF = bVal;
        }
        if (const auto* v = unwrapFirst({"pp_lift_gamma_gain", "postprocess_lgg"})) {
            if (tryReadPropBool(*v, bVal)) pp.toggleLGG = bVal;
        }
        if (const auto* v = unwrapFirst({"pp_panini_projection", "postprocess_panini"})) {
            if (tryReadPropBool(*v, bVal)) pp.togglePanini = bVal;
        }
    }

    void pollIpc(platform::IIpcServer* ipc,
                 bool& running,
                 const PerfMonitor& perf,
                 const std::function<void(bool)>& setPausedFn,
                 const std::function<bool()>& getPausedFn,
                 const std::function<const char*()>& getAttachModeFn,
                 const std::function<void(int)>& setFpsFn) {
        if (!ipc) return;
        for (const auto& cmdMsg : ipc->drainCommands()) {
            const std::string cmd = cmdMsg.value("cmd", "");
            if (cmd == "status") {
                const auto& ps = perf.stats();
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "status"},
                    {"pid", currentPid()},
                    {"loaded", loaded},
                    {"sid", charCfg.sid},
                    {"paused", getPausedFn()},
                    {"muted", audio.isMuted()},
                    {"fpsTarget", targetFps},
                    {"fps", ps.fps},
                    {"ramMB", ps.workingSetMB},
                    {"attachMode", getAttachModeFn()},
                    {"l2dScale", loaded ? character.cameraConfig().l2dScale : 0.0f},
                    {"ecoMode", loaded ? character.config().postProcess.ecoMode : charCfg.postProcess.ecoMode},
                    {"showFps", showFps},
                    {"clickFx", clickFx.isEnabled()},
                    {"bgmVolume", audio.volume()},
                    {"renderer", gpu.backendName()}
                });
            } else if (cmd == "load") {
                const std::string dirUtf8 = cmdMsg.value("charDir", "");
                if (dirUtf8.empty()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "load"}, {"error", "missing charDir"}});
                } else {
                    std::string err;
                    const bool ok = loadCharacterDir(
                        std::filesystem::path(reinterpret_cast<const char8_t*>(dirUtf8.c_str())), err);
                    ipc->sendResponse(ok ? nlohmann::json{{"ok", true}, {"cmd", "load"}, {"sid", charCfg.sid}}
                                         : nlohmann::json{{"ok", false}, {"cmd", "load"}, {"error", err}});
                }
            } else if (cmd == "setProps") {
                if (!cmdMsg.contains("props") || !cmdMsg["props"].is_object()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "setProps"}, {"error", "missing props object"}});
                } else {
                    applyUserProperties(cmdMsg["props"]);
                    ipc->sendResponse({{"ok", true}, {"cmd", "setProps"}});
                }
            } else if (cmd == "setPaused") {
                setPausedFn(cmdMsg.value("value", false));
                ipc->sendResponse({{"ok", true}, {"cmd", "setPaused"}, {"value", getPausedFn()}});
            } else if (cmd == "setMuted") {
                muted = cmdMsg.value("value", false);
                audio.setMuted(muted);
                ipc->sendResponse({{"ok", true}, {"cmd", "setMuted"}, {"value", audio.isMuted()}});
            } else if (cmd == "setFps") {
                targetFps = std::clamp(cmdMsg.value("value", 60), 0, 240);
                gpu.setPresentMode(targetFps == 0);
                setFpsFn(targetFps);
                ipc->sendResponse({{"ok", true}, {"cmd", "setFps"}, {"value", targetFps}});
            } else if (cmd == "quit") {
                running = false;
                ipc->sendResponse({{"ok", true}, {"cmd", "quit"}});
            } else {
                ipc->sendResponse({{"ok", false}, {"cmd", cmd}, {"error", "unknown command"}});
            }
        }
    }

    bool loadCharacterDir(const std::filesystem::path& dir, std::string& outErr) {
        audio.stopVoice();
        audio.stopBgm();
        clickFx.clear();
        character.unload();
        touchPhysics.reset();
        loaded = false;

        charCfg = loadCharacterConfig(dir);
        if (!charCfg.valid) {
            outErr = charCfg.errorMessage.empty() ? "invalid character config" : charCfg.errorMessage;
            return false;
        }

        const auto savedProps = loadProjectProperties(dir, opt.templateDir);
        const nlohmann::json propsPayload = buildWePropertiesPayload(savedProps);

        bool effSkipIntro = opt.skipIntro;
        if (!opt.skipIntro && propsPayload.contains("skip_intro") &&
            propsPayload["skip_intro"].contains("value") &&
            propsPayload["skip_intro"]["value"].is_boolean()) {
            effSkipIntro = propsPayload["skip_intro"]["value"].get<bool>();
        }
        skipIntro = effSkipIntro;
        if (opt.ecoMode) charCfg.postProcess.ecoMode = true;

        character.setBgmCallback([this]() {
            if (!charCfg.bgmPath.empty()) {
                audio.playBgm(charCfg.bgmPath, true);
            }
        });
        character.setIntroCutCallback([this](int cutIdx, bool hasSeed, int seed) {
            vfxLayers.onIntroCut(cutIdx, hasSeed, seed);
        });
        character.setFinalCutPostCallback([this](float durMs) {
            postProcess.playStartIntro(charCfg.postProcess, std::max(0.05f, durMs * 0.001f));
        });
        character.setEventCallback([this](const std::string& strVal, const std::string& evName) {
            touchPhysics.onSpineEvent(strVal, evName, character, audio);
        });
        character.setTalkCompleteCallback([this]() {
            touchPhysics.onTalkAnimationComplete();
        });

        character.resizeViewport(static_cast<float>(width), static_cast<float>(height));
        auto texLoader = std::make_unique<GpuTextureLoader>(gpu.device());
        if (!character.load(std::move(texLoader), charCfg, !effSkipIntro)) {
            outErr = character.lastError().empty() ? "failed to load spine character" : character.lastError();
            return false;
        }

        loaded = true;
        enablePostProcess = charCfg.postProcess.hasAnyEffect;

        vfxLayers.enableBokeh = charCfg.defaultBokehShow;
        vfxLayers.userBokehOpacity = charCfg.defaultBokehOpacity;
        vfxLayers.enableGlitter = charCfg.defaultGlitterShow;
        vfxLayers.userGlitterOpacity = charCfg.defaultGlitterOpacity;
        vfxLayers.loadForCharacter(charCfg, static_cast<float>(width), static_cast<float>(height));

        clickFx.setEnabled(charCfg.defaultClickFx);
        clickFx.setClickEnabled(charCfg.defaultClickFxClick);
        clickFx.setTrailEnabled(charCfg.defaultClickFxTrail);
        clickFx.setEcoMode(charCfg.postProcess.ecoMode);

        audio.setVolume(charCfg.defaultBgmVolume);
        audio.setVoiceVolume(charCfg.defaultVoiceVolume);
        showFps = opt.showFps;
        applyUserProperties(propsPayload);

        ViewportCameraConfig cam = character.cameraConfig();
        if (opt.hasScale) cam.l2dScale = opt.scale;
        if (opt.hasOffsetX) cam.l2dOffsetX = opt.offsetX;
        if (opt.hasOffsetY) cam.l2dOffsetY = opt.offsetY;
        if (opt.hasParallax) {
            cam.enableParallax = opt.enableParallax;
            cam.parallaxStrength = opt.parallaxStrength;
        }
        character.setCameraConfig(cam);
        if (opt.showFps) showFps = true;
        if (opt.ecoMode) {
            character.mutableConfig().postProcess.ecoMode = true;
            clickFx.setEcoMode(true);
        }

        touchPhysics.bindCharacter(character);
        character.begin(effSkipIntro);
        if (!effSkipIntro && character.config().postProcess.hasAnyEffect) {
            postProcess.playStartIntro(character.config().postProcess, charCfg.postProcessIntroMs * 0.001f);
        } else {
            postProcess.stopIntro(character.config().postProcess);
        }
        return true;
    }

    void handleResize(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0 || (w == width && h == height)) return;
        width = w;
        height = h;
        gpu.resize(w, h);
        postProcess.resize(w, h);
        clickFx.resize(w, h);
        vfxLayers.resize(static_cast<float>(w), static_cast<float>(h));
        if (loaded) {
            character.resizeViewport(static_cast<float>(w), static_cast<float>(h));
        }
    }

    void syncScenePipelines() {
        const PostProcessParams& pp = loaded ? character.config().postProcess : charCfg.postProcess;
        postProcess.prepareTargets(pp);
        const auto fmt = postProcess.sceneFormat();
        const auto sc = postProcess.msaaSampleCountEnum();
        if (spineRenderer.targetFormat() != fmt || spineRenderer.sampleCount() != sc) {
            spineRenderer.init(gpu.device(), fmt, sc);
        }
        if (vfxLayers.targetFormat() != fmt || vfxLayers.sampleCount() != sc) {
            vfxLayers.init(gpu.device(), fmt, sc);
        }
    }

    bool stepAndRender(float dt, const std::string& hudText) {
        const float safeDt = paused ? 0.0f : std::clamp(dt, 0.0f, 0.05f);
        const PostProcessParams& pp = loaded ? character.config().postProcess : charCfg.postProcess;

        if (loaded && !paused) {
            character.update(
                safeDt,
                [this]() { touchPhysics.clearAppliedTouchOffset(character); },
                [this, safeDt]() { touchPhysics.stepSpring(safeDt, character); });
            touchPhysics.updateSubtitles(safeDt);
        }
        audio.update(safeDt);
        postProcess.updateIntro(safeDt, paused, pp);
        vfxLayers.update(safeDt, paused, loaded ? character.elapsedTime() : 0.0f);
        clickFx.update(safeDt);

        SDL_GPUCommandBuffer* cmd = gpu.acquireCommandBuffer();
        if (!cmd) {
            if (diag && diagFrame < 6) {
                std::fprintf(stderr, "[DIAG] frame=%d acquireCommandBuffer=NULL err='%s'\n", diagFrame, SDL_GetError());
                std::fflush(stderr);
            }
            return false;
        }

        const bool logThisFrame = diag && diagFrame < 6;
        auto logErrStep = [&](const char* step) {
            if (!logThisFrame) return;
            const char* e = SDL_GetError();
            if (e && *e) {
                std::fprintf(stderr, "[DIAG] frame=%d after %s SDL_GetError='%s'\n", diagFrame, step, e);
                std::fflush(stderr);
            }
        };
        if (logThisFrame) SDL_ClearError();

        SDL_GPUTexture* swapTex = nullptr;
        uint32_t sw = 0;
        uint32_t sh = 0;
        const bool acqOk = gpu.acquireSwapchainTexture(cmd, &swapTex, &sw, &sh);
        if (logThisFrame) {
            std::fprintf(stderr, "[DIAG] frame=%d acquireSwapchainTexture=%d swapTex=%p size=%ux%u err='%s'\n",
                         diagFrame, acqOk ? 1 : 0, static_cast<void*>(swapTex), sw, sh, SDL_GetError());
            std::fflush(stderr);
        }
        if (!acqOk) {
            gpu.submit(cmd);
            ++diagFrame;
            return false;
        }
        if (!swapTex || sw == 0 || sh == 0) {
            const bool subOk = gpu.submit(cmd);
            if (logThisFrame) {
                std::fprintf(stderr, "[DIAG] frame=%d empty swapTex submit=%d err='%s'\n", diagFrame, subOk ? 1 : 0, SDL_GetError());
                std::fflush(stderr);
            }
            ++diagFrame;
            return subOk;
        }

        if (sw != width || sh != height) {
            handleResize(sw, sh);
        }

        syncScenePipelines();
        SDL_GPUTexture* sceneTex = postProcess.sceneTarget();
        if (!sceneTex) {
            ++diagFrame;
            return gpu.submit(cmd);
        }

        const float clearBg[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        if (loaded) {
            spineRenderer.drawCharacter(cmd, sceneTex, sw, sh, character, true, clearBg);
            logErrStep("spineRenderer.drawCharacter");
            float fadeRgba[4]{};
            const bool hasFade = character.getFadeOverlay(fadeRgba);
            vfxLayers.draw(cmd, sceneTex, static_cast<float>(sw), static_cast<float>(sh),
                           hasFade ? fadeRgba[3] : 0.0f,
                           character.maskLagOffset(),
                           character.cameraConfig().l2dScale);
            logErrStep("vfxLayers.draw");
            if (hasFade && fadeRgba[3] > 0.001f) {
                spineRenderer.drawFullscreenOverlay(cmd, sceneTex, sw, sh, fadeRgba);
                logErrStep("spineRenderer.drawFullscreenOverlay");
            }
        } else {
            postProcess.beginScenePass(cmd, clearBg, pp);
            logErrStep("postProcess.beginScenePass");
        }

        const bool runEffects = !postProcess.isBypassed(pp, enablePostProcess);
        postProcess.resolveToBackbuffer(cmd, swapTex, pp, runEffects);
        logErrStep("postProcess.resolveToBackbuffer");
        clickFx.draw(cmd, swapTex);
        logErrStep("clickFx.draw");

        if (loaded) {
            const auto lines = touchPhysics.displayedSubtitleStrings();
            if (!lines.empty()) {
                subtitleRenderer.draw(cmd, swapTex, static_cast<float>(sw), static_cast<float>(sh),
                                      lines, touchPhysics.subtitleAlpha(),
                                      character.config().defaultSubtitleStyle);
                logErrStep("subtitleRenderer.draw");
            }
        }
        if (showFps && !hudText.empty()) {
            subtitleRenderer.drawCornerHud(cmd, swapTex, static_cast<float>(sw), static_cast<float>(sh), hudText);
            logErrStep("subtitleRenderer.drawCornerHud");
        }

        const bool subOk = gpu.submit(cmd);
        if (logThisFrame) {
            std::fprintf(stderr, "[DIAG] frame=%d submit=%d drawCalls=%u tris=%u err='%s'\n",
                         diagFrame, subOk ? 1 : 0, spineRenderer.lastStats().drawCalls,
                         spineRenderer.lastStats().triangleCount, SDL_GetError());
            std::fflush(stderr);
        }
        ++diagFrame;
        return subOk;
    }
};

#ifdef _WIN32
constexpr UINT kWmAppGpuIpcWake = WM_APP + 102;

void dumpWallpaperDiag(const char* tag, WallpaperHost& host, SDL_Window* window) {
    HWND hwnd = host.hwnd();
    RECT wr{}, cr{};
    GetWindowRect(hwnd, &wr);
    GetClientRect(hwnd, &cr);
    const LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
    const LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    int pxW = 0, pxH = 0, lw = 0, lh = 0;
    if (window) {
        SDL_GetWindowSizeInPixels(window, &pxW, &pxH);
        SDL_GetWindowSize(window, &lw, &lh);
    }
    std::fprintf(stderr,
        "[DIAG:%s] attachMode=%s hwnd=%p parent=%p defView=%p visible=%d "
        "winRect=(%ld,%ld,%ld,%ld) clientRect=(%ld,%ld,%ld,%ld) "
        "style=0x%llX exStyle=0x%llX sdlPx=%dx%d sdlLog=%dx%d\n",
        tag, host.attachModeName(), static_cast<void*>(hwnd),
        static_cast<void*>(GetParent(hwnd)), static_cast<void*>(host.defViewHwnd()),
        IsWindowVisible(hwnd) ? 1 : 0,
        wr.left, wr.top, wr.right, wr.bottom,
        cr.left, cr.top, cr.right, cr.bottom,
        static_cast<unsigned long long>(style),
        static_cast<unsigned long long>(exStyle),
        pxW, pxH, lw, lh);

    HWND progman = FindWindowW(L"Progman", nullptr);
    if (progman) {
        RECT pr{};
        GetWindowRect(progman, &pr);
        std::fprintf(stderr, "[DIAG:%s] Progman=%p visible=%d rect=(%ld,%ld,%ld,%ld) children(top->bottom):\n",
                     tag, static_cast<void*>(progman), IsWindowVisible(progman) ? 1 : 0,
                     pr.left, pr.top, pr.right, pr.bottom);
        int idx = 0;
        for (HWND child = GetTopWindow(progman); child; child = GetWindow(child, GW_HWNDNEXT), ++idx) {
            wchar_t cls[128]{};
            GetClassNameW(child, cls, 127);
            RECT r{};
            GetWindowRect(child, &r);
            const LONG_PTR cs = GetWindowLongPtrW(child, GWL_STYLE);
            const LONG_PTR ces = GetWindowLongPtrW(child, GWL_EXSTYLE);
            std::fprintf(stderr, "  [%d] hwnd=%p class=%ls vis=%d rect=(%ld,%ld,%ld,%ld) style=0x%llX ex=0x%llX%s\n",
                         idx, static_cast<void*>(child), cls, IsWindowVisible(child) ? 1 : 0,
                         r.left, r.top, r.right, r.bottom,
                         static_cast<unsigned long long>(cs),
                         static_cast<unsigned long long>(ces),
                         (child == hwnd) ? " <-- SELF" : "");
        }
    }
    std::fflush(stderr);
}

int runGpuWallpaperMode(const GpuRunnerOptions& opt) {
    const bool diag = (SDL_getenv("BA_DIAG_WALLPAPER") != nullptr);
    if (diag) {
        SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_VERBOSE);
        SDL_SetLogPriority(SDL_LOG_CATEGORY_VIDEO, SDL_LOG_PRIORITY_VERBOSE);
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[GpuRunner] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    WallpaperHost host;
    GpuRuntimeState state;
    bool running = true;

    WallpaperHostCallbacks cbs{};
    cbs.onPointerDownTimed = [&](float x, float y, double ts) {
        if (state.paused) return;
        state.clickFx.onPointerDown(x, y, 1, ts);
        if (state.loaded) state.touchPhysics.onPointerDown(x, y, state.character, state.audio);
    };
    cbs.onPointerMoveTimed = [&](float x, float y, bool leftDown, double ts) {
        if (state.paused) return;
        if (leftDown) state.clickFx.onPointerMove(x, y, 1, ts);
        if (state.loaded) {
            if (state.width > 0 && state.height > 0) {
                state.character.setParallaxPointer((x / static_cast<float>(state.width)) * 2.0f - 1.0f,
                                                   (y / static_cast<float>(state.height)) * 2.0f - 1.0f);
            }
            state.touchPhysics.onPointerMove(x, y, state.character, state.audio);
        }
    };
    cbs.onPointerUpTimed = [&](float, float, double ts) {
        state.clickFx.onPointerUp(1, ts);
        if (state.loaded) state.touchPhysics.onPointerUp(state.character);
    };
    cbs.onPointerCancel = [&]() {
        state.clickFx.clearPointers();
        if (state.loaded) state.touchPhysics.onPointerUp(state.character);
    };
    cbs.onEffectivePauseChanged = [&](bool p) {
        state.paused = p;
        state.audio.setPaused(p);
        state.clickFx.setPaused(p);
        state.touchPhysics.setPaused(p);
    };
    cbs.onResize = [&](uint32_t w, uint32_t h) {
        state.handleResize(w, h);
    };
    cbs.onQuit = [&]() { running = false; };

    host.setAutoPauseEnabled(!opt.externalPolicy);
    host.setTargetFpsHint(opt.targetFps);
    HWND studioHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(opt.studioHwnd));
    if (!host.start(GetModuleHandleW(nullptr), studioHwnd, cbs, true)) {
        std::fprintf(stderr, "[GpuRunner] WallpaperHost::start failed\n");
        SDL_Quit();
        return 1;
    }

    const SDL_PropertiesID winProps = SDL_CreateProperties();
    SDL_SetPointerProperty(winProps, SDL_PROP_WINDOW_CREATE_WIN32_HWND_POINTER, host.hwnd());
    SDL_Window* window = SDL_CreateWindowWithProperties(winProps);
    SDL_DestroyProperties(winProps);
    if (!window) {
        std::fprintf(stderr, "[GpuRunner] SDL_CreateWindowWithProperties(HWND) failed: %s\n", SDL_GetError());
        host.stop();
        SDL_Quit();
        return 1;
    }

    if (diag) dumpWallpaperDiag("before_initRenderers", host, window);

    const uint32_t initW = host.width() > 0 ? host.width() : static_cast<uint32_t>(opt.width);
    const uint32_t initH = host.height() > 0 ? host.height() : static_cast<uint32_t>(opt.height);
    // Win11 24H2 Progman requires DXGI Flip-Model composition (direct3d12); Intel Vulkan WSI is dropped.
    const char* wallpaperDriver = opt.gpuDriver.empty() ? "direct3d12" : opt.gpuDriver.c_str();
    if (!state.initRenderers(window, initW, initH, opt, wallpaperDriver)) {
        state.shutdownAll();
        SDL_DestroyWindow(window);
        host.stop();
        SDL_Quit();
        return 1;
    }

    if (diag) {
        std::fprintf(stderr, "[DIAG] gpu.backend=%s swapchainFormat=%d preferDiscrete=%d\n",
                     state.gpu.backendName(), static_cast<int>(state.gpu.swapchainFormat()),
                     opt.preferDiscreteGpu ? 1 : 0);
        dumpWallpaperDiag("after_initRenderers", host, window);
    }

    if (host.defViewHwnd()) {
        SetWindowPos(host.hwnd(), host.defViewHwnd(), 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    } else {
        ShowWindow(host.hwnd(), SW_SHOWNOACTIVATE);
    }

    if (diag) dumpWallpaperDiag("after_SetWindowPos", host, window);

    PipeServer ownedPipe;
    platform::IIpcServer* activeIpc = opt.externalIpc;
    if (!activeIpc && !opt.ipcPipeName.empty()) {
        if (ownedPipe.start(PipeServer::normalizePipeName(opt.ipcPipeName), host.hwnd(), kWmAppGpuIpcWake)) {
            activeIpc = &ownedPipe;
        }
    }

    std::string loadErr;
    if (!opt.charDir.empty()) {
        if (!state.loadCharacterDir(opt.charDir, loadErr)) {
            std::fprintf(stderr, "[GpuRunner] loadCharacterDir failed: %s\n", loadErr.c_str());
        }
    }

    std::printf("{\"event\":\"ready\",\"pid\":%lu,\"pipe\":\"%s\",\"attachMode\":\"%s\",\"loaded\":%s,\"renderer\":\"%s\"}\n",
                static_cast<unsigned long>(GetCurrentProcessId()),
                ownedPipe.pipeNameUtf8().c_str(),
                host.attachModeName(),
                state.loaded ? "true" : "false",
                state.gpu.backendName());
    std::fflush(stdout);

    PerfMonitor perf;
    auto prevTime = std::chrono::steady_clock::now();

    while (running && host.isRunning()) {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                running = false;
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        state.pollIpc(
            activeIpc, running, perf,
            [&](bool p) { host.setManualPaused(p); },
            [&]() { return host.isEffectivelyPaused(); },
            [&]() { return host.attachModeName(); },
            [&](int fps) { host.setTargetFpsHint(fps); });
        if (!running) break;

        if (!opt.externalPolicy) {
            host.checkFullscreenAutoPause();
        }

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;

        if (state.paused) {
            Sleep(32);
            continue;
        }

        perf.update(dt);
        std::string hud;
        if (state.showFps) {
            char buf[64]{};
            std::snprintf(buf, sizeof(buf), "%.0f FPS | %s", perf.stats().fps, state.gpu.backendName());
            hud = buf;
        }
        state.stepAndRender(dt, hud);

        if (state.targetFps > 0) {
            const auto frameDur = std::chrono::steady_clock::now() - now;
            const auto targetDur = std::chrono::microseconds(1000000 / state.targetFps);
            if (frameDur < targetDur) {
                const auto remMs = std::chrono::duration_cast<std::chrono::milliseconds>(targetDur - frameDur).count();
                if (remMs > 0) Sleep(static_cast<DWORD>(remMs));
            }
        }
    }

    ownedPipe.stop();
    state.shutdownAll();
    SDL_DestroyWindow(window);
    host.stop();
    SDL_Quit();
    return 0;
}
#endif

} // namespace

int runGpuPlayer(const GpuRunnerOptions& opt) {
#ifdef _WIN32
    if (opt.wallpaperMode) {
        return runGpuWallpaperMode(opt);
    }
#endif

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[GpuRunner] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_ClearError();

    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (opt.wallpaperMode && !opt.smokeTest) {
        flags |= SDL_WINDOW_BORDERLESS;
    }
    SDL_Window* window = SDL_CreateWindow(
        opt.smokeTest ? "BA-L2D — SDL3 GPU Vulkan Smoke Test" : "BA-L2D — SDL3 GPU Player (Vulkan)",
        opt.width, opt.height, flags);
    if (!window) {
        std::fprintf(stderr, "[GpuRunner] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

#ifndef _WIN32
    LinuxWallpaperHost linuxHost;
    if (opt.wallpaperMode && !opt.smokeTest) {
        linuxHost.attach(window);
    }
#endif

    int pixelW = opt.width;
    int pixelH = opt.height;
    SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);

    GpuRuntimeState state;
    if (!state.initRenderers(window, static_cast<uint32_t>(pixelW), static_cast<uint32_t>(pixelH), opt)) {
        state.shutdownAll();
#ifndef _WIN32
        linuxHost.shutdown();
#endif
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    std::string loadErr;
    if (!opt.charDir.empty()) {
        if (!state.loadCharacterDir(opt.charDir, loadErr)) {
            std::fprintf(stderr, "[GpuRunner] Warning: character load failed (%s)\n", loadErr.c_str());
        }
    }

    if (opt.smokeTest) {
        constexpr int kSmokeFrames = 30;
        int errorCount = 0;
        int framesRendered = 0;
        SDL_ClearError();

        for (int f = 0; f < kSmokeFrames; ++f) {
            SDL_Event ev{};
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_EVENT_QUIT) break;
            }
            if (!state.stepAndRender(1.0f / 60.0f, "")) {
                ++errorCount;
            } else {
                ++framesRendered;
            }
            const char* sdlErr = SDL_GetError();
            if (sdlErr && *sdlErr) {
                std::fprintf(stderr, "[GpuRunner] Frame %d SDL error: %s\n", f, sdlErr);
                ++errorCount;
                SDL_ClearError();
            }
        }

        const auto& st = state.spineRenderer.lastStats();
        std::printf("[GpuSmokeTest] backend=%s size=%ux%u scene=%s msaa=%ux loaded=%s frames=%d drawCalls=%u triangles=%u softMaskPasses=%u errors=%d\n",
                    state.gpu.backendName(),
                    state.width,
                    state.height,
                    state.postProcess.bufferLabel(),
                    state.postProcess.msaaSampleCount(),
                    state.loaded ? state.charCfg.sid.c_str() : "none",
                    framesRendered,
                    st.drawCalls,
                    st.triangleCount,
                    st.softMaskPasses,
                    errorCount);
        std::fflush(stdout);

        state.shutdownAll();
#ifndef _WIN32
        linuxHost.shutdown();
#endif
        SDL_DestroyWindow(window);
        SDL_Quit();
        return (errorCount == 0 && framesRendered == kSmokeFrames) ? 0 : 1;
    }

    platform::IIpcServer* activeIpc = opt.externalIpc;
#ifdef _WIN32
    PipeServer ownedIpc;
    if (!activeIpc && !opt.ipcPipeName.empty()) {
        if (ownedIpc.start(PipeServer::normalizePipeName(opt.ipcPipeName))) {
            activeIpc = &ownedIpc;
        }
    }
#else
    UnixSocketServer ownedIpc;
    if (!activeIpc && !opt.ipcPipeName.empty()) {
        if (ownedIpc.start(UnixSocketServer::normalizeSocketPath(opt.ipcPipeName))) {
            activeIpc = &ownedIpc;
        }
    }
#endif

    // Windowed / Linux wallpaper interactive loop
    PerfMonitor perf;
    auto prevTime = std::chrono::steady_clock::now();
    bool running = true;
    bool leftDown = false;

    while (running) {
        SDL_Event ev{};
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (ev.key.key == SDLK_ESCAPE && !opt.wallpaperMode) running = false;
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_RESIZED: {
                int pw = 0, ph = 0;
                SDL_GetWindowSizeInPixels(window, &pw, &ph);
                if (pw > 0 && ph > 0) {
                    state.handleResize(static_cast<uint32_t>(pw), static_cast<uint32_t>(ph));
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                if (ev.button.button == SDL_BUTTON_LEFT && !state.paused) {
                    leftDown = true;
                    int winW = 1, winH = 1;
                    SDL_GetWindowSize(window, &winW, &winH);
                    const float px = ev.button.x * (static_cast<float>(state.width) / static_cast<float>(std::max(1, winW)));
                    const float py = ev.button.y * (static_cast<float>(state.height) / static_cast<float>(std::max(1, winH)));
                    state.clickFx.onPointerDown(px, py, 1);
                    if (state.loaded) state.touchPhysics.onPointerDown(px, py, state.character, state.audio);
                }
                break;
            case SDL_EVENT_MOUSE_MOTION: {
                if (state.paused) break;
                int winW = 1, winH = 1;
                SDL_GetWindowSize(window, &winW, &winH);
                const float px = ev.motion.x * (static_cast<float>(state.width) / static_cast<float>(std::max(1, winW)));
                const float py = ev.motion.y * (static_cast<float>(state.height) / static_cast<float>(std::max(1, winH)));
                if (leftDown) state.clickFx.onPointerMove(px, py, 1);
                if (state.loaded && state.width > 0 && state.height > 0) {
                    state.character.setParallaxPointer((px / static_cast<float>(state.width)) * 2.0f - 1.0f,
                                                       (py / static_cast<float>(state.height)) * 2.0f - 1.0f);
                    state.touchPhysics.onPointerMove(px, py, state.character, state.audio);
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    leftDown = false;
                    state.clickFx.onPointerUp(1);
                    if (state.loaded) state.touchPhysics.onPointerUp(state.character);
                }
                break;
            default:
                break;
            }
        }
        if (!running) break;

        state.pollIpc(
            activeIpc, running, perf,
            [&](bool p) {
                state.paused = p;
                state.audio.setPaused(p);
                state.clickFx.setPaused(p);
                state.touchPhysics.setPaused(p);
            },
            [&]() { return state.paused; },
            [&]() {
#ifndef _WIN32
                return linuxHost.attachModeName();
#else
                return "Windowed";
#endif
            },
            [](int) {});
        if (!running) break;

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;

        if (state.paused) {
            std::this_thread::sleep_for(std::chrono::milliseconds(32));
            continue;
        }

        perf.update(dt);
        std::string hud;
        if (state.showFps) {
            char buf[64]{};
            std::snprintf(buf, sizeof(buf), "%.0f FPS | %s", perf.stats().fps, state.gpu.backendName());
            hud = buf;
        }
        state.stepAndRender(dt, hud);

        if (state.targetFps > 0) {
            const auto frameDur = std::chrono::steady_clock::now() - now;
            const auto targetDur = std::chrono::microseconds(1000000 / state.targetFps);
            if (frameDur < targetDur) {
                std::this_thread::sleep_for(targetDur - frameDur);
            }
        }
    }

    ownedIpc.stop();
    state.shutdownAll();
#ifndef _WIN32
    linuxHost.shutdown();
#endif
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace ba
