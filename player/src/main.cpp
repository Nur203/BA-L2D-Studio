#include "audio/AudioEngine.h"
#include "core/CharacterConfig.h"
#include "core/PerfMonitor.h"
#include "core/ProjectProperties.h"
#include "gfx/ClickFxD3D11.h"
#include "gfx/D3D11Context.h"
#include "gfx/D3D11TextureLoader.h"
#include "gfx/GpuPlayerRunner.h"
#include "gfx/PostProcessD3D11.h"
#include "gfx/ShittimWallpaperRunner.h"
#include "gfx/SpineRendererD3D11.h"
#include "gfx/SubtitleRendererD3D11.h"
#include "gfx/VfxLayersD3D11.h"
#include "ipc/PipeServer.h"
#include "spine/SpineCharacter.h"
#include "spine/TouchPhysics.h"
#include "ui/DevToolsPanel.h"
#include "win/WallpaperHost.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_sdl3.h>
#include <nlohmann/json.hpp>
#include <spine/spine.h>

#include <d3dcompiler.h>
#include <windows.h>
#include <dbghelp.h>
#include <shellapi.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

namespace {

wchar_t g_crashLogPath[MAX_PATH]{};

void writeRaw(HANDLE file, const char* text, size_t len) {
    if (file != INVALID_HANDLE_VALUE && len > 0) {
        DWORD written = 0;
        WriteFile(file, text, static_cast<DWORD>(len), &written, nullptr);
    }
    if (len > 0) {
        std::fwrite(text, 1, len, stderr);
    }
}

void writeCrashLog(const char* reason, DWORD exceptionCode, void* exceptionAddr, CONTEXT* ctx) {
    HANDLE file = INVALID_HANDLE_VALUE;
    if (g_crashLogPath[0] != L'\0') {
        file = CreateFileW(g_crashLogPath, GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                           CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }

    SYSTEMTIME st{};
    GetSystemTime(&st);
    char buf[1024];
    int n = std::snprintf(
        buf, sizeof(buf),
        "=== BA-L2D-Windows Crash Report ===\r\n"
        "Time (UTC): %04u-%02u-%02u %02u:%02u:%02u.%03u\r\n"
        "Reason: %s\r\n"
        "ExceptionCode: 0x%08lX\r\n"
        "ExceptionAddr: 0x%p\r\n"
        "ThreadId: %lu\r\n",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
        reason ? reason : "unknown",
        static_cast<unsigned long>(exceptionCode),
        exceptionAddr,
        static_cast<unsigned long>(GetCurrentThreadId()));
    if (n > 0) writeRaw(file, buf, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(buf) - 1))));

#if defined(_M_X64)
    if (ctx) {
        n = std::snprintf(
            buf, sizeof(buf),
            "RIP=0x%016llX RSP=0x%016llX RBP=0x%016llX\r\n"
            "RAX=0x%016llX RCX=0x%016llX RDX=0x%016llX\r\n",
            static_cast<unsigned long long>(ctx->Rip),
            static_cast<unsigned long long>(ctx->Rsp),
            static_cast<unsigned long long>(ctx->Rbp),
            static_cast<unsigned long long>(ctx->Rax),
            static_cast<unsigned long long>(ctx->Rcx),
            static_cast<unsigned long long>(ctx->Rdx));
        if (n > 0) writeRaw(file, buf, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(buf) - 1))));
    }
#endif

    writeRaw(file, "\r\nStack Trace:\r\n", 16);
    HANDLE proc = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_LOAD_LINES);
    const BOOL symOk = SymInitialize(proc, nullptr, TRUE);

    DWORD64 frames[64]{};
    WORD frameCount = 0;
#if defined(_M_X64)
    if (ctx) {
        CONTEXT ctxCopy = *ctx;
        STACKFRAME64 sf{};
        sf.AddrPC.Offset = ctxCopy.Rip;
        sf.AddrPC.Mode = AddrModeFlat;
        sf.AddrFrame.Offset = ctxCopy.Rbp;
        sf.AddrFrame.Mode = AddrModeFlat;
        sf.AddrStack.Offset = ctxCopy.Rsp;
        sf.AddrStack.Mode = AddrModeFlat;
        while (frameCount < 64 &&
               StackWalk64(IMAGE_FILE_MACHINE_AMD64, proc, GetCurrentThread(), &sf,
                           &ctxCopy, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr)) {
            if (sf.AddrPC.Offset == 0) break;
            frames[frameCount++] = sf.AddrPC.Offset;
        }
    } else
#endif
    {
        void* addrs[64]{};
        frameCount = CaptureStackBackTrace(0, 64, addrs, nullptr);
        for (WORD i = 0; i < frameCount; ++i) {
            frames[i] = reinterpret_cast<DWORD64>(addrs[i]);
        }
    }

    alignas(SYMBOL_INFO) char symBuf[sizeof(SYMBOL_INFO) + 256]{};
    auto* sym = reinterpret_cast<SYMBOL_INFO*>(symBuf);
    sym->SizeOfStruct = sizeof(SYMBOL_INFO);
    sym->MaxNameLen = 255;

    for (WORD i = 0; i < frameCount; ++i) {
        const DWORD64 addr = frames[i];
        const char* modName = "<unknown>";
        const char* symName = "<nosym>";
        DWORD64 symDisp = 0;
        const char* fileName = "";
        DWORD lineNum = 0;

        IMAGEHLP_MODULE64 modInfo{};
        modInfo.SizeOfStruct = sizeof(modInfo);
        if (symOk && SymGetModuleInfo64(proc, addr, &modInfo)) {
            modName = modInfo.ModuleName;
        }
        if (symOk && SymFromAddr(proc, addr, &symDisp, sym)) {
            symName = sym->Name;
        }
        IMAGEHLP_LINE64 lineInfo{};
        lineInfo.SizeOfStruct = sizeof(lineInfo);
        DWORD lineDisp = 0;
        if (symOk && SymGetLineFromAddr64(proc, addr, &lineDisp, &lineInfo)) {
            fileName = lineInfo.FileName;
            lineNum = lineInfo.LineNumber;
        }

        if (lineNum > 0 && fileName[0] != '\0') {
            n = std::snprintf(buf, sizeof(buf), "#%02u 0x%016llX %s!%s+0x%llX (%s:%lu)\r\n",
                              static_cast<unsigned>(i),
                              static_cast<unsigned long long>(addr),
                              modName, symName,
                              static_cast<unsigned long long>(symDisp),
                              fileName, static_cast<unsigned long>(lineNum));
        } else {
            n = std::snprintf(buf, sizeof(buf), "#%02u 0x%016llX %s!%s+0x%llX\r\n",
                              static_cast<unsigned>(i),
                              static_cast<unsigned long long>(addr),
                              modName, symName,
                              static_cast<unsigned long long>(symDisp));
        }
        if (n > 0) writeRaw(file, buf, static_cast<size_t>(std::min<int>(n, static_cast<int>(sizeof(buf) - 1))));
    }

    if (symOk) SymCleanup(proc);
    if (file != INVALID_HANDLE_VALUE) {
        FlushFileBuffers(file);
        CloseHandle(file);
    }
    std::fflush(stderr);
}

LONG WINAPI unhandledExceptionFilter(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        writeCrashLog("Unhandled SEH Exception",
                      ep->ExceptionRecord->ExceptionCode,
                      ep->ExceptionRecord->ExceptionAddress,
                      ep->ContextRecord);
    } else {
        writeCrashLog("Unhandled SEH Exception (null EXCEPTION_POINTERS)", 0, nullptr, nullptr);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

void installCrashHandler() {
    DWORD len = GetModuleFileNameW(nullptr, g_crashLogPath, MAX_PATH);
    if (len > 0 && len < MAX_PATH) {
        wchar_t* lastSlash = nullptr;
        for (DWORD i = 0; i < len; ++i) {
            if (g_crashLogPath[i] == L'\\' || g_crashLogPath[i] == L'/') lastSlash = &g_crashLogPath[i];
        }
        if (lastSlash) {
            const wchar_t* kName = L"crash.log";
            const size_t avail = static_cast<size_t>(MAX_PATH - (lastSlash + 1 - g_crashLogPath));
            wcsncpy_s(lastSlash + 1, avail, kName, _TRUNCATE);
        } else {
            wcsncpy_s(g_crashLogPath, MAX_PATH, L"crash.log", _TRUNCATE);
        }
    } else {
        wcsncpy_s(g_crashLogPath, MAX_PATH, L"crash.log", _TRUNCATE);
    }

    SetUnhandledExceptionFilter(unhandledExceptionFilter);
    std::set_terminate([]() {
        writeCrashLog("std::terminate", 0, nullptr, nullptr);
        std::abort();
    });
}

struct AppOptions {
    std::filesystem::path charDir = R"(C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects\akaneunil2d)";
    ba::GpuPreference gpuPref = ba::GpuPreference::MinimumPower;
    bool vsync = true;
    bool skipIntro = false;
    bool hasScale = false;
    float scale = 0.8f;
    bool hasOffsetX = false;
    float offsetX = 0.0f;
    bool hasOffsetY = false;
    float offsetY = 50.0f;
    bool hasParallax = false;
    bool enableParallax = false;
    float parallaxStrength = 0.0f;
    bool ecoMode = false;
    int width = 1280;
    int height = 720;
    float smokeTestSec = 0.0f;
    float smokeStepDt = 0.0f;
    bool phase2Test = false;
    bool phase3Test = false;
    bool phase4Test = false;
    bool stressInteract = false;
    bool wallpaperMode = false;
    bool studioMode = false;
    bool studioViewport = false;
    bool hasTargetFps = false;
    int targetFps = 60;
    bool muted = false;
    bool hasShowFps = false;
    bool showFps = false;
    std::string ipcPipeName;
    std::filesystem::path templateDir;
    std::filesystem::path inspectSkelPath;
    uint64_t studioHwnd = 0;
    uint64_t parentHwnd = 0;
    bool externalPolicy = false;
    bool disableClickFx = false;
    std::string renderer = "d3d11";
    std::string gpuDriver;
    bool smokeTestFlag = false;
    std::string shittimTheme;
    std::filesystem::path shittimDir;
    std::filesystem::path devtoolsJsonPath;
    std::string subtitleDisplayMode = "memorial";
    bool shittimBgmEnabled = true;
    float shittimBgmVolume = 0.35f;
    std::string shittimBgmTrack = "aoharu";
};

AppOptions parseArgs(const std::vector<std::string>& args) {
    AppOptions opt;
    for (size_t i = 1; i < args.size(); ++i) {
        const std::string& arg = args[i];
        if ((arg == "--char" || arg == "-c") && i + 1 < args.size()) {
            opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
        } else if (arg == "--wallpaper") {
            opt.wallpaperMode = true;
            if (i + 1 < args.size() && !args[i + 1].empty() && args[i + 1][0] != '-') {
                opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
            }
        } else if (arg == "--studio") {
            opt.studioMode = true;
            if (i + 1 < args.size() && !args[i + 1].empty() && args[i + 1][0] != '-') {
                opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
            }
        } else if (arg == "--studio-viewport") {
            opt.studioViewport = true;
        } else if (arg == "--fps" && i + 1 < args.size()) {
            opt.hasTargetFps = true;
            opt.targetFps = std::clamp(std::stoi(args[++i]), 0, 240);
        } else if (arg == "--muted" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            opt.muted = (val == "1" || val == "true" || val == "TRUE");
        } else if (arg == "--ipc" && i + 1 < args.size()) {
            opt.ipcPipeName = args[++i];
        } else if (arg == "--template-dir" && i + 1 < args.size()) {
            opt.templateDir = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
        } else if (arg == "--studio-hwnd" && i + 1 < args.size()) {
            opt.studioHwnd = std::strtoull(args[++i].c_str(), nullptr, 10);
        } else if (arg == "--parent-hwnd" && i + 1 < args.size()) {
            opt.parentHwnd = std::strtoull(args[++i].c_str(), nullptr, 10);
        } else if (arg == "--external-policy") {
            opt.externalPolicy = true;
        } else if (arg == "--no-click-fx") {
            opt.disableClickFx = true;
        } else if (arg == "--show-fps") {
            opt.hasShowFps = true;
            opt.showFps = true;
        } else if (arg == "--gpu" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            if (val == "high" || val == "dgpu") {
                opt.gpuPref = ba::GpuPreference::HighPerformance;
            }
        } else if (arg == "--vsync" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            opt.vsync = (val != "0" && val != "false");
        } else if (arg == "--skip-intro") {
            opt.skipIntro = true;
        } else if (arg == "--eco") {
            opt.ecoMode = true;
        } else if (arg == "--width" && i + 1 < args.size()) {
            opt.width = std::max(320, std::stoi(args[++i]));
        } else if (arg == "--height" && i + 1 < args.size()) {
            opt.height = std::max(240, std::stoi(args[++i]));
        } else if (arg == "--scale" && i + 1 < args.size()) {
            opt.hasScale = true;
            opt.scale = std::stof(args[++i]);
        } else if (arg == "--offset-x" && i + 1 < args.size()) {
            opt.hasOffsetX = true;
            opt.offsetX = std::stof(args[++i]);
        } else if (arg == "--offset-y" && i + 1 < args.size()) {
            opt.hasOffsetY = true;
            opt.offsetY = std::stof(args[++i]);
        } else if (arg == "--parallax") {
            opt.hasParallax = true;
            opt.enableParallax = true;
        } else if (arg == "--parallax-strength" && i + 1 < args.size()) {
            opt.parallaxStrength = std::stof(args[++i]);
        } else if (arg == "--renderer" && i + 1 < args.size()) {
            opt.renderer = args[++i];
        } else if (arg == "--gpu-driver" && i + 1 < args.size()) {
            opt.gpuDriver = args[++i];
        } else if (arg == "--smoke-test") {
            opt.smokeTestFlag = true;
            if (i + 1 < args.size() && !args[i + 1].empty() && args[i + 1][0] != '-') {
                char* endPtr = nullptr;
                const float v = std::strtof(args[i + 1].c_str(), &endPtr);
                if (endPtr && *endPtr == '\0' && v > 0.0f) {
                    opt.smokeTestSec = v;
                    ++i;
                }
            }
        } else if (arg == "--smoke-step" && i + 1 < args.size()) {
            opt.smokeStepDt = std::stof(args[++i]);
        } else if (arg == "--phase2-test") {
            opt.phase2Test = true;
        } else if (arg == "--phase3-test") {
            opt.phase3Test = true;
        } else if (arg == "--phase4-test") {
            opt.phase4Test = true;
        } else if (arg == "--inspect-skel" && i + 1 < args.size()) {
            opt.inspectSkelPath = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
        } else if (arg == "--shittim-theme" && i + 1 < args.size()) {
            opt.shittimTheme = args[++i];
        } else if (arg == "--shittim-dir" && i + 1 < args.size()) {
            opt.shittimDir = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
        } else if (arg == "--devtools-json" && i + 1 < args.size()) {
            opt.devtoolsJsonPath = std::filesystem::path(reinterpret_cast<const char8_t*>(args[++i].c_str()));
        } else if (arg == "--subtitle-mode" && i + 1 < args.size()) {
            const std::string m = args[++i];
            opt.subtitleDisplayMode = (m == "bubble") ? "bubble" : "memorial";
        } else if (arg == "--bgm-enabled" && i + 1 < args.size()) {
            const std::string& val = args[++i];
            opt.shittimBgmEnabled = (val != "0" && val != "false" && val != "off");
        } else if (arg == "--bgm-volume" && i + 1 < args.size()) {
            char* endPtr = nullptr;
            const float v = std::strtof(args[++i].c_str(), &endPtr);
            if (endPtr && *endPtr == '\0' && std::isfinite(v)) {
                opt.shittimBgmVolume = std::clamp(v, 0.0f, 1.0f);
            }
        } else if (arg == "--bgm-track" && i + 1 < args.size()) {
            const std::string& t = args[++i];
            if (!t.empty()) opt.shittimBgmTrack = t;
        } else if (arg == "--stress-interact") {
            opt.stressInteract = true;
        } else if (!arg.empty() && arg[0] != '-') {
            opt.charDir = std::filesystem::path(reinterpret_cast<const char8_t*>(arg.c_str()));
        }
    }
    return opt;
}

AppOptions parseArgsFromWin32(int argc, char** argv) {
    int wargc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    std::vector<std::string> args;
    if (wargv && wargc > 0) {
        args.reserve(static_cast<size_t>(wargc));
        for (int i = 0; i < wargc; ++i) {
            args.push_back(ba::wideToUtf8(wargv[i]));
        }
        LocalFree(wargv);
    } else {
        args.reserve(static_cast<size_t>(argc));
        for (int i = 0; i < argc; ++i) {
            args.emplace_back(argv[i] ? argv[i] : "");
        }
    }
    return parseArgs(args);
}

std::filesystem::path getExeDir() {
    wchar_t buf[MAX_PATH]{};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len == 0) return std::filesystem::current_path();
    return std::filesystem::path(buf).parent_path();
}

std::filesystem::path resolveShittimDir(const std::filesystem::path& explicitDir,
                                        const std::filesystem::path& exeDir) {
    if (!explicitDir.empty()) return explicitDir;
    std::error_code ec;
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    const std::filesystem::path candidates[] = {
        exeDir / "assets" / "shittim",
        exeDir / ".." / "studio" / "assets" / "shittim",
        exeDir / ".." / ".." / ".." / ".." / "studio" / "assets" / "shittim",
        cwd / "assets" / "shittim",
        cwd / "studio" / "assets" / "shittim",
        cwd / ".." / "studio" / "assets" / "shittim",
    };
    for (const auto& c : candidates) {
        if (std::filesystem::is_directory(c, ec) && !ec) {
            return std::filesystem::weakly_canonical(c, ec);
        }
    }
    return exeDir / "assets" / "shittim";
}

struct StageBlitD3D11 {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_stageTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_stageRtv;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_stageSrv;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rast;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depth;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendOpaque;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    bool m_pipelineReady = false;

    bool initPipeline(ID3D11Device* device) {
        if (m_pipelineReady) return true;
        static constexpr const char kHlsl[] = R"(
Texture2D gTex : register(t0);
SamplerState gSamp : register(s0);
struct VSOut { float4 pos : SV_POSITION; float2 uv : TEXCOORD0; };
VSOut VSMain(uint vid : SV_VertexID) {
    VSOut o;
    float2 p = float2((vid == 1) ? 3.0f : -1.0f, (vid == 2) ? -3.0f : 1.0f);
    o.pos = float4(p, 0.0f, 1.0f);
    o.uv = float2((p.x + 1.0f) * 0.5f, (1.0f - p.y) * 0.5f);
    return o;
}
float4 PSMain(VSOut i) : SV_TARGET {
    return float4(gTex.Sample(gSamp, i.uv).rgb, 1.0f);
}
)";
        Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
        if (FAILED(D3DCompile(kHlsl, sizeof(kHlsl) - 1, "stage_blit_inline", nullptr, nullptr,
                              "VSMain", "vs_5_0", 0, 0, &vsBlob, &errBlob))) {
            return false;
        }
        if (FAILED(D3DCompile(kHlsl, sizeof(kHlsl) - 1, "stage_blit_inline", nullptr, nullptr,
                              "PSMain", "ps_5_0", 0, 0, &psBlob, &errBlob))) {
            return false;
        }
        if (FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) {
            return false;
        }
        if (FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) {
            return false;
        }

        D3D11_SAMPLER_DESC sd{};
        sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sd.MaxLOD = D3D11_FLOAT32_MAX;
        if (FAILED(device->CreateSamplerState(&sd, &m_sampler))) return false;

        D3D11_RASTERIZER_DESC rd{};
        rd.FillMode = D3D11_FILL_SOLID;
        rd.CullMode = D3D11_CULL_NONE;
        rd.DepthClipEnable = TRUE;
        rd.ScissorEnable = FALSE;
        if (FAILED(device->CreateRasterizerState(&rd, &m_rast))) return false;

        D3D11_DEPTH_STENCIL_DESC dd{};
        dd.DepthEnable = FALSE;
        dd.StencilEnable = FALSE;
        if (FAILED(device->CreateDepthStencilState(&dd, &m_depth))) return false;

        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].BlendEnable = FALSE;
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        if (FAILED(device->CreateBlendState(&bd, &m_blendOpaque))) return false;

        m_pipelineReady = true;
        return true;
    }

    bool ensureReady(ID3D11Device* device, uint32_t w, uint32_t h) {
        if (!device || w == 0 || h == 0) return false;
        if (!initPipeline(device)) return false;
        if (m_stageTex && m_width == w && m_height == h) return true;

        releaseTarget();
        D3D11_TEXTURE2D_DESC td{};
        td.Width = w;
        td.Height = h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(device->CreateTexture2D(&td, nullptr, &m_stageTex))) return false;
        if (FAILED(device->CreateRenderTargetView(m_stageTex.Get(), nullptr, &m_stageRtv))) {
            releaseTarget();
            return false;
        }
        if (FAILED(device->CreateShaderResourceView(m_stageTex.Get(), nullptr, &m_stageSrv))) {
            releaseTarget();
            return false;
        }
        m_width = w;
        m_height = h;
        return true;
    }

    void releaseTarget() {
        m_stageSrv.Reset();
        m_stageRtv.Reset();
        m_stageTex.Reset();
        m_width = 0;
        m_height = 0;
    }

    void shutdown() {
        releaseTarget();
        m_blendOpaque.Reset();
        m_depth.Reset();
        m_rast.Reset();
        m_sampler.Reset();
        m_ps.Reset();
        m_vs.Reset();
        m_pipelineReady = false;
    }

    ID3D11RenderTargetView* rtv() const { return m_stageRtv.Get(); }

    void blit(ID3D11DeviceContext* ctx, const ba::StageViewportRect& stage, uint32_t fullW, uint32_t fullH) const {
        if (!ctx || !m_stageSrv || !m_pipelineReady) return;
        D3D11_VIEWPORT vp{stage.physX, stage.physY, stage.physW, stage.physH, 0.0f, 1.0f};
        ctx->RSSetViewports(1, &vp);
        ctx->GSSetShader(nullptr, nullptr, 0);
        ctx->HSSetShader(nullptr, nullptr, 0);
        ctx->DSSetShader(nullptr, nullptr, 0);
        ctx->RSSetState(m_rast.Get());
        ctx->OMSetDepthStencilState(m_depth.Get(), 0);
        const float bf[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        ctx->OMSetBlendState(m_blendOpaque.Get(), bf, 0xFFFFFFFF);
        ctx->IASetInputLayout(nullptr);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        ctx->VSSetShader(m_vs.Get(), nullptr, 0);
        ctx->PSSetShader(m_ps.Get(), nullptr, 0);
        ID3D11ShaderResourceView* srv = m_stageSrv.Get();
        ctx->PSSetShaderResources(0, 1, &srv);
        ID3D11SamplerState* samp = m_sampler.Get();
        ctx->PSSetSamplers(0, 1, &samp);
        ctx->Draw(3, 0);
        ID3D11ShaderResourceView* nullSrv = nullptr;
        ctx->PSSetShaderResources(0, 1, &nullSrv);
        D3D11_VIEWPORT fullVp{0.0f, 0.0f, static_cast<float>(fullW), static_cast<float>(fullH), 0.0f, 1.0f};
        ctx->RSSetViewports(1, &fullVp);
    }
};

void drawRotatedHitboxOverlay(ImDrawList* dl, const ba::DebugHitboxRect& box) {
    const float c = std::cos(box.angle);
    const float s = std::sin(box.angle);
    const ImVec2 localCorners[4] = {
        {-box.halfW, -box.halfH},
        { box.halfW, -box.halfH},
        { box.halfW,  box.halfH},
        {-box.halfW,  box.halfH},
    };
    ImVec2 pts[4];
    for (int i = 0; i < 4; ++i) {
        pts[i].x = box.centerX + localCorners[i].x * c - localCorners[i].y * s;
        pts[i].y = box.centerY + localCorners[i].x * s + localCorners[i].y * c;
    }
    const ImU32 fill = box.rgbaColor;
    const ImU32 col = box.active ? IM_COL32(255, 255, 255, 255) : IM_COL32(255, 255, 255, 210);
    dl->AddConvexPolyFilled(pts, 4, fill);
    dl->AddPolyline(pts, 4, col, ImDrawFlags_Closed, 2.0f);
    dl->AddText(ImVec2(box.centerX - 36.0f, box.centerY - 7.0f), IM_COL32(255, 255, 255, 255), box.label.c_str());
}

int runPhase2Test(ba::D3D11Context& gfx, ba::SubtitleRendererD3D11& subRenderer) {
    const std::filesystem::path kLibRoot =
        R"(C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects)";
    auto fail = [](const char* name, const std::string& detail) -> int {
        std::fprintf(stderr, "{\"ok\":false,\"failed\":\"%s\",\"detail\":\"%s\"}\n", name, detail.c_str());
        return 1;
    };
    auto check = [&](bool cond, const char* name, const std::string& detail = "") -> bool {
        if (!cond) {
            fail(name, detail);
            return false;
        }
        return true;
    };

    // Part A: Unit math & subtitle formatting/state checks
    if (!check(ba::TouchPhysics::checkInBounds(105.0f, 100.0f, 100.0f, 100.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f),
               "bounds_axis_inside")) return 1;
    if (!check(!ba::TouchPhysics::checkInBounds(111.0f, 100.0f, 100.0f, 100.0f, 10.0f, 10.0f, 0.0f, 0.0f, 0.0f),
               "bounds_axis_outside")) return 1;

    // 45-degree rotated box: (20, 0) lies outside halfW=18? Actually rotated into local: (14.14, -14.14), outside halfH=10
    constexpr float kPi4 = 0.78539816f;
    if (!check(ba::TouchPhysics::checkInBounds(100.0f + 15.0f, 100.0f + 15.0f, 100.0f, 100.0f, 25.0f, 6.0f, 0.0f, 0.0f, kPi4),
               "bounds_rot45_along_major_axis")) return 1;
    if (!check(!ba::TouchPhysics::checkInBounds(100.0f + 15.0f, 100.0f - 15.0f, 100.0f, 100.0f, 25.0f, 6.0f, 0.0f, 0.0f, kPi4),
               "bounds_rot45_off_axis")) return 1;
    // Offset + steep negative angle (ajitani_hifumi(r style)
    if (!check(ba::TouchPhysics::checkInBounds(100.0f + 10.0f, 100.0f - 5.0f, 100.0f, 100.0f, 20.0f, 10.0f, 10.0f, -5.0f, -1.1042f),
               "bounds_offset_center")) return 1;

    // formatSubtitleLine parity
    if (!check(ba::TouchPhysics::formatSubtitleLine("  \xE2\x80\x94 Hello\\nWorld \r\n ") == "Hello\nWorld",
               "format_emdash_and_newlines")) return 1;
    if (!check(ba::TouchPhysics::formatSubtitleLine("- Test line") == "Test line",
               "format_ascii_dash")) return 1;

    // Subtitle dedup (0.5s), UTF-8 typewriter (28ms/char), append, 3rd line replace, reset, pause freeze
    {
        ba::TouchPhysics tp;
        ba::SubtitleLine l1{"Talk_01", "a.ogg", "Hi\xE2\x80\xA6ok", false, false, 0.0f, {}};
        ba::SubtitleLine l2{"Talk_01", "b.ogg", "Line2", true, false, 0.0f, {}};
        ba::SubtitleLine l3{"Talk_01", "c.ogg", "Line3", true, false, 0.0f, {}};
        ba::SubtitleLine l4{"Talk_01", "d.ogg", "Reset", false, true, 0.0f, {}};
        tp.beginSubtitleSession(1, "Talk_01");
        tp.showSubtitle(l1, 1, "Talk_01", "a.ogg", 0.0f);
        tp.updateSubtitles(0.03f);
        if (!check(tp.displayedSubtitles().size() == 1 && tp.displayedSubtitles()[0].visibleCodepoints == 2,
                   "sub_utf8_typewriter_step")) return 1;
        // Dedup within 0.5s should ignore re-trigger of a.ogg
        tp.showSubtitle(l1, 1, "Talk_01", "a.ogg", 0.0f);
        if (!check(tp.displayedSubtitles()[0].visibleCodepoints == 2, "sub_dedup_500ms")) return 1;
        // Pause freezes typewriter
        tp.setPaused(true);
        tp.updateSubtitles(1.0f);
        if (!check(tp.displayedSubtitles()[0].visibleCodepoints == 2, "sub_pause_freeze")) return 1;
        tp.setPaused(false);
        // Append snaps line 1 full and starts line 2
        tp.showSubtitle(l2, 1, "Talk_01", "b.ogg", 0.0f);
        if (!check(tp.displayedSubtitles().size() == 2 &&
                       tp.displayedSubtitles()[0].visibleText() == "Hi\xE2\x80\xA6ok",
                   "sub_append_two_lines")) return 1;
        // 3rd line starts a fresh page matching useSubtitles.js (linesHistory.length === 1 required to append)
        tp.showSubtitle(l3, 1, "Talk_01", "c.ogg", 0.0f);
        if (!check(tp.displayedSubtitles().size() == 1 && tp.displayedSubtitles()[0].full == "Line3",
                   "sub_third_line_new_page")) return 1;
        // reset: true clears back to 1 line
        tp.showSubtitle(l4, 1, "Talk_01", "d.ogg", 0.0f);
        if (!check(tp.displayedSubtitles().size() == 1 && tp.displayedSubtitles()[0].full == "Reset",
                   "sub_reset_flag")) return 1;
    }

    ba::AudioEngine audio;
    audio.init();
    audio.setMuted(true);

    auto loadChar = [&](const char* folder, ba::SpineCharacter& ch, ba::TouchPhysics& tp) -> bool {
        ba::CharacterConfig cfg = ba::loadCharacterConfig(kLibRoot / folder);
        if (!cfg.valid) return false;
        ch.resizeViewport(1280.0f, 720.0f);
        if (!ch.load(std::make_unique<ba::D3D11TextureLoader>(gfx.device()), cfg, false)) return false;
        ch.update(0.016f);
        tp.bindCharacter(ch);
        ch.setEventCallback([&](const std::string& val, const std::string& evName) {
            tp.onSpineEvent(val, evName, ch, audio);
        });
        ch.setTalkCompleteCallback([&]() {
            tp.onTalkAnimationComplete();
        });
        return true;
    };

    auto stepFrames = [&](ba::SpineCharacter& ch, ba::TouchPhysics& tp, int n, float dt) {
        for (int i = 0; i < n; ++i) {
            ch.update(dt,
                      [&]() { tp.clearAppliedTouchOffset(ch); },
                      [&]() { tp.stepSpring(dt, ch); });
            tp.updateSubtitles(dt);
            audio.update(dt);
        }
    };

    // Part B1: arisbattlel2d — pat2Bounds + pat2Physics mode:"follow" + clamp + release + look
    float arisPat2MaxDisp = 0.0f;
    float arisPat2AfterRelease = 0.0f;
    {
        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        if (!check(loadChar("arisbattlel2d", ch, tp), "load_arisbattlel2d")) return 1;
        auto it = ch.touchBoneMap().find("pat2");
        if (!check(it != ch.touchBoneMap().end() && ch.config().hasPat2Physics &&
                       ch.config().pat2Physics.mode == "follow",
                   "aris_pat2_config")) return 1;
        if (!check(ch.isTrack0Idle(), "aris_track0_idle")) return 1;

        const auto& hb = ch.config().pat2Bounds;
        const float px = it->second.screenX + hb.offsetX * 1280.0f;
        const float py = it->second.screenY + hb.offsetY * 720.0f;
        tp.onPointerDown(px, py, ch, audio);
        if (!check(tp.activeState() == ba::InteractionState::Pat2, "aris_pat2_hit")) return 1;
        // Drag far right to hit maxX clamp
        tp.onPointerMove(px + 900.0f, py - 200.0f, ch, audio);
        stepFrames(ch, tp, 25, 1.0f / 60.0f);
        arisPat2MaxDisp = std::hypot(tp.smoothedDx(), tp.smoothedDy());
        if (!check(arisPat2MaxDisp > 1.0f, "aris_pat2_follow_displaced")) return 1;

        // Release and verify smooth spring decay back to 0
        tp.onPointerUp(ch);
        if (!check(tp.isReleasing(), "aris_pat2_releasing")) return 1;
        stepFrames(ch, tp, 60, 1.0f / 60.0f);
        arisPat2AfterRelease = std::hypot(tp.smoothedDx(), tp.smoothedDy());
        if (!check(!tp.isReleasing() && arisPat2AfterRelease < 0.2f, "aris_pat2_release_settled")) return 1;

        // World/local round-trip on real parented bone
        float wdx = 0.0f, wdy = 0.0f, ldx = 0.0f, ldy = 0.0f;
        ba::TouchPhysics::worldDeltaToLocal(it->second.bone, 12.5f, -7.25f, ch.skeleton(), ldx, ldy);
        ba::TouchPhysics::localDeltaToWorld(it->second.bone, ldx, ldy, ch.skeleton(), wdx, wdy);
        if (!check(std::abs(wdx - 12.5f) < 0.05f && std::abs(wdy + 7.25f) < 0.05f,
                   "world_local_roundtrip")) return 1;

        // Synthetic followBones wildcard + ancestor dedup + zero-drift clearAppliedTouchOffset check
        auto& mutCfg = ch.mutableConfig();
        std::string ctrlName = it->second.controlBone ? it->second.controlBone->getData().getName().buffer() : "";
        if (!ctrlName.empty()) {
            mutCfg.pat2Physics.followBones = {"Hair*", "Hand*"};
            tp.onPointerDown(px, py, ch, audio);
            tp.onPointerMove(px + 200.0f, py, ch, audio);
            stepFrames(ch, tp, 5, 1.0f / 60.0f);
            const size_t offsets = tp.appliedOffsetCount();
            tp.onPointerUp(ch);
            stepFrames(ch, tp, 50, 1.0f / 60.0f);
            if (!check(offsets >= 1, "aris_follow_bones_applied")) return 1;
        }
    }

    // Part B2: koyukipajama — separate hitbox vs control bones (emoji_02 -> L_pinky_finger_3b6)
    bool koyukiSplitBoneOk = false;
    {
        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        if (!check(loadChar("koyukipajama", ch, tp), "load_koyukipajama")) return 1;
        auto it = ch.touchBoneMap().find("pat2");
        if (!check(it != ch.touchBoneMap().end() && it->second.bone != it->second.controlBone,
                   "koyuki_split_hitbox_control")) return 1;
        const auto& hb = ch.config().pat2Bounds;
        tp.onPointerDown(it->second.screenX + hb.offsetX * 1280.0f,
                         it->second.screenY + hb.offsetY * 720.0f, ch, audio);
        koyukiSplitBoneOk = (tp.activeState() == ba::InteractionState::Pat2 &&
                             tp.activeBone() == it->second.controlBone);
        if (!check(koyukiSplitBoneOk, "koyuki_pat2_targets_control_bone")) return 1;
        tp.onPointerUp(ch);
    }

    // Part B3: ajitani_hifumi(r — steeply rotated hitboxes + pat2 without pat2Physics fallback
    bool hifumiPat2Ok = false;
    {
        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        if (!check(loadChar("ajitani_hifumi(r", ch, tp), "load_hifumi")) return 1;
        if (!check(!ch.config().hasPat2Physics, "hifumi_no_pat2_physics")) return 1;
        auto it = ch.touchBoneMap().find("pat2");
        if (!check(it != ch.touchBoneMap().end(), "hifumi_pat2_bone")) return 1;
        const auto& hb = ch.config().pat2Bounds;
        tp.onPointerDown(it->second.screenX + hb.offsetX * 1280.0f,
                         it->second.screenY + hb.offsetY * 720.0f, ch, audio);
        hifumiPat2Ok = (tp.activeState() == ba::InteractionState::Pat2);
        if (!check(hifumiPat2Ok, "hifumi_rotated_pat2_hit")) return 1;
        tp.onPointerMove(it->second.screenX + 120.0f, it->second.screenY - 80.0f, ch, audio);
        stepFrames(ch, tp, 10, 1.0f / 60.0f);
        if (!check(std::hypot(tp.smoothedDx(), tp.smoothedDy()) > 0.5f, "hifumi_pat2_fallback_moves")) return 1;
        tp.onPointerUp(ch);
    }

    // Part B4: keikeil2d — cheekBounds + radial pull + damped spring release
    bool keikeiCheekOk = false;
    {
        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        if (!check(loadChar("keikeil2d", ch, tp), "load_keikeil2d")) return 1;
        auto it = ch.touchBoneMap().find("cheek");
        if (!check(it != ch.touchBoneMap().end(), "keikei_cheek_bone")) return 1;
        const auto& hb = ch.config().cheekBounds;
        const float px = it->second.screenX + hb.offsetX * 1280.0f;
        const float py = it->second.screenY + hb.offsetY * 720.0f;
        tp.onPointerDown(px, py, ch, audio);
        keikeiCheekOk = (tp.activeState() == ba::InteractionState::Cheek);
        if (!check(keikeiCheekOk, "keikei_cheek_hit")) return 1;
        tp.onPointerMove(px - 150.0f, py + 40.0f, ch, audio);
        stepFrames(ch, tp, 12, 1.0f / 60.0f);
        tp.onPointerUp(ch);
        if (tp.isReleasing()) {
            stepFrames(ch, tp, 80, 1.0f / 60.0f);
        }
        if (!check(!tp.isReleasing(), "keikei_cheek_spring_settled")) return 1;
    }

    // Part B5: akaneunil2d — talk lock, real Spine EventType_Event -> Ogg Opus voice + BGM duck + 2-line subtitle + D2D/DWrite draw
    float akaneVoiceDurMs = 0.0f;
    float akaneMinDuck = 1.0f;
    bool akaneBgmPlaying = false;
    float akaneBgmCursorSec = 0.0f;
    uint64_t akaneSubRasterized = 0;
    size_t akaneMaxSubLines = 0;
    size_t akaneVoiceMapSize = 0;
    {
        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        if (!check(loadChar("akaneunil2d", ch, tp), "load_akaneunil2d")) return 1;
        akaneVoiceMapSize = tp.voiceMapSize();
        audio.setMuted(true);
        const ULONGLONG bgmStartMs = GetTickCount64();
        if (!ch.config().bgmPath.empty()) {
            audio.playBgm(ch.config().bgmPath, true);
        }
        auto it = ch.touchBoneMap().find("talk");
        if (!check(it != ch.touchBoneMap().end(), "akane_talk_bone")) return 1;
        const auto& hb = ch.config().talkBounds;
        const float px = it->second.screenX + hb.offsetX * 1280.0f;
        const float py = it->second.screenY + hb.offsetY * 720.0f;

        tp.onPointerDown(px, py, ch, audio);
        tp.onPointerUp(ch);
        if (!check(tp.isInteractionLocked(), "akane_talk_locked")) return 1;
        if (!check(!tp.isInteractionReady(ch), "akane_talk_blocks_interaction")) return 1;

        // Run Talk_01 until completion (max 25s simulated)
        const float clearColor[4] = {0.0f, 0.0f, 0.0f, 1.0f};
        bool sawVoice = false;
        bool sawSubtitleDraw = false;
        int talkFrames = 0;
        for (int i = 0; i < 1500; ++i) {
            talkFrames = i + 1;
            ch.update(1.0f / 60.0f,
                      [&]() { tp.clearAppliedTouchOffset(ch); },
                      [&]() { tp.stepSpring(1.0f / 60.0f, ch); });
            tp.updateSubtitles(1.0f / 60.0f);
            audio.update(1.0f / 60.0f);

            if (audio.voiceDurationMs() > 0.0f) {
                sawVoice = true;
                akaneVoiceDurMs = std::max(akaneVoiceDurMs, audio.voiceDurationMs());
            }
            akaneMinDuck = std::min(akaneMinDuck, audio.currentBgmDuckGain());
            akaneMaxSubLines = std::max(akaneMaxSubLines, tp.displayedSubtitles().size());

            if (tp.subtitleAlpha() > 0.1f && !tp.displayedSubtitles().empty() && !sawSubtitleDraw) {
                gfx.beginFrame(clearColor);
                subRenderer.draw(gfx.context(), gfx.backbufferRtv(),
                                 static_cast<float>(gfx.width()), static_cast<float>(gfx.height()),
                                 tp.displayedSubtitleStrings(), tp.subtitleAlpha(),
                                 ch.config().defaultSubtitleStyle);
                if (subRenderer.rasterizeCount() > 0 && subRenderer.cachedWidth() > 0 && subRenderer.cachedHeight() > 0) {
                    sawSubtitleDraw = true;
                }
            }

            if (!tp.isInteractionLocked() && i > 60) break;
        }
        akaneSubRasterized = subRenderer.rasterizeCount();
        if (tp.isInteractionLocked()) {
            std::string t1 = "none", t2 = "none";
            if (auto* e1 = ch.animationState()->getCurrent(1); e1 && e1->getAnimation()) {
                t1 = std::string(e1->getAnimation()->getName().buffer()) +
                     ":" + std::to_string(e1->getTrackTime()) + "/" + std::to_string(e1->getAnimationEnd()) +
                     (e1->isComplete() ? "(done)" : "(run)");
            }
            if (auto* e2 = ch.animationState()->getCurrent(2); e2 && e2->getAnimation()) {
                t2 = std::string(e2->getAnimation()->getName().buffer()) +
                     ":" + std::to_string(e2->getTrackTime()) + "/" + std::to_string(e2->getAnimationEnd()) +
                     (e2->isComplete() ? "(done)" : "(run)");
            }
            fail("akane_talk_unlocked_after_complete",
                 "frames=" + std::to_string(talkFrames) + " t1=" + t1 + " t2=" + t2 +
                 " talkAnim=" + tp.currentTalkAnim() + " voiceMs=" + std::to_string(akaneVoiceDurMs));
            return 1;
        }
        if (!check(sawVoice && akaneVoiceDurMs > 100.0f, "akane_opus_voice_duration")) return 1;
        if (!check(akaneMinDuck < 0.95f, "akane_bgm_ducked")) return 1;
        if (!check(akaneMaxSubLines >= 2, "akane_subtitle_append_two_lines")) return 1;
        if (!check(sawSubtitleDraw && akaneSubRasterized > 0, "akane_subtitle_dwrite_rasterized")) return 1;

        // Wait out hold + fade-out and verify subtitles clear cleanly
        for (int i = 0; i < 420; ++i) {
            tp.updateSubtitles(1.0f / 60.0f);
            if (tp.displayedSubtitles().empty() && tp.subtitleAlpha() <= 0.001f) break;
        }
        if (!check(tp.displayedSubtitles().empty() && tp.subtitleAlpha() <= 0.001f,
                   "akane_subtitle_fadeout_cleared")) return 1;

        // Verify BGM streaming continues past 3.5s (regression check for NO_THREADING stall at ~2s)
        while (GetTickCount64() - bgmStartMs < 3700) {
            Sleep(50);
            audio.update(0.05f);
        }
        akaneBgmPlaying = audio.isBgmPlaying();
        akaneBgmCursorSec = audio.bgmCursorSeconds();
        if (!check(akaneBgmPlaying && akaneBgmCursorSec >= 3.5f,
                   "akane_bgm_stream_past_3_5s")) return 1;
    }

    audio.shutdown();
    std::printf(
        "{\"ok\":true,\"adapter\":\"%s\",\"arisPat2MaxDisp\":%.2f,\"arisPat2AfterRelease\":%.3f,"
        "\"koyukiSplitBone\":%s,\"hifumiRotatedPat2\":%s,\"keikeiCheek\":%s,"
        "\"akaneVoiceMap\":%zu,\"akaneVoiceDurMs\":%.1f,\"akaneMinDuck\":%.3f,"
        "\"akaneBgmPlaying\":%s,\"akaneBgmCursorSec\":%.2f,"
        "\"akaneMaxSubLines\":%zu,\"subRasterizeCount\":%llu,\"subTexW\":%u,\"subTexH\":%u}\n",
        gfx.adapterInfo().name.c_str(),
        arisPat2MaxDisp, arisPat2AfterRelease,
        koyukiSplitBoneOk ? "true" : "false",
        hifumiPat2Ok ? "true" : "false",
        keikeiCheekOk ? "true" : "false",
        akaneVoiceMapSize, akaneVoiceDurMs, akaneMinDuck,
        akaneBgmPlaying ? "true" : "false", akaneBgmCursorSec,
        akaneMaxSubLines,
        static_cast<unsigned long long>(akaneSubRasterized),
        subRenderer.cachedWidth(), subRenderer.cachedHeight());
    return 0;
}

} // namespace

static float sampleAvgLuminance(ba::D3D11Context& gfx, ID3D11Texture2D* srcTex) {
    if (!srcTex) return -1.0f;
    D3D11_TEXTURE2D_DESC desc{};
    srcTex->GetDesc(&desc);
    if (desc.SampleDesc.Count > 1 || desc.Format != DXGI_FORMAT_R8G8B8A8_UNORM) return -1.0f;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    if (FAILED(gfx.device()->CreateTexture2D(&desc, nullptr, &staging))) return -1.0f;
    gfx.context()->CopyResource(staging.Get(), srcTex);
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(gfx.context()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return -1.0f;
    const auto* base = static_cast<const uint8_t*>(mapped.pData);
    double sum = 0.0;
    size_t count = 0;
    for (UINT y = 0; y < desc.Height; y += 8) {
        const uint8_t* row = base + static_cast<size_t>(y) * mapped.RowPitch;
        for (UINT x = 0; x < desc.Width; x += 8) {
            const float r = static_cast<float>(row[x * 4 + 0]) / 255.0f;
            const float g = static_cast<float>(row[x * 4 + 1]) / 255.0f;
            const float b = static_cast<float>(row[x * 4 + 2]) / 255.0f;
            sum += static_cast<double>(0.2126f * r + 0.7152f * g + 0.0722f * b);
            ++count;
        }
    }
    gfx.context()->Unmap(staging.Get(), 0);
    return count > 0 ? static_cast<float>(sum / static_cast<double>(count)) : -1.0f;
}

static int runPhase3Test(ba::D3D11Context& gfx,
                         ba::SpineRendererD3D11& renderer,
                         ba::PostProcessD3D11& postProcess,
                         ba::VfxLayersD3D11& vfxLayers,
                         ba::ClickFxD3D11& clickFx) {
    const std::filesystem::path root = R"(C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects)";
    const float vpW = static_cast<float>(gfx.width());
    const float vpH = static_cast<float>(gfx.height());
    const float clearColor[4] = {0.0f, 0.0f, 0.067f, 1.0f};
    auto fail = [](const char* msg) {
        std::printf("{\"ok\":false,\"error\":\"%s\"}\n", msg);
        return 1;
    };

    // 1. Hifumi: postExposure=-3.20 must NOT stay dark at Idle
    ba::CharacterConfig hifCfg = ba::loadCharacterConfig(root / "ajitani_hifumi(r");
    if (!hifCfg.valid) return fail("failed to load ajitani_hifumi(r config");
    if (std::abs(hifCfg.postProcess.initialExposure - (-3.2f)) > 0.01f) return fail("hifumi initialExposure != -3.2");
    if (std::abs(hifCfg.postProcess.postExposure) > 0.0001f) return fail("hifumi resting postExposure != 0.0");

    postProcess.playStartIntro(hifCfg.postProcess, 1.0f);
    const float hifIntro0 = postProcess.currentExposure();
    postProcess.updateIntro(0.5f, false, hifCfg.postProcess);
    const float hifIntroMid = postProcess.currentExposure();
    const float expectedMid = -3.2f * std::pow(0.5f, 2.5f);
    postProcess.updateIntro(0.6f, false, hifCfg.postProcess);
    const float hifIntroEnd = postProcess.currentExposure();
    if (std::abs(hifIntro0 - (-3.2f)) > 0.01f || std::abs(hifIntroMid - expectedMid) > 0.01f ||
        std::abs(hifIntroEnd) > 0.0001f || postProcess.isIntroActive()) {
        return fail("hifumi intro exposure curve mismatch");
    }

    ba::SpineCharacter hifChar;
    hifChar.resizeViewport(vpW, vpH);
    if (!hifChar.load(std::make_unique<ba::D3D11TextureLoader>(gfx.device()), hifCfg, false)) return fail("failed to load hifumi skeleton");
    for (int i = 0; i < 6; ++i) hifChar.update(1.0f / 60.0f);

    // Helper: create offscreen RGBA8 readback RT
    D3D11_TEXTURE2D_DESC rtDesc{};
    rtDesc.Width = gfx.width();
    rtDesc.Height = gfx.height();
    rtDesc.MipLevels = 1;
    rtDesc.ArraySize = 1;
    rtDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    rtDesc.SampleDesc.Count = 1;
    rtDesc.Usage = D3D11_USAGE_DEFAULT;
    rtDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> rbTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rbRtv;
    if (FAILED(gfx.device()->CreateTexture2D(&rtDesc, nullptr, &rbTex)) ||
        FAILED(gfx.device()->CreateRenderTargetView(rbTex.Get(), nullptr, &rbRtv))) {
        return fail("failed to create readback RT");
    }

    vfxLayers.loadForCharacter(hifCfg, vpW, vpH);
    vfxLayers.update(0.016f, false, 16.0f);

    // Render Hifumi at Idle (resting postExposure == 0.0)
    postProcess.stopIntro(hifCfg.postProcess);
    postProcess.beginScenePass(gfx.context(), clearColor, hifCfg.postProcess);
    const bool stdIsHdr = postProcess.isHdr();
    const bool stdIsMsaa = postProcess.isMsaaActive();
    renderer.drawCharacter(gfx.context(), hifChar, gfx.width(), gfx.height());
    vfxLayers.draw(gfx.context(), vpW, vpH, 0.0f, hifChar.maskLagOffset(), hifChar.cameraConfig().l2dScale);
    const uint32_t bokehQuads = vfxLayers.lastBokehQuads();
    const uint32_t glitterQuads = vfxLayers.lastGlitterQuads();
    postProcess.resolveToBackbuffer(gfx.context(), rbRtv.Get(), hifCfg.postProcess, true);
    const float hifIdleLuma = sampleAvgLuminance(gfx, rbTex.Get());

    // Render Hifumi at intro t=0 (postExposure == -3.2)
    postProcess.playStartIntro(hifCfg.postProcess, 1.0f);
    postProcess.beginScenePass(gfx.context(), clearColor, hifCfg.postProcess);
    renderer.drawCharacter(gfx.context(), hifChar, gfx.width(), gfx.height());
    postProcess.resolveToBackbuffer(gfx.context(), rbRtv.Get(), hifCfg.postProcess, true);
    const float hifIntro0Luma = sampleAvgLuminance(gfx, rbTex.Get());
    postProcess.stopIntro(hifCfg.postProcess);

    // Switch to Eco Mode (RGBA8 non-MSAA)
    hifCfg.postProcess.ecoMode = true;
    postProcess.beginScenePass(gfx.context(), clearColor, hifCfg.postProcess);
    const bool ecoIsHdr = postProcess.isHdr();
    const bool ecoIsMsaa = postProcess.isMsaaActive();
    renderer.drawCharacter(gfx.context(), hifChar, gfx.width(), gfx.height());
    postProcess.resolveToBackbuffer(gfx.context(), rbRtv.Get(), hifCfg.postProcess, true);
    const float hifEcoLuma = sampleAvgLuminance(gfx, rbTex.Get());
    hifChar.unload();

    if (hifIdleLuma <= hifIntro0Luma + 0.1f) return fail("hifumi idle frame not brighter than intro t=0");
    if (!stdIsHdr || ecoIsHdr || ecoIsMsaa) return fail("eco mode RGBA8/non-MSAA switch failed");

    const auto bMasks = vfxLayers.bokehMaskValidCounts();
    const auto gMasks = vfxLayers.glitterMaskValidCounts();
    if (vfxLayers.bokehSeed() != 52191u || vfxLayers.glitterSeed() != 79099u || vfxLayers.bokehManualCount() != 6u) {
        return fail("hifumi bokeh/glitter metadata mismatch");
    }
    if (bMasks[0] == 0 || bMasks[2] == 0 ||
        gMasks[0] == 0 || gMasks[1] == 0 || gMasks[2] == 0) {
        return fail("hifumi bokeh/glitter mask extraction empty");
    }

    // 2. Akane introFlashVolume + Aris exposure clamp (5.5 -> 3.2)
    ba::CharacterConfig akaneCfg = ba::loadCharacterConfig(root / "akaneunil2d");
    ba::CharacterConfig arisCfg = ba::loadCharacterConfig(root / "arisbattlel2d");
    if (!akaneCfg.valid || !arisCfg.valid) return fail("failed to load akane/aris config");
    if (!akaneCfg.postProcess.isIntroFlashVolume) return fail("akane isIntroFlashVolume expected true");
    postProcess.playStartIntro(arisCfg.postProcess, 1.0f);
    const float arisPeak = postProcess.currentExposure();
    if (std::abs(arisPeak - 3.2f) > 0.01f) return fail("aris exposure not clamped to 3.2");
    postProcess.playStartIntro(akaneCfg.postProcess, 1.0f);
    const float akaneCfStart = postProcess.currentColorFilterWeight();
    postProcess.updateIntro(1.2f, false, akaneCfg.postProcess);
    const float akaneCfEnd = postProcess.currentColorFilterWeight();
    if (std::abs(akaneCfStart - 1.0f) > 0.01f || std::abs(akaneCfEnd) > 0.001f) {
        return fail("akane colorFilterWeight curve mismatch");
    }

    // Test introCut seed offset update
    vfxLayers.onIntroCut(2, false, 0);
    const int cutOffset = vfxLayers.introCutSeedOffset();
    if (cutOffset != 2 * 7919) return fail("vfx introCutSeedOffset mismatch");

    // 3. ClickFxD3D11 idle -> click+drag -> screen blend draw -> eco switch -> expire
    clickFx.setEcoMode(false);
    clickFx.clear();
    if (clickFx.hasVisibleEffects()) return fail("clickFx should be idle initially");
    clickFx.draw(gfx.context(), rbRtv.Get());
    if (clickFx.lastDrawCalls() != 0) return fail("clickFx idle should emit 0 draws");

    const float stdBloomScale = clickFx.bloomResolutionScale();
    const float stdBloomDiff = clickFx.bloomDiffusion();
    clickFx.onPointerDown(vpW * 0.5f, vpH * 0.5f, 1);
    for (int i = 1; i <= 10; ++i) {
        clickFx.onPointerMove(vpW * 0.5f + static_cast<float>(i * 18), vpH * 0.5f + static_cast<float>(i * 6), 1);
        clickFx.update(1.0f / 60.0f);
    }
    const size_t fxWaves = clickFx.activeWaveCount();
    const size_t fxShards = clickFx.activeShardCount();
    const size_t fxTrailPts = clickFx.activeTrailPoints();
    clickFx.draw(gfx.context(), rbRtv.Get());
    const uint32_t fxDraws = clickFx.lastDrawCalls();
    const size_t fxLevels = clickFx.bloomLevelCount();

    clickFx.setEcoMode(true);
    const float ecoBloomScale = clickFx.bloomResolutionScale();
    const float ecoBloomDiff = clickFx.bloomDiffusion();
    clickFx.onPointerUp(1);
    for (int i = 0; i < 90; ++i) clickFx.update(1.0f / 60.0f);
    const bool fxIdleAfter = !clickFx.hasVisibleEffects();

    if (fxWaves != 1 || fxShards < 4 || fxTrailPts < 2 || fxDraws == 0 || fxLevels == 0 || !fxIdleAfter) {
        return fail("clickFx lifecycle/render check failed");
    }

    // 4. Bright warm sky composite color parity check (must stay saturated BA cyan, not washed-out white)
    float fxSkyCyanDelta = 0.0f;
    float cornerErr = 0.0f;
    {
        const float skyColor[4] = {0.95f, 0.85f, 0.70f, 1.0f};
        clickFx.setEcoMode(false);
        clickFx.clear();
        gfx.context()->ClearRenderTargetView(rbRtv.Get(), skyColor);
        clickFx.onPointerDown(vpW * 0.5f, vpH * 0.5f, 2);
        for (int i = 0; i < 6; ++i) {
            clickFx.onPointerMove(vpW * 0.5f + static_cast<float>(i * 12),
                                  vpH * 0.5f + static_cast<float>(i * 4), 2);
            clickFx.update(1.0f / 60.0f);
        }
        clickFx.draw(gfx.context(), rbRtv.Get());
        clickFx.onPointerUp(2);

        D3D11_TEXTURE2D_DESC sd{};
        rbTex->GetDesc(&sd);
        sd.Usage = D3D11_USAGE_STAGING;
        sd.BindFlags = 0;
        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        if (FAILED(gfx.device()->CreateTexture2D(&sd, nullptr, &staging))) {
            return fail("failed to create sky staging texture");
        }
        gfx.context()->CopyResource(staging.Get(), rbTex.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(gfx.context()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
            return fail("failed to map sky staging texture");
        }
        const uint8_t* base = static_cast<const uint8_t*>(mapped.pData);
        const uint8_t* corner = base;
        cornerErr = std::max({std::abs(corner[0] / 255.0f - skyColor[0]),
                              std::abs(corner[1] / 255.0f - skyColor[1]),
                              std::abs(corner[2] / 255.0f - skyColor[2])});
        const int cx = static_cast<int>(gfx.width() / 2);
        const int cy = static_cast<int>(gfx.height() / 2);
        const int halfBox = 120;
        bool foundBlueOverGreen = false;
        for (int y = std::max(0, cy - halfBox); y < std::min(static_cast<int>(gfx.height()), cy + halfBox); ++y) {
            const uint8_t* row = base + static_cast<size_t>(y) * mapped.RowPitch;
            for (int x = std::max(0, cx - halfBox); x < std::min(static_cast<int>(gfx.width()), cx + halfBox); ++x) {
                const float r = row[x * 4 + 0] / 255.0f;
                const float g = row[x * 4 + 1] / 255.0f;
                const float b = row[x * 4 + 2] / 255.0f;
                const float delta = b - r;
                if (delta > fxSkyCyanDelta) {
                    fxSkyCyanDelta = delta;
                    foundBlueOverGreen = (b > g);
                }
            }
        }
        gfx.context()->Unmap(staging.Get(), 0);
        if (cornerErr > 0.02f || fxSkyCyanDelta < 0.35f || !foundBlueOverGreen) {
            std::printf("{\"ok\":false,\"error\":\"clickFx sky cyan parity failed\",\"cornerErr\":%.4f,\"fxSkyCyanDelta\":%.4f,\"blueOverGreen\":%s}\n",
                        cornerErr, fxSkyCyanDelta, foundBlueOverGreen ? "true" : "false");
            return 1;
        }
    }

    // 5. Bloom glow halo + expanding double-ring visibility check on dark background
    float fxRingPeakBlue = 0.0f;
    float fxRingPeakGreen = 0.0f;
    float fxHaloOuterBlue = 0.0f;
    int fxHaloGlowPixels = 0;
    {
        clickFx.setEcoMode(false);
        clickFx.clear();
        gfx.context()->ClearRenderTargetView(rbRtv.Get(), clearColor);
        clickFx.onPointerDown(vpW * 0.5f, vpH * 0.5f, 3);
        clickFx.onPointerUp(3);
        for (int i = 0; i < 10; ++i) clickFx.update(1.0f / 60.0f);
        clickFx.draw(gfx.context(), rbRtv.Get());

        D3D11_TEXTURE2D_DESC sd{};
        rbTex->GetDesc(&sd);
        sd.Usage = D3D11_USAGE_STAGING;
        sd.BindFlags = 0;
        sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        if (FAILED(gfx.device()->CreateTexture2D(&sd, nullptr, &staging))) {
            return fail("failed to create halo staging texture");
        }
        gfx.context()->CopyResource(staging.Get(), rbTex.Get());
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(gfx.context()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
            return fail("failed to map halo staging texture");
        }
        const uint8_t* base = static_cast<const uint8_t*>(mapped.pData);
        const int cx = static_cast<int>(gfx.width() / 2);
        const int cy = static_cast<int>(gfx.height() / 2);
        const int halfBox = 160;
        for (int y = std::max(0, cy - halfBox); y < std::min(static_cast<int>(gfx.height()), cy + halfBox); ++y) {
            const uint8_t* row = base + static_cast<size_t>(y) * mapped.RowPitch;
            for (int x = std::max(0, cx - halfBox); x < std::min(static_cast<int>(gfx.width()), cx + halfBox); ++x) {
                const float g = row[x * 4 + 1] / 255.0f;
                const float b = row[x * 4 + 2] / 255.0f;
                const float dist = std::hypot(static_cast<float>(x - cx), static_cast<float>(y - cy));
                if (b - clearColor[2] >= 0.12f) ++fxHaloGlowPixels;
                if (dist >= 25.0f && dist <= 110.0f) {
                    fxRingPeakBlue = std::max(fxRingPeakBlue, b);
                    fxRingPeakGreen = std::max(fxRingPeakGreen, g);
                }
                if (dist >= 75.0f && dist <= 140.0f) {
                    fxHaloOuterBlue = std::max(fxHaloOuterBlue, b - clearColor[2]);
                }
            }
        }
        gfx.context()->Unmap(staging.Get(), 0);
        if (fxRingPeakBlue < 0.85f || fxRingPeakGreen < 0.55f ||
            fxHaloGlowPixels < 1500 || fxHaloOuterBlue < 0.08f) {
            std::printf("{\"ok\":false,\"error\":\"clickFx bloom/ring visibility failed\",\"fxRingPeakBlue\":%.3f,\"fxRingPeakGreen\":%.3f,\"fxHaloGlowPixels\":%d,\"fxHaloOuterBlue\":%.3f}\n",
                        fxRingPeakBlue, fxRingPeakGreen, fxHaloGlowPixels, fxHaloOuterBlue);
            return 1;
        }
    }

    std::printf(
        "{\"ok\":true,\"hifInitExp\":%.2f,\"hifRestExp\":%.2f,\"hifIntroMid\":%.3f,"
        "\"hifIdleLuma\":%.3f,\"hifIntro0Luma\":%.3f,\"hifEcoLuma\":%.3f,"
        "\"stdHdr\":%s,\"stdMsaa\":%s,\"ecoHdr\":%s,\"ecoMsaa\":%s,"
        "\"arisPeak\":%.2f,\"akaneCfStart\":%.2f,\"akaneCfEnd\":%.2f,"
        "\"bokehSeed\":%u,\"glitterSeed\":%u,\"bokehManual\":%zu,"
        "\"bokehMasks\":[%zu,%zu,%zu],\"glitterMasks\":[%zu,%zu,%zu],"
        "\"bokehQuads\":%u,\"glitterQuads\":%u,\"cutOffset\":%d,"
        "\"fxWaves\":%zu,\"fxShards\":%zu,\"fxTrailPts\":%zu,\"fxLevels\":%zu,\"fxDraws\":%u,"
        "\"fxStdBloom\":[%.2f,%.0f],\"fxEcoBloom\":[%.2f,%.0f],\"fxSkyCyanDelta\":%.3f,"
        "\"fxRingPeakBlue\":%.3f,\"fxHaloOuterBlue\":%.3f,\"fxHaloGlowPixels\":%d,\"fxIdleAfter\":%s}\n",
        hifCfg.postProcess.initialExposure, hifCfg.postProcess.postExposure, hifIntroMid,
        hifIdleLuma, hifIntro0Luma, hifEcoLuma,
        stdIsHdr ? "true" : "false", stdIsMsaa ? "true" : "false",
        ecoIsHdr ? "true" : "false", ecoIsMsaa ? "true" : "false",
        arisPeak, akaneCfStart, akaneCfEnd,
        vfxLayers.bokehSeed(), vfxLayers.glitterSeed(), vfxLayers.bokehManualCount(),
        bMasks[0], bMasks[1], bMasks[2], gMasks[0], gMasks[1], gMasks[2],
        bokehQuads, glitterQuads, cutOffset,
        fxWaves, fxShards, fxTrailPts, fxLevels, fxDraws,
        stdBloomScale, stdBloomDiff, ecoBloomScale, ecoBloomDiff,
        fxSkyCyanDelta,
        fxRingPeakBlue, fxHaloOuterBlue, fxHaloGlowPixels,
        fxIdleAfter ? "true" : "false");
    return 0;
}

static int runStressInteractTest(ba::D3D11Context& gfx,
                                 ba::SpineRendererD3D11& renderer,
                                 ba::PostProcessD3D11& postProcess,
                                 ba::VfxLayersD3D11& vfxLayers,
                                 ba::ClickFxD3D11& clickFx,
                                 ba::SubtitleRendererD3D11& subRenderer) {
    const std::filesystem::path kLibRoot =
        R"(C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects)";
    constexpr const char* kChars[] = {
        "ajitani_hifumi(r",
        "akaneunil2d",
        "arisbattlel2d",
        "keikeil2d",
        "koyukipajama",
    };
    constexpr uint32_t kResizes[][2] = {
        {1280, 720}, {1920, 1080}, {640, 360}, {1600, 900},
        {800, 600}, {320, 240}, {1366, 768},
    };
    const float clearColor[4] = {0.0f, 0.0f, 0.067f, 1.0f};

    uint32_t rng = 0xC0FFEE42u;
    auto randU32 = [&]() {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    auto randF = [&]() { return static_cast<float>(randU32() & 0x00FFFFFFu) / static_cast<float>(0x01000000u); };

    ba::AudioEngine audio;
    audio.init();
    audio.setMuted(true);

    uint32_t totalFrames = 0;
    uint32_t totalDowns = 0;
    uint32_t totalVoiceTriggers = 0;
    uint32_t totalResizes = 0;

    for (const char* folder : kChars) {
        ba::CharacterConfig cfg = ba::loadCharacterConfig(kLibRoot / folder);
        if (!cfg.valid) {
            std::fprintf(stderr, "{\"ok\":false,\"failed\":\"load_cfg\",\"char\":\"%s\"}\n", folder);
            audio.shutdown();
            return 1;
        }

        gfx.resize(1280, 720);
        postProcess.resize(1280, 720);
        vfxLayers.resize(1280.0f, 720.0f);
        clickFx.resize(1280, 720);
        clickFx.setEnabled(true);
        clickFx.setClickEnabled(true);
        clickFx.setTrailEnabled(true);
        clickFx.clear();

        ba::SpineCharacter ch;
        ba::TouchPhysics tp;
        ch.resizeViewport(1280.0f, 720.0f);
        if (!ch.load(std::make_unique<ba::D3D11TextureLoader>(gfx.device()), cfg, false)) {
            std::fprintf(stderr, "{\"ok\":false,\"failed\":\"load_char\",\"char\":\"%s\"}\n", folder);
            audio.shutdown();
            return 1;
        }
        ch.update(0.016f);
        tp.bindCharacter(ch);
        vfxLayers.loadForCharacter(cfg, 1280.0f, 720.0f);

        ch.setEventCallback([&](const std::string& val, const std::string& evName) {
            tp.onSpineEvent(val, evName, ch, audio);
        });
        ch.setTalkCompleteCallback([&]() {
            tp.onTalkAnimationComplete();
        });

        std::vector<std::string> voiceFiles;
        for (const auto& s : cfg.subtitles) {
            if (!s.file.empty()) voiceFiles.push_back(s.file);
        }

        for (int iter = 0; iter < 600; ++iter) {
            const float vpW = static_cast<float>(gfx.width());
            const float vpH = static_cast<float>(gfx.height());

            // Random resize every ~45 frames
            if (iter % 45 == 17) {
                const auto& sz = kResizes[randU32() % std::size(kResizes)];
                gfx.resize(sz[0], sz[1]);
                postProcess.resize(sz[0], sz[1]);
                vfxLayers.resize(static_cast<float>(sz[0]), static_cast<float>(sz[1]));
                clickFx.resize(sz[0], sz[1]);
                ch.resizeViewport(static_cast<float>(sz[0]), static_cast<float>(sz[1]));
                ++totalResizes;
            }

            // Pick target coordinate across pat1/pat2/talk/talk2/cheek hitboxes, empty look area, or edge/OOB
            const auto boxes = tp.getDebugHitboxes(ch);
            float tx = randF() * vpW;
            float ty = randF() * vpH;
            const uint32_t roll = randU32() % 10;
            if (!boxes.empty() && roll < 7) {
                const auto& b = boxes[randU32() % boxes.size()];
                tx = b.centerX + (randF() - 0.5f) * b.halfW * 1.2f;
                ty = b.centerY + (randF() - 0.5f) * b.halfH * 1.2f;
            } else if (roll == 9) {
                tx = (randF() - 0.5f) * vpW * 2.5f;
                ty = (randF() - 0.5f) * vpH * 2.5f;
            }

            const uint32_t action = randU32() % 10;
            if (action < 4) {
                // Includes intentional double pointerDown without pointerUp
                tp.onPointerDown(tx, ty, ch, audio);
                clickFx.onPointerDown(tx, ty, 1);
                ++totalDowns;
            } else if (action < 7) {
                for (int m = 0; m < 3; ++m) {
                    const float mx = tx + (randF() - 0.5f) * 260.0f;
                    const float my = ty + (randF() - 0.5f) * 180.0f;
                    tp.onPointerMove(mx, my, ch, audio);
                    clickFx.onPointerMove(mx, my, 1);
                }
            } else if (action < 9) {
                tp.onPointerUp(ch);
                clickFx.onPointerUp(1);
            } else {
                tp.onPointerUp(ch);
                clickFx.onPointerUp(1);
                tp.onPointerDown(tx, ty, ch, audio);
                clickFx.onPointerDown(tx, ty, 1);
                ++totalDowns;
            }

            // Hammer AudioEngine voice stop/re-trigger path
            if (!voiceFiles.empty() && (randU32() % 20 == 0)) {
                const std::string& vf = voiceFiles[randU32() % voiceFiles.size()];
                tp.onSpineEvent(vf, "", ch, audio);
                ++totalVoiceTriggers;
            }

            // Periodic intro replay / skip mid-interaction
            if (iter == 300 || iter == 480) {
                audio.stopVoice();
                ch.replayIntro();
                ch.skipActiveIntro();
                tp.bindCharacter(ch);
            }

            constexpr float kDt = 1.0f / 60.0f;
            const bool busy = tp.isInteractionLocked() || tp.isDragging() ||
                              tp.activeState() != ba::InteractionState::None;
            ch.setInteractionBusy(busy);
            ch.update(kDt,
                      [&]() { tp.clearAppliedTouchOffset(ch); },
                      [&]() { tp.stepSpring(kDt, ch); });
            tp.updateSubtitles(kDt);
            audio.update(kDt);
            postProcess.updateIntro(kDt, false, ch.config().postProcess);
            vfxLayers.update(kDt, false, ch.elapsedTime());
            clickFx.update(kDt);

            // Assert active bone remains finite
            if (spine::Bone* b = tp.activeBone()) {
                if (!std::isfinite(b->getWorldX()) || !std::isfinite(b->getWorldY())) {
                    std::fprintf(stderr, "{\"ok\":false,\"failed\":\"non_finite_bone\",\"char\":\"%s\",\"iter\":%d}\n",
                                 folder, iter);
                    audio.shutdown();
                    return 1;
                }
            }

            // Full D3D11 render path including D2D/DWrite subtitle + ClickFx
            const bool usePost = postProcess.isReady() && !postProcess.isBypassed(ch.config().postProcess, true);
            if (usePost) {
                postProcess.beginScenePass(gfx.context(), clearColor, ch.config().postProcess);
            } else {
                gfx.beginFrame(clearColor);
            }
            renderer.drawCharacter(gfx.context(), ch, gfx.width(), gfx.height());
            vfxLayers.draw(gfx.context(), static_cast<float>(gfx.width()), static_cast<float>(gfx.height()),
                           0.0f, ch.maskLagOffset(), ch.cameraConfig().l2dScale);
            if (usePost) {
                postProcess.resolveToBackbuffer(gfx.context(), gfx.backbufferRtv(), ch.config().postProcess, true);
            }
            subRenderer.draw(gfx.context(), gfx.backbufferRtv(),
                             static_cast<float>(gfx.width()), static_cast<float>(gfx.height()),
                             tp.displayedSubtitleStrings(), tp.subtitleAlpha(),
                             ch.config().defaultSubtitleStyle);
            clickFx.draw(gfx.context(), gfx.backbufferRtv());
            ++totalFrames;
        }

        tp.reset();
        audio.stopVoice();
        audio.stopBgm();
        ch.unload();
    }

    gfx.resize(1280, 720);
    postProcess.resize(1280, 720);
    vfxLayers.resize(1280.0f, 720.0f);
    clickFx.resize(1280, 720);
    audio.shutdown();

    std::printf(
        "{\"ok\":true,\"adapter\":\"%s\",\"chars\":%zu,\"frames\":%u,\"downs\":%u,"
        "\"voiceTriggers\":%u,\"resizes\":%u,\"crashes\":0}\n",
        gfx.adapterInfo().name.c_str(),
        std::size(kChars),
        totalFrames, totalDowns, totalVoiceTriggers, totalResizes);
    return 0;
}

// ------------------------------------------------------------------------------
// Phase 4: Shared Native Player Runtime, Wallpaper Mode & Phase 4 Test Harness
// ------------------------------------------------------------------------------
namespace {

constexpr UINT WM_APP_IPC_WAKE = WM_APP + 2;

struct PlayerRuntime {
    ba::CharacterConfig charCfg;
    ba::SpineCharacter character;
    ba::TouchPhysics touchPhysics;
    ba::AudioEngine audio;
    ba::SpineRendererD3D11 renderer;
    ba::PostProcessD3D11 postProcess;
    ba::VfxLayersD3D11 vfxLayers;
    ba::ClickFxD3D11 clickFx;
    ba::SubtitleRendererD3D11 subtitleRenderer;

    std::filesystem::path templateDir;
    bool loaded = false;
    bool skipIntro = false;
    bool hasSkipIntroOverride = false;
    bool showFps = false;
    bool hasShowFpsOverride = false;
    struct WallpaperEditState {
        bool dragging = false;
        bool draggingSubtitle = false;
        std::string key;
        int mode = -1; // -1 none, 0 move, 1 rotate, 2=TL, 3=TR, 4=BR, 5=BL
        float startX = 0.0f;
        float startY = 0.0f;
        float centerX = 0.0f;
        float centerY = 0.0f;
        float origOffX = 0.0f;
        float origOffY = 0.0f;
        float origHalfW = 0.0f;
        float origHalfH = 0.0f;
        float origAngle = 0.0f;
        float origSubX = 0.0f;
        float origSubY = 0.0f;

        void reset() {
            dragging = false;
            draggingSubtitle = false;
            key.clear();
            mode = -1;
        }
    };

    static ba::HitboxBounds* hitboxPtrForKey(ba::CharacterConfig& cfg, const std::string& k) {
        if (k == "pat1" || k == "pat") return &cfg.pat1Bounds;
        if (k == "pat2") return &cfg.pat2Bounds;
        if (k == "talk") return &cfg.talkBounds;
        if (k == "talk2") return &cfg.talk2Bounds;
        if (k == "look") return &cfg.lookBounds;
        if (k == "cheek" || k == "chin") return &cfg.cheekBounds;
        return nullptr;
    }

    static ba::HitboxBounds defaultBoundsForKey(const std::string& k) {
        if (k == "talk" || k == "talk2") return {true, 0.06f, 0.08f, 0.0f, 0.06f, 0.0f};
        if (k == "cheek" || k == "chin") return {true, 0.05f, 0.05f, 0.0f, 0.0f, 0.0f};
        return {true, 0.06f, 0.05f, 0.0f, 0.0f, 0.0f};
    }

    static float wrapAnglePi(float a) {
        constexpr float kPi = 3.14159265358979323846f;
        while (a > kPi) a -= 2.0f * kPi;
        while (a < -kPi) a += 2.0f * kPi;
        return a;
    }

    bool editMode = false;
    WallpaperEditState editState;
    bool showHitboxes = false;
    bool enablePostProcess = false;
    std::string defaultSubtitleDisplayMode = "memorial";
    std::string subtitleDisplayMode = "memorial"; // "bubble" or "memorial"
    std::string subtitleStyleMode = "comic";      // "comic" or "clean"
    std::string bubbleTailMode = "auto";
    float bubbleOffsetX = 0.0f;
    float bubbleOffsetY = 0.0f;
    float bubblePreviewRemainingSec = 0.0f;
    float bubblePreviewFade = 0.0f;
    std::string lastBubbleText;
    HWND activeHwnd = nullptr;

    static float queryDpiScale(HWND hwnd, float vpH) {
        if (hwnd) {
            using GetDpiForWindowFn = UINT(WINAPI*)(HWND);
            static const auto pGetDpi = reinterpret_cast<GetDpiForWindowFn>(
                GetProcAddress(GetModuleHandleW(L"user32.dll"), "GetDpiForWindow"));
            if (pGetDpi) {
                const UINT dpi = pGetDpi(hwnd);
                if (dpi >= 72 && dpi <= 480) {
                    return std::clamp(static_cast<float>(dpi) / 96.0f, 0.75f, 2.5f);
                }
            }
        }
        return std::clamp(vpH / 1080.0f, 0.75f, 2.0f);
    }
    bool muted = false;
    bool disableClickFx = false;
    bool ecoOverrideSet = false;
    bool ecoOverride = false;
    int targetFps = 60;
    bool hasScaleOverride = false;
    float scaleOverride = 0.8f;
    bool hasOffsetXOverride = false;
    float offsetXOverride = 0.0f;
    bool hasOffsetYOverride = false;
    float offsetYOverride = 50.0f;
    bool hasParallaxOverride = false;
    bool parallaxOverride = false;
    float parallaxStrengthOverride = 0.0f;
    std::string settingsPathOverride;

    bool initRenderers(ID3D11Device* device, uint32_t w, uint32_t h, const std::filesystem::path& exeDir) {
        if (!renderer.init(device, exeDir / "shaders" / "spine_d3d11.hlsl")) return false;
        postProcess.init(device, w, h, exeDir / "shaders" / "postprocess_d3d11.hlsl");
        vfxLayers.init(device, exeDir / "shaders" / "bokeh_glitter_d3d11.hlsl");
        clickFx.init(device, w, h, exeDir / "shaders" / "click_fx_d3d11.hlsl");
        subtitleRenderer.init(device);
        return true;
    }

    void shutdownAll() {
        audio.stopVoice();
        audio.stopBgm();
        audio.shutdown();
        character.unload();
        loaded = false;
        subtitleRenderer.shutdown();
        clickFx.shutdown();
        vfxLayers.shutdown();
        postProcess.shutdown();
        renderer.shutdown();
    }

    void resize(uint32_t w, uint32_t h) {
        postProcess.resize(w, h);
        vfxLayers.resize(static_cast<float>(w), static_cast<float>(h));
        clickFx.resize(w, h);
        character.resizeViewport(static_cast<float>(w), static_cast<float>(h));
    }

    static bool tryReadPropBool(const nlohmann::json& v, bool& out) {
        if (v.is_boolean()) { out = v.get<bool>(); return true; }
        if (v.is_number_integer()) { out = (v.get<int>() != 0); return true; }
        return false;
    }

    static bool tryReadPropFloat(const nlohmann::json& v, float& out) {
        if (v.is_number()) {
            const float f = v.get<float>();
            if (std::isfinite(f)) { out = f; return true; }
        }
        return false;
    }

    void applyUserProperties(const nlohmann::json& propsJson, bool allowBubblePreview = false) {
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

        if (const auto* v = unwrapFirst({"ba_click_fx", "enable_click_fx"})) {
            if (tryReadPropBool(*v, bVal)) clickFx.setEnabled(!disableClickFx && bVal);
        }
        if (const auto* v = unwrap("ba_click_fx_click")) {
            if (tryReadPropBool(*v, bVal)) clickFx.setClickEnabled(bVal);
        }
        if (const auto* v = unwrap("ba_click_fx_trail")) {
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
        if (const auto* v = unwrap("edit_mode")) {
            if (tryReadPropBool(*v, bVal)) {
                if (editMode && !bVal) editState.reset();
                editMode = bVal;
                touchPhysics.setEditMode(bVal);
            }
        }
        if (const auto* v = unwrap("debug_mode")) {
            if (tryReadPropBool(*v, bVal)) showHitboxes = bVal;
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

        ba::ViewportCameraConfig cam = loaded ? character.cameraConfig() : ba::ViewportCameraConfig{};
        if (const auto* v = unwrapFirst({"l2d_scale", "char_scale"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dScale = std::clamp(fVal, 0.2f, 4.0f); transformChanged = true; }
        }
        if (const auto* v = unwrapFirst({"l2d_offset_x", "char_offset_x"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dOffsetX = fVal; transformChanged = true; }
        }
        if (const auto* v = unwrapFirst({"l2d_offset_y", "char_offset_y"})) {
            if (tryReadPropFloat(*v, fVal)) { cam.l2dOffsetY = fVal; transformChanged = true; }
        }
        if (const auto* v = unwrap("enable_parallax")) {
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
                ba::parseWeColorFloat3(v->get<std::string>(), subStyle.color);
            }
        }
        if (const auto* v = unwrap("subtitleDisplayMode")) {
            if (v->is_string()) {
                const std::string m = v->get<std::string>();
                const std::string norm = (m == "bubble") ? "bubble" : "memorial";
                defaultSubtitleDisplayMode = norm;
                subtitleDisplayMode = norm;
                if (subtitleDisplayMode != "bubble") {
                    bubblePreviewRemainingSec = 0.0f;
                    bubblePreviewFade = 0.0f;
                }
            }
        }
        if (const auto* v = unwrap("subtitle_display_mode")) {
            if (v->is_string()) {
                const std::string m = v->get<std::string>();
                subtitleDisplayMode = (m == "memorial") ? "memorial" : "bubble";
                if (subtitleDisplayMode != "bubble") {
                    bubblePreviewRemainingSec = 0.0f;
                    bubblePreviewFade = 0.0f;
                }
            }
        }
        if (const auto* v = unwrap("subtitleStyle")) {
            if (v->is_string()) {
                const std::string s = v->get<std::string>();
                subtitleStyleMode = (s == "clean" || s == "pill") ? "clean" : "comic";
            }
        }
        bool bubbleCfgChanged = false;
        if (const auto* v = unwrap("bubble_tail")) {
            if (v->is_string()) {
                std::string t = v->get<std::string>();
                if (t != "left" && t != "right" && t != "none") t = "auto";
                if (t != bubbleTailMode) {
                    bubbleTailMode = std::move(t);
                    bubbleCfgChanged = true;
                }
            }
        }
        if (const auto* v = unwrap("bubble_offset_x")) {
            if (tryReadPropFloat(*v, fVal)) {
                const float nx = std::clamp(fVal, -600.0f, 600.0f);
                if (std::fabs(nx - bubbleOffsetX) > 1e-3f) {
                    bubbleOffsetX = nx;
                    bubbleCfgChanged = true;
                }
            }
        }
        if (const auto* v = unwrap("bubble_offset_y")) {
            if (tryReadPropFloat(*v, fVal)) {
                const float ny = std::clamp(fVal, -400.0f, 400.0f);
                if (std::fabs(ny - bubbleOffsetY) > 1e-3f) {
                    bubbleOffsetY = ny;
                    bubbleCfgChanged = true;
                }
            }
        }
        if (allowBubblePreview && bubbleCfgChanged && loaded && subtitleDisplayMode == "bubble") {
            bubblePreviewRemainingSec = 2.5f;
        }

        if (const auto* v = unwrap("bokeh_show")) {
            if (tryReadPropBool(*v, bVal)) vfxLayers.enableBokeh = bVal;
        }
        if (const auto* v = unwrap("bokeh_opacity")) {
            if (tryReadPropFloat(*v, fVal)) vfxLayers.userBokehOpacity = std::clamp(fVal, 0.0f, 1.0f);
        }
        if (const auto* v = unwrap("glitter_show")) {
            if (tryReadPropBool(*v, bVal)) vfxLayers.enableGlitter = bVal;
        }
        if (const auto* v = unwrap("glitter_opacity")) {
            if (tryReadPropFloat(*v, fVal)) vfxLayers.userGlitterOpacity = std::clamp(fVal, 0.0f, 1.0f);
        }

        auto& pp = loaded ? character.mutableConfig().postProcess : charCfg.postProcess;
        if (const auto* v = unwrap("pp_chromatic_aberration")) {
            if (tryReadPropBool(*v, bVal)) pp.toggleCA = bVal;
        }
        if (const auto* v = unwrap("pp_color_adjustments")) {
            if (tryReadPropBool(*v, bVal)) pp.toggleColorAdj = bVal;
        }
        if (const auto* v = unwrap("pp_depth_of_field")) {
            if (tryReadPropBool(*v, bVal)) pp.toggleDOF = bVal;
        }
        if (const auto* v = unwrap("pp_lift_gamma_gain")) {
            if (tryReadPropBool(*v, bVal)) pp.toggleLGG = bVal;
        }
        if (const auto* v = unwrap("pp_panini_projection")) {
            if (tryReadPropBool(*v, bVal)) pp.togglePanini = bVal;
        }
    }

    bool loadCharacter(ID3D11Device* device,
                       const std::filesystem::path& charDir,
                       bool effectivelyPaused,
                       uint32_t vpW,
                       uint32_t vpH,
                       std::string& outError) {
        audio.stopVoice();
        audio.stopBgm();
        touchPhysics.reset();
        clickFx.clear();
        character.unload();
        loaded = false;

        ba::CharacterConfig nextCfg = ba::loadCharacterConfig(charDir);
        if (!nextCfg.valid) {
            outError = nextCfg.errorMessage.empty() ? "invalid character config" : nextCfg.errorMessage;
            return false;
        }

        const std::wstring settingsPathW =
            settingsPathOverride.empty() ? std::wstring{} : ba::utf8ToWide(settingsPathOverride);
        const auto props = ba::loadProjectProperties(charDir, templateDir, settingsPathW);
        nlohmann::json propsPayload = ba::buildWePropertiesPayload(props);
        const auto charOverrides = ba::loadCharacterPropertyOverrides(ba::makeCharacterKey(charDir), settingsPathW);
        if (!charOverrides.contains("subtitle_display_mode")) {
            propsPayload.erase("subtitle_display_mode");
        }

        bool effSkipIntro = hasSkipIntroOverride ? skipIntro : false;
        if (!hasSkipIntroOverride && propsPayload.contains("skip_intro") &&
            propsPayload["skip_intro"].contains("value") &&
            propsPayload["skip_intro"]["value"].is_boolean()) {
            effSkipIntro = propsPayload["skip_intro"]["value"].get<bool>();
        }
        if (ecoOverrideSet) nextCfg.postProcess.ecoMode = ecoOverride;

        charCfg = std::move(nextCfg);
        character.setBgmCallback([this]() {
            if (!charCfg.bgmPath.empty()) {
                audio.playBgm(charCfg.bgmPath, true);
            }
        });
        character.setIntroCutCallback([this](int cutIdx, bool hasSeed, int seed) {
            vfxLayers.onIntroCut(cutIdx, hasSeed, seed);
        });
        character.setFinalCutPostCallback([this](float durationMs) {
            if (character.config().postProcess.hasAnyEffect) {
                postProcess.playStartIntro(character.config().postProcess, std::max(0.05f, durationMs * 0.001f));
            }
        });
        character.setEventCallback([this](const std::string& strVal, const std::string& evName) {
            touchPhysics.onSpineEvent(strVal, evName, character, audio);
        });
        character.setTalkCompleteCallback([this]() {
            touchPhysics.onTalkAnimationComplete();
        });

        character.resizeViewport(static_cast<float>(vpW), static_cast<float>(vpH));
        if (!character.load(std::make_unique<ba::D3D11TextureLoader>(device), charCfg, !effSkipIntro)) {
            outError = character.lastError().empty() ? "failed to load skeleton" : character.lastError();
            return false;
        }
        loaded = true;
        enablePostProcess = charCfg.postProcess.hasAnyEffect;

        vfxLayers.enableBokeh = charCfg.defaultBokehShow;
        vfxLayers.userBokehOpacity = charCfg.defaultBokehOpacity;
        vfxLayers.enableGlitter = charCfg.defaultGlitterShow;
        vfxLayers.userGlitterOpacity = charCfg.defaultGlitterOpacity;
        vfxLayers.loadForCharacter(charCfg, static_cast<float>(vpW), static_cast<float>(vpH));

        clickFx.setEnabled(!disableClickFx && charCfg.defaultClickFx);
        clickFx.setClickEnabled(charCfg.defaultClickFxClick);
        clickFx.setTrailEnabled(charCfg.defaultClickFxTrail);
        clickFx.setEcoMode(charCfg.postProcess.ecoMode);

        audio.setVolume(charCfg.defaultBgmVolume);
        audio.setVoiceVolume(charCfg.defaultVoiceVolume);
        subtitleDisplayMode = defaultSubtitleDisplayMode;
        bubbleTailMode = "auto";
        bubbleOffsetX = 0.0f;
        bubbleOffsetY = 0.0f;
        bubblePreviewRemainingSec = 0.0f;
        bubblePreviewFade = 0.0f;
        lastBubbleText.clear();
        applyUserProperties(propsPayload, false);

        // CLI overrides win over saved defaults when explicitly passed
        ba::ViewportCameraConfig cam = character.cameraConfig();
        if (hasScaleOverride) cam.l2dScale = scaleOverride;
        if (hasOffsetXOverride) cam.l2dOffsetX = offsetXOverride;
        if (hasOffsetYOverride) cam.l2dOffsetY = offsetYOverride;
        if (hasParallaxOverride) cam.enableParallax = parallaxOverride;
        if (parallaxStrengthOverride > 0.0f) cam.parallaxStrength = parallaxStrengthOverride;
        character.setCameraConfig(cam);
        if (hasShowFpsOverride) showFps = true;
        if (ecoOverrideSet) {
            character.mutableConfig().postProcess.ecoMode = ecoOverride;
            clickFx.setEcoMode(ecoOverride);
        }

        touchPhysics.bindCharacter(character);
        touchPhysics.setEditMode(editMode);
        touchPhysics.setPaused(effectivelyPaused);
        clickFx.setPaused(effectivelyPaused);
        audio.setMuted(muted);
        audio.setPaused(effectivelyPaused);

        if (!effSkipIntro && character.config().postProcess.hasAnyEffect) {
            postProcess.playStartIntro(character.config().postProcess, charCfg.postProcessIntroMs * 0.001f);
        } else {
            postProcess.stopIntro(character.config().postProcess);
        }
        return true;
    }

    void stepAndRender(ba::D3D11Context& gfx,
                       float dt,
                       bool paused,
                       const ba::PerfMonitor& perf,
                       bool vsync) {
        if (loaded && !paused) {
            const bool busy = touchPhysics.isInteractionLocked() ||
                              touchPhysics.isDragging() ||
                              touchPhysics.activeState() != ba::InteractionState::None;
            character.setInteractionBusy(busy);
            character.update(dt,
                             [&]() { touchPhysics.clearAppliedTouchOffset(character); },
                             [&]() { touchPhysics.stepSpring(dt, character); });
            touchPhysics.updateSubtitles(dt);
            const auto& curSubs = touchPhysics.displayedSubtitles();
            if (!curSubs.empty() && !curSubs.back().full.empty()) {
                lastBubbleText = curSubs.back().full;
                bubblePreviewRemainingSec = 0.0f;
                bubblePreviewFade = 0.0f;
            } else if (subtitleDisplayMode != "bubble") {
                bubblePreviewRemainingSec = 0.0f;
                bubblePreviewFade = 0.0f;
            } else if (bubblePreviewRemainingSec > 0.0f) {
                bubblePreviewRemainingSec = std::max(0.0f, bubblePreviewRemainingSec - dt);
                bubblePreviewFade = std::min(1.0f, bubblePreviewFade + dt / 0.24f);
            } else if (bubblePreviewFade > 0.0f) {
                bubblePreviewFade = std::max(0.0f, bubblePreviewFade - dt / 0.22f);
            }
        }
        audio.update(dt);
        if (loaded) {
            clickFx.setEcoMode(character.config().postProcess.ecoMode);
            postProcess.updateIntro(dt, paused, character.config().postProcess);
            vfxLayers.update(dt, paused, character.elapsedTime());
            clickFx.update(dt);
        }

        float fadeRgba[4]{};
        const bool hasFade = loaded && !showHitboxes && !editMode && character.getFadeOverlay(fadeRgba);
        const float fadeAmount = hasFade ? fadeRgba[3] : 0.0f;

        const float clearColor[4] = {0.0f, 0.0f, 0.067f, 1.0f};
        const bool usePost = loaded && postProcess.isReady() &&
                             !postProcess.isBypassed(character.config().postProcess, enablePostProcess);
        if (usePost) {
            postProcess.beginScenePass(gfx.context(), clearColor, character.config().postProcess);
        } else {
            gfx.beginFrame(clearColor);
        }
        const float vpW = static_cast<float>(gfx.width());
        const float vpH = static_cast<float>(gfx.height());
        if (loaded) {
            renderer.drawCharacter(gfx.context(), character, gfx.width(), gfx.height());
            vfxLayers.draw(gfx.context(), vpW, vpH, fadeAmount,
                           character.maskLagOffset(), character.cameraConfig().l2dScale);
        }
        if (usePost) {
            postProcess.resolveToBackbuffer(gfx.context(), gfx.backbufferRtv(),
                                            character.config().postProcess, enablePostProcess);
        }
        if (hasFade) {
            renderer.drawFullscreenOverlay(gfx.context(), fadeRgba);
        }
        if (loaded) {
            const float rawAlpha = std::clamp(touchPhysics.subtitleAlpha(), 0.0f, 1.0f);
            const auto& fullSubLines = touchPhysics.displayedSubtitles();
            const bool hasRealSub = !fullSubLines.empty() && rawAlpha > 0.001f;
            const bool hasPreviewBubble = !hasRealSub && subtitleDisplayMode == "bubble" &&
                                          character.config().defaultSubtitleStyle.show &&
                                          bubblePreviewFade > 0.001f;
            if (subtitleDisplayMode == "bubble" && character.config().defaultSubtitleStyle.show &&
                (hasRealSub || hasPreviewBubble)) {
                const std::string bubbleText = hasRealSub
                                                   ? fullSubLines.back().full
                                                   : (lastBubbleText.empty() ? std::string("Bubble position preview") : lastBubbleText);
                const float alphaSrc = hasRealSub ? rawAlpha : bubblePreviewFade;
                if (!bubbleText.empty() && alphaSrc > 0.001f) {
                    const float easedAlpha = alphaSrc * alphaSrc * (3.0f - 2.0f * alphaSrc);
                    const float dpiScale = queryDpiScale(activeHwnd, vpH);
                    const auto anchor = character.computeSpeechBubbleAnchor(
                        dpiScale, bubbleTailMode, bubbleOffsetX, bubbleOffsetY);
                    if (anchor.valid) {
                        ba::SpeechBubbleStyle bStyle;
                        bStyle.speaker = !character.config().displayName.empty()
                                             ? character.config().displayName
                                             : character.config().sid;
                        bStyle.style = "comic";
                        bStyle.tailSide = anchor.tailSide;
                        bStyle.isPlana = false;
                        bStyle.themeIsPlana = false;
                        bStyle.isCloseUp = false;
                        bStyle.dpiScale = dpiScale;
                        bStyle.viewportW = vpW;
                        subtitleRenderer.drawSpeechBubble(gfx.context(), gfx.backbufferRtv(), vpW, vpH,
                                                          bubbleText, anchor.x, anchor.y,
                                                          easedAlpha, bStyle);
                    }
                }
            } else if (hasRealSub) {
                subtitleRenderer.draw(gfx.context(), gfx.backbufferRtv(), vpW, vpH,
                                      touchPhysics.displayedSubtitleStrings(),
                                      rawAlpha,
                                      character.config().defaultSubtitleStyle);
            }
            clickFx.draw(gfx.context(), gfx.backbufferRtv());
            if (showHitboxes || editMode) {
                auto boxes = touchPhysics.getDebugHitboxes(character);
                subtitleRenderer.drawDebugHitboxes(
                    gfx.context(), gfx.backbufferRtv(), vpW, vpH, boxes,
                    editMode,
                    editState.dragging ? editState.key : std::string{},
                    editState.dragging ? editState.mode : -1,
                    &character.config().defaultSubtitleStyle,
                    editState.draggingSubtitle);
            } else {
                subtitleRenderer.releaseDebugHitboxResources();
            }
        } else {
            subtitleRenderer.releaseDebugHitboxResources();
        }
        if (showFps) {
            const auto& ps = perf.stats();
            char buf[160]{};
            std::snprintf(buf, sizeof(buf), "%.1f FPS | %.2f ms | %.0f MB | %s%s",
                          ps.fps, ps.frameTimeMs, ps.workingSetMB,
                          postProcess.bufferLabel(),
                          (loaded && character.config().postProcess.ecoMode) ? " | Eco" : "");
            subtitleRenderer.drawCornerHud(gfx.context(), gfx.backbufferRtv(), vpW, vpH, buf);
        }
        gfx.present(vsync);
    }

    nlohmann::json handleIpcCommand(const nlohmann::json& msg,
                                    ba::D3D11Context& gfx,
                                    ba::WallpaperHost& host,
                                    bool& running,
                                    const ba::PerfMonitor& perf) {
        const std::string cmd = msg.value("cmd", "");
        if (cmd == "status") {
            const auto& ps = perf.stats();
            return {
                {"ok", true},
                {"cmd", "status"},
                {"pid", GetCurrentProcessId()},
                {"loaded", loaded},
                {"sid", charCfg.sid},
                {"paused", host.isEffectivelyPaused()},
                {"muted", audio.isMuted()},
                {"fpsTarget", targetFps},
                {"fps", ps.fps},
                {"ramMB", ps.workingSetMB},
                {"attachMode", host.attachModeName()},
                {"l2dScale", loaded ? character.cameraConfig().l2dScale : 0.0f},
                {"ecoMode", loaded ? character.config().postProcess.ecoMode : false},
                {"showFps", showFps},
                {"clickFx", clickFx.isEnabled()},
                {"bgmVolume", audio.volume()}
            };
        }
        if (cmd == "load") {
            const std::string dirUtf8 = msg.value("charDir", "");
            if (dirUtf8.empty()) {
                return {{"ok", false}, {"cmd", "load"}, {"error", "missing charDir"}};
            }
            const std::filesystem::path nextDir(reinterpret_cast<const char8_t*>(dirUtf8.c_str()));
            std::string err;
            if (!loadCharacter(gfx.device(), nextDir, host.isEffectivelyPaused(),
                               gfx.width(), gfx.height(), err)) {
                return {{"ok", false}, {"cmd", "load"}, {"error", err}};
            }
            return {{"ok", true}, {"cmd", "load"}, {"sid", charCfg.sid}};
        }
        if (cmd == "setProps") {
            if (!msg.contains("props") || !msg["props"].is_object()) {
                return {{"ok", false}, {"cmd", "setProps"}, {"error", "missing props object"}};
            }
            applyUserProperties(msg["props"], true);
            return {{"ok", true}, {"cmd", "setProps"}};
        }
        if (cmd == "setPaused") {
            const bool val = msg.value("value", false);
            host.setManualPaused(val);
            return {{"ok", true}, {"cmd", "setPaused"}, {"value", host.isEffectivelyPaused()}};
        }
        if (cmd == "setMuted") {
            muted = msg.value("value", false);
            audio.setMuted(muted);
            return {{"ok", true}, {"cmd", "setMuted"}, {"value", audio.isMuted()}};
        }
        if (cmd == "setFps") {
            targetFps = std::clamp(msg.value("value", 60), 0, 240);
            host.setTargetFpsHint(targetFps);
            return {{"ok", true}, {"cmd", "setFps"}, {"value", targetFps}};
        }
        if (cmd == "quit") {
            running = false;
            return {{"ok", true}, {"cmd", "quit"}};
        }
        return {{"ok", false}, {"cmd", cmd}, {"error", "unknown command"}};
    }
};

HANDLE createHighResTimer() {
    HANDLE t = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!t) t = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    return t;
}

void paceFrame(HANDLE timer, HANDLE wakeEvent, int64_t& nextFrameQpc, int64_t qpcFreq, int targetFps) {
    if (targetFps <= 0 || qpcFreq <= 0) {
        nextFrameQpc = 0;
        return;
    }
    const int64_t intervalQpc = std::max<int64_t>(1, qpcFreq / targetFps);
    LARGE_INTEGER nowLi{};
    QueryPerformanceCounter(&nowLi);
    if (nextFrameQpc == 0 || nowLi.QuadPart - nextFrameQpc > intervalQpc * 2) {
        nextFrameQpc = nowLi.QuadPart + intervalQpc;
    } else {
        nextFrameQpc += intervalQpc;
    }
    const int64_t remainQpc = nextFrameQpc - nowLi.QuadPart;
    if (remainQpc <= 0) return;

    for (;;) {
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
                if (wakeEvent && w == WAIT_OBJECT_0 + 1) return;
                if (w == WAIT_OBJECT_0 + nWaits) return;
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

int runWallpaperMode(const AppOptions& opt) {
    const std::filesystem::path exeDir = getExeDir();
    PlayerRuntime rt;
    rt.templateDir = opt.templateDir.empty() ? ba::resolveDefaultTemplateDir(exeDir) : opt.templateDir;
    rt.targetFps = opt.hasTargetFps ? opt.targetFps : 60;
    rt.muted = opt.muted;
    rt.skipIntro = opt.skipIntro;
    rt.hasSkipIntroOverride = opt.skipIntro;
    rt.disableClickFx = opt.disableClickFx;
    rt.showFps = opt.showFps;
    rt.hasShowFpsOverride = opt.hasShowFps;
    rt.ecoOverrideSet = opt.ecoMode;
    rt.ecoOverride = opt.ecoMode;
    rt.hasScaleOverride = opt.hasScale;
    rt.scaleOverride = opt.scale;
    rt.hasOffsetXOverride = opt.hasOffsetX;
    rt.offsetXOverride = opt.offsetX;
    rt.hasOffsetYOverride = opt.hasOffsetY;
    rt.offsetYOverride = opt.offsetY;
    rt.hasParallaxOverride = opt.hasParallax;
    rt.parallaxOverride = opt.enableParallax;
    rt.parallaxStrengthOverride = opt.parallaxStrength;

    bool running = true;
    ba::WallpaperHost host;
    ba::D3D11Context gfx;
    bool pausedAtResume = false;

    ba::WallpaperHostCallbacks cbs;
    cbs.onPointerDownTimed = [&](float x, float y, double ts) {
        if (rt.loaded && rt.editMode) {
            const float vpW = std::max(1.0f, static_cast<float>(gfx.width()));
            const float vpH = std::max(1.0f, static_cast<float>(gfx.height()));
            auto& cfg = rt.character.mutableConfig();
            float sx = 0.0f, sy = 0.0f, sw = 0.0f, sh = 0.0f;
            ba::SubtitleRendererD3D11::computeSubtitlePreviewRect(
                vpW, vpH, cfg.defaultSubtitleStyle, sx, sy, sw, sh);
            if (x >= sx && x <= sx + sw && y >= sy && y <= sy + sh) {
                rt.editState.reset();
                rt.editState.draggingSubtitle = true;
                rt.editState.startX = x;
                rt.editState.startY = y;
                rt.editState.origSubX = cfg.defaultSubtitleStyle.posX;
                rt.editState.origSubY = cfg.defaultSubtitleStyle.posY;
                return;
            }
            const auto boxes = rt.touchPhysics.getDebugHitboxes(rt.character);
            for (const auto& box : boxes) {
                const float c = std::cos(box.angle);
                const float s = std::sin(box.angle);
                auto rotPt = [&](float lx, float ly, float& ox, float& oy) {
                    ox = box.centerX + lx * c - ly * s;
                    oy = box.centerY + lx * s + ly * c;
                };
                auto startDrag = [&](int mode) {
                    const ba::HitboxBounds* hb = rt.hitboxPtrForKey(cfg, box.actionKey);
                    const ba::HitboxBounds cur = (hb && hb->valid)
                                                     ? *hb
                                                     : rt.defaultBoundsForKey(box.actionKey);
                    rt.editState.reset();
                    rt.editState.dragging = true;
                    rt.editState.key = box.actionKey;
                    rt.editState.mode = mode;
                    rt.editState.startX = x;
                    rt.editState.startY = y;
                    rt.editState.centerX = box.centerX;
                    rt.editState.centerY = box.centerY;
                    rt.editState.origOffX = cur.offsetX;
                    rt.editState.origOffY = cur.offsetY;
                    rt.editState.origHalfW = cur.halfW;
                    rt.editState.origHalfH = cur.halfH;
                    rt.editState.origAngle = cur.angle;
                };

                float kx = 0.0f, ky = 0.0f;
                rotPt(0.0f, -box.halfH - 22.0f, kx, ky);
                const float rd2 = (x - kx) * (x - kx) + (y - ky) * (y - ky);
                if (rd2 <= 100.0f) {
                    startDrag(1);
                    return;
                }

                const float corners[4][2] = {
                    {-box.halfW, -box.halfH},
                    { box.halfW, -box.halfH},
                    { box.halfW,  box.halfH},
                    {-box.halfW,  box.halfH}
                };
                for (int ci = 0; ci < 4; ++ci) {
                    float cx = 0.0f, cy = 0.0f;
                    rotPt(corners[ci][0], corners[ci][1], cx, cy);
                    if (std::abs(x - cx) <= 8.0f && std::abs(y - cy) <= 8.0f) {
                        startDrag(2 + ci);
                        return;
                    }
                }

                const float dx = x - box.centerX;
                const float dy = y - box.centerY;
                const float lx = dx * c + dy * s;
                const float ly = -dx * s + dy * c;
                if (std::abs(lx) <= box.halfW && std::abs(ly) <= box.halfH) {
                    startDrag(0);
                    return;
                }
            }
        }
        if (rt.loaded) rt.touchPhysics.onPointerDown(x, y, rt.character, rt.audio);
        rt.clickFx.onPointerDown(x, y, 1, ts);
    };
    cbs.onPointerMoveTimed = [&](float x, float y, bool /*leftDown*/, double ts) {
        const float vpW = std::max(1.0f, static_cast<float>(gfx.width()));
        const float vpH = std::max(1.0f, static_cast<float>(gfx.height()));
        if (rt.loaded && rt.editMode && (rt.editState.draggingSubtitle || rt.editState.dragging)) {
            auto& cfg = rt.character.mutableConfig();
            const float dx = x - rt.editState.startX;
            const float dy = y - rt.editState.startY;
            if (rt.editState.draggingSubtitle) {
                cfg.defaultSubtitleStyle.posX = std::clamp(rt.editState.origSubX + (dx / vpW) * 100.0f, 5.0f, 95.0f);
                cfg.defaultSubtitleStyle.posY = std::clamp(rt.editState.origSubY - (dy / vpH) * 100.0f, 5.0f, 95.0f);
            } else if (ba::HitboxBounds* hb = rt.hitboxPtrForKey(cfg, rt.editState.key)) {
                hb->valid = true;
                if (rt.editState.mode == 0) {
                    hb->offsetX = rt.editState.origOffX + dx / vpW;
                    hb->offsetY = rt.editState.origOffY + dy / vpH;
                } else if (rt.editState.mode == 1) {
                    constexpr float kPi = 3.14159265358979323846f;
                    const float ang = std::atan2(y - rt.editState.centerY,
                                                 x - rt.editState.centerX) + kPi * 0.5f;
                    hb->angle = rt.wrapAnglePi(ang);
                } else {
                    const float c = std::cos(-rt.editState.origAngle);
                    const float s = std::sin(-rt.editState.origAngle);
                    const float ldx = dx * c - dy * s;
                    const float ldy = dx * s + dy * c;
                    const int hm = rt.editState.mode;
                    const bool hasL = (hm == 2 || hm == 5);
                    const bool hasR = (hm == 3 || hm == 4);
                    const bool hasT = (hm == 2 || hm == 3);
                    const bool hasB = (hm == 4 || hm == 5);
                    float nextHW = rt.editState.origHalfW;
                    float nextHH = rt.editState.origHalfH;
                    if (hasR) nextHW += ldx * 0.5f / vpW;
                    if (hasL) nextHW -= ldx * 0.5f / vpW;
                    if (hasB) nextHH += ldy * 0.5f / vpH;
                    if (hasT) nextHH -= ldy * 0.5f / vpH;
                    hb->halfW = std::max(12.0f / vpW, nextHW);
                    hb->halfH = std::max(12.0f / vpH, nextHH);
                }
            }
            return;
        }
        rt.character.setParallaxPointer((x / vpW) * 2.0f - 1.0f, (y / vpH) * 2.0f - 1.0f);
        if (rt.loaded) rt.touchPhysics.onPointerMove(x, y, rt.character, rt.audio);
        rt.clickFx.onPointerMove(x, y, 1, ts);
    };
    cbs.onPointerUpTimed = [&](float /*x*/, float /*y*/, double ts) {
        if (rt.editState.dragging || rt.editState.draggingSubtitle) {
            rt.editState.reset();
            if (rt.loaded) ba::saveHitboxAndSubtitleToInfoJson(rt.character.config());
            return;
        }
        if (rt.loaded) rt.touchPhysics.onPointerUp(rt.character);
        rt.clickFx.onPointerUp(1, ts);
    };
    cbs.onPointerCancel = [&]() {
        rt.editState.reset();
        if (rt.loaded) rt.touchPhysics.onPointerUp(rt.character);
        rt.clickFx.clearPointers();
    };
    cbs.onEffectivePauseChanged = [&](bool paused) {
        rt.audio.setPaused(paused);
        rt.touchPhysics.setPaused(paused);
        rt.clickFx.setPaused(paused);
        if (!paused) pausedAtResume = true;
    };
    cbs.onResize = [&](uint32_t w, uint32_t h) {
        gfx.resize(w, h);
        rt.resize(w, h);
    };
    cbs.onQuit = [&]() { running = false; };

    HWND studioHwnd = reinterpret_cast<HWND>(static_cast<uintptr_t>(opt.studioHwnd));
    if (!host.start(GetModuleHandleW(nullptr), studioHwnd, cbs, true)) {
        std::fprintf(stderr, "{\"ok\":false,\"error\":\"WallpaperHost::start failed\"}\n");
        return 1;
    }
    host.setTargetFpsHint(rt.targetFps);
    if (opt.externalPolicy) {
        host.setAutoPauseEnabled(false);
    }

    if (!gfx.init(host.hwnd(), host.width(), host.height(), opt.gpuPref)) {
        host.stop();
        return 1;
    }
    rt.activeHwnd = host.hwnd();
    rt.defaultSubtitleDisplayMode = (opt.subtitleDisplayMode == "bubble") ? "bubble" : "memorial";
    rt.subtitleDisplayMode = rt.defaultSubtitleDisplayMode;
    if (!rt.initRenderers(gfx.device(), gfx.width(), gfx.height(), exeDir)) {
        rt.shutdownAll();
        gfx.shutdown();
        host.stop();
        return 1;
    }
    rt.audio.init();

    std::string loadErr;
    rt.loadCharacter(gfx.device(), opt.charDir, host.isEffectivelyPaused(),
                     gfx.width(), gfx.height(), loadErr);

    ba::PipeServer pipe;
    pipe.start(ba::PipeServer::normalizePipeName(opt.ipcPipeName), host.hwnd(), WM_APP_IPC_WAKE);

    std::printf("{\"event\":\"ready\",\"pid\":%lu,\"pipe\":\"%s\",\"attachMode\":\"%s\",\"loaded\":%s}\n",
                static_cast<unsigned long>(GetCurrentProcessId()),
                pipe.pipeNameUtf8().c_str(),
                host.attachModeName(),
                rt.loaded ? "true" : "false");
    std::fflush(stdout);

    HANDLE paceTimer = createHighResTimer();
    LARGE_INTEGER freqLi{}, lastLi{};
    QueryPerformanceFrequency(&freqLi);
    QueryPerformanceCounter(&lastLi);
    int64_t nextFrameQpc = 0;
    ba::PerfMonitor perf;

    while (running) {
        pumpWin32Messages();

        for (const auto& cmd : pipe.drainCommands()) {
            const auto resp = rt.handleIpcCommand(cmd, gfx, host, running, perf);
            pipe.sendResponse(resp);
        }
        if (!running) break;

        if (host.isEffectivelyPaused()) {
            if (!pausedAtResume) {
                gfx.trim();
            }
            HANDLE wakeEvt = pipe.wakeEvent();
            MsgWaitForMultipleObjectsEx(wakeEvt ? 1u : 0u, wakeEvt ? &wakeEvt : nullptr,
                                        250, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            pausedAtResume = true;
            continue;
        }

        LARGE_INTEGER nowLi{};
        QueryPerformanceCounter(&nowLi);
        float dt = static_cast<float>(static_cast<double>(nowLi.QuadPart - lastLi.QuadPart) /
                                      static_cast<double>(freqLi.QuadPart));
        lastLi = nowLi;
        if (pausedAtResume) {
            pausedAtResume = false;
            nextFrameQpc = 0;
            dt = 0.0f;
        }
        dt = std::clamp(dt, 0.0f, 0.1f);
        if (dt > 0.0f) perf.update(dt);

        rt.stepAndRender(gfx, dt, false, perf, rt.targetFps == 0 && opt.vsync);
        paceFrame(paceTimer, pipe.wakeEvent(), nextFrameQpc, freqLi.QuadPart, rt.targetFps);
    }

    pipe.stop();
    if (paceTimer) CloseHandle(paceTimer);
    rt.shutdownAll();
    gfx.shutdown();
    host.stop();
    return 0;
}

int runPhase4Test(const AppOptions& opt) {
    const std::filesystem::path root = R"(C:\Program Files (x86)\Steam\steamapps\common\wallpaper_engine\projects\myprojects)";
    const std::filesystem::path exeDir = getExeDir();
    const std::filesystem::path tplDir = opt.templateDir.empty() ? ba::resolveDefaultTemplateDir(exeDir) : opt.templateDir;
    auto fail = [](const char* msg) {
        std::printf("{\"ok\":false,\"error\":\"%s\"}\n", msg);
        return 1;
    };

    // 1. ProjectProperties merge + override + condition + color round-trip (isolated temp file)
    const std::filesystem::path tmpSettings = std::filesystem::temp_directory_path() /
        (L"ba_l2d_phase4_settings_" + std::to_wstring(GetCurrentProcessId()) + L".json");
    const std::filesystem::path akaneDir = root / "akaneunil2d";
    const std::string akaneKey = ba::makeCharacterKey(akaneDir);
    bool propsOk = false;
    {
        ba::resetCharacterPropertyOverrides(akaneKey, tmpSettings.wstring());
        const nlohmann::json ov = {
            {"bgm_volume", 42},
            {"eco_mode", true},
            {"l2d_scale", 1.15},
            {"show_fps", true},
            {"subtitle_show", true}
        };
        if (!ba::saveCharacterPropertyOverrides(akaneKey, ov, tmpSettings.wstring())) {
            return fail("saveCharacterPropertyOverrides failed");
        }
        const auto props = ba::loadProjectProperties(akaneDir, tplDir, tmpSettings.wstring());
        const auto payload = ba::buildWePropertiesPayload(props);
        const bool condTrue = ba::evaluateCondition("subtitle_show.value == true", props);
        const bool condFalse = ba::evaluateCondition("subtitle_show.value == false", props);
        const unsigned long cref = ba::weColorToColorRef("0.500 0.250 1.000");
        const std::string roundTrip = ba::colorRefToWeColor(cref);
        propsOk = payload.contains("bgm_volume") && payload["bgm_volume"]["value"] == 42 &&
                  payload.contains("eco_mode") && payload["eco_mode"]["value"] == true &&
                  payload.contains("show_fps") && payload["show_fps"]["value"] == true &&
                  condTrue && !condFalse && roundTrip.rfind("0.502", 0) == 0;
        std::error_code ec;
        std::filesystem::remove(tmpSettings, ec);
    }
    if (!propsOk) return fail("ProjectProperties verification failed");

    // 2. WallpaperHost Win 11 24H2 attach + Z-order behind SHELLDLL_DefView + WH_MOUSE_LL
    ba::WallpaperHost host;
    bool running = true;
    ba::WallpaperHostCallbacks cbs;
    cbs.onQuit = [&]() { running = false; };
    if (!host.start(GetModuleHandleW(nullptr), nullptr, cbs, true)) {
        return fail("WallpaperHost::start failed");
    }
    const bool attached = (host.attachMode() != ba::DesktopAttachMode::Detached);
    bool behindDefView = false;
    if (host.attachMode() == ba::DesktopAttachMode::Win11_24H2_Progman && host.defViewHwnd()) {
        for (HWND w = GetWindow(host.defViewHwnd(), GW_HWNDNEXT); w; w = GetWindow(w, GW_HWNDNEXT)) {
            if (w == host.hwnd()) { behindDefView = true; break; }
        }
    } else if (host.attachMode() == ba::DesktopAttachMode::Legacy_WorkerW) {
        behindDefView = true;
    }
    const bool mouseHookOk = host.hasMouseHook();

    // 3. Fullscreen auto-pause + session lock + manual pause checks
    const RECT mon = host.monitorRect();
    const bool shellIgnored = !ba::WallpaperHost::shouldAutoPauseForWindow(
        FindWindowW(L"Progman", nullptr), host.hwnd(), nullptr, mon);
    WNDCLASSW tc{};
    tc.lpfnWndProc = DefWindowProcW;
    tc.hInstance = GetModuleHandleW(nullptr);
    tc.lpszClassName = L"BAL2DPhase4PauseProbe";
    RegisterClassW(&tc);
    HWND fullProbe = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                     tc.lpszClassName, L"", WS_POPUP,
                                     mon.left, mon.top, mon.right - mon.left, mon.bottom - mon.top,
                                     nullptr, nullptr, tc.hInstance, nullptr);
    ShowWindow(fullProbe, SW_SHOWNOACTIVATE);
    const bool fullDetected = ba::WallpaperHost::shouldAutoPauseForWindow(fullProbe, host.hwnd(), nullptr, mon);
    SetWindowPos(fullProbe, nullptr, mon.left + 100, mon.top + 100, 320, 240, SWP_NOACTIVATE | SWP_NOZORDER);
    const bool smallIgnored = !ba::WallpaperHost::shouldAutoPauseForWindow(fullProbe, host.hwnd(), nullptr, mon);
    ShowWindow(fullProbe, SW_MINIMIZE);
    const bool minIgnored = !ba::WallpaperHost::shouldAutoPauseForWindow(fullProbe, host.hwnd(), nullptr, mon);
    DestroyWindow(fullProbe);

    host.setSessionLockedForTest(true);
    const bool lockPaused = host.isEffectivelyPaused();
    host.setSessionLockedForTest(false);
    host.setManualPaused(true);
    const bool manualPaused = host.isEffectivelyPaused();
    host.setManualPaused(false);
    const bool autoPauseChecks = shellIgnored && fullDetected && smallIgnored && minIgnored && lockPaused && manualPaused;

    // 4. D3D11 + FPS Pacer + Live Named-Pipe IPC end-to-end test
    ba::D3D11Context gfx;
    if (!gfx.init(host.hwnd(), host.width(), host.height(), opt.gpuPref)) {
        host.stop();
        return fail("D3D11Context init failed on wallpaper HWND");
    }
    PlayerRuntime rt;
    rt.templateDir = tplDir;
    rt.settingsPathOverride = ba::wideToUtf8(tmpSettings.wstring());
    rt.muted = true;
    rt.targetFps = 60;
    rt.activeHwnd = host.hwnd();
    if (!rt.initRenderers(gfx.device(), gfx.width(), gfx.height(), exeDir)) {
        rt.shutdownAll();
        gfx.shutdown();
        host.stop();
        return fail("initRenderers failed");
    }
    std::string loadErr;
    if (!rt.loadCharacter(gfx.device(), akaneDir, false, gfx.width(), gfx.height(), loadErr)) {
        rt.shutdownAll();
        gfx.shutdown();
        host.stop();
        return fail("initial akane load failed");
    }

    const std::wstring pipeName = L"\\\\.\\pipe\\BA_L2D_Player_Test_" + std::to_wstring(GetCurrentProcessId());
    ba::PipeServer pipe;
    if (!pipe.start(pipeName, host.hwnd(), WM_APP_IPC_WAKE)) {
        rt.shutdownAll();
        gfx.shutdown();
        host.stop();
        return fail("PipeServer start failed");
    }

    int ipcOkCount = 0;
    std::string hotSwapSid;
    const std::string hifumiUtf8 = ba::wideToUtf8((root / "ajitani_hifumi(r").wstring());
    std::atomic<bool> readyToQuit{false};
    std::thread client([&]() {
        HANDLE h = INVALID_HANDLE_VALUE;
        for (int attempt = 0; attempt < 40; ++attempt) {
            h = CreateFileW(pipeName.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h != INVALID_HANDLE_VALUE) break;
            Sleep(25);
        }
        if (h == INVALID_HANDLE_VALUE) return;

        auto rpc = [&](const nlohmann::json& req) -> nlohmann::json {
            std::string out = req.dump() + "\n";
            DWORD written = 0;
            WriteFile(h, out.data(), static_cast<DWORD>(out.size()), &written, nullptr);
            std::string line;
            char ch = 0;
            DWORD n = 0;
            while (ReadFile(h, &ch, 1, &n, nullptr) && n == 1) {
                if (ch == '\n') break;
                if (ch != '\r') line.push_back(ch);
            }
            return nlohmann::json::parse(line, nullptr, false);
        };

        auto r1 = rpc({{"cmd", "status"}});
        if (r1.value("ok", false) && r1.value("loaded", false)) ++ipcOkCount;

        auto r2 = rpc({{"cmd", "setProps"}, {"props", {
            {"l2d_scale", {{"value", 1.25}}},
            {"eco_mode", {{"value", true}}},
            {"show_fps", true},
            {"bgm_volume", {{"value", 25}}},
            {"ba_click_fx", {{"value", false}}}
        }}});
        if (r2.value("ok", false)) ++ipcOkCount;

        auto r3 = rpc({{"cmd", "setFps"}, {"value", 60}});
        if (r3.value("ok", false) && r3.value("value", 0) == 60) ++ipcOkCount;

        auto r4 = rpc({{"cmd", "setMuted"}, {"value", true}});
        if (r4.value("ok", false) && r4.value("value", false)) ++ipcOkCount;

        auto r5 = rpc({{"cmd", "setPaused"}, {"value", true}});
        if (r5.value("ok", false) && r5.value("value", false)) ++ipcOkCount;

        auto r6 = rpc({{"cmd", "setPaused"}, {"value", false}});
        if (r6.value("ok", false) && !host.isManualPaused()) ++ipcOkCount;

        auto r7 = rpc({{"cmd", "load"}, {"charDir", hifumiUtf8}});
        if (r7.value("ok", false)) {
            ++ipcOkCount;
            hotSwapSid = r7.value("sid", "");
        }

        auto r8 = rpc({{"cmd", "status"}});
        if (r8.value("ok", false) && r8.value("loaded", false) && r8.value("sid", "") == hotSwapSid) ++ipcOkCount;

        while (!readyToQuit.load()) Sleep(5);

        auto r9 = rpc({{"cmd", "quit"}});
        if (r9.value("ok", false)) ++ipcOkCount;

        CloseHandle(h);
    });

    HANDLE paceTimer = createHighResTimer();
    LARGE_INTEGER freqLi{}, paceStart{}, paceEnd{};
    QueryPerformanceFrequency(&freqLi);
    int64_t nextFrameQpc = 0;
    ba::PerfMonitor perf;
    int pacedFrames = 0;
    bool propsAppliedLive = false;

    while (running) {
        pumpWin32Messages();
        for (const auto& cmd : pipe.drainCommands()) {
            const auto resp = rt.handleIpcCommand(cmd, gfx, host, running, perf);
            if (cmd.value("cmd", "") == "setProps") {
                propsAppliedLive =
                    std::abs(rt.character.cameraConfig().l2dScale - 1.25f) < 0.01f &&
                    rt.character.config().postProcess.ecoMode &&
                    rt.showFps &&
                    !rt.clickFx.isEnabled();
            }
            pipe.sendResponse(resp);
        }
        if (!running) break;

        if (pacedFrames == 0) QueryPerformanceCounter(&paceStart);
        rt.stepAndRender(gfx, 1.0f / 60.0f, host.isEffectivelyPaused(), perf, false);
        perf.update(1.0f / 60.0f);
        paceFrame(paceTimer, nullptr, nextFrameQpc, freqLi.QuadPart, rt.targetFps);
        ++pacedFrames;
        if (pacedFrames == 24) {
            QueryPerformanceCounter(&paceEnd);
            readyToQuit.store(true);
        }
    }

    client.join();
    if (paceTimer) CloseHandle(paceTimer);
    pipe.stop();
    perf.update(0.0f);
    const double ramMB = perf.stats().workingSetMB;
    rt.shutdownAll();
    gfx.shutdown();
    const char* attachModeName = host.attachModeName();
    host.stop();

    const double paceSec = (pacedFrames >= 24)
                               ? (static_cast<double>(paceEnd.QuadPart - paceStart.QuadPart) / static_cast<double>(freqLi.QuadPart))
                               : 0.0;
    const double pacedFps = paceSec > 0.0 ? (24.0 / paceSec) : 0.0;
    const bool ok = attached && behindDefView && mouseHookOk && autoPauseChecks &&
                    propsOk && propsAppliedLive && (ipcOkCount == 9) && !hotSwapSid.empty();

    std::printf(
        "{\"ok\":%s,\"attachMode\":\"%s\",\"behindDefView\":%s,\"mouseHook\":%s,"
        "\"autoPauseChecks\":%s,\"propsChecks\":%s,\"propsAppliedLive\":%s,"
        "\"ipcCommandsOk\":%d,\"hotSwapSid\":\"%s\",\"pacedFps\":%.1f,"
        "\"adapter\":\"%s\",\"ramMB\":%.1f}\n",
        ok ? "true" : "false",
        attachModeName,
        behindDefView ? "true" : "false",
        mouseHookOk ? "true" : "false",
        autoPauseChecks ? "true" : "false",
        propsOk ? "true" : "false",
        propsAppliedLive ? "true" : "false",
        ipcOkCount,
        hotSwapSid.c_str(),
        pacedFps,
        gfx.adapterInfo().name.c_str(),
        ramMB);
    return ok ? 0 : 1;
}

} // namespace

int runInspectSkel(const std::filesystem::path& skelPath) {
    struct NullTextureLoader : spine::TextureLoader {
        void load(spine::AtlasPage& page, const spine::String&) override {
            page.texture = nullptr;
        }
        void unload(void*) override {}
    } texLoader;

    std::error_code ec;
    if (!std::filesystem::is_regular_file(skelPath, ec)) {
        nlohmann::json err = {{"ok", false}, {"error", "skel file not found"}};
        std::printf("%s\n", err.dump().c_str());
        return 1;
    }
    std::filesystem::path atlasPath = skelPath;
    atlasPath.replace_extension(".atlas");
    if (!std::filesystem::is_regular_file(atlasPath, ec)) {
        nlohmann::json err = {{"ok", false}, {"error", "sibling .atlas file not found"}};
        std::printf("%s\n", err.dump().c_str());
        return 1;
    }
    auto readBytes = [](const std::filesystem::path& p, std::vector<unsigned char>& out) -> bool {
        std::ifstream f(p, std::ios::binary | std::ios::ate);
        if (!f) return false;
        const auto sz = f.tellg();
        if (sz <= 0) return false;
        out.resize(static_cast<size_t>(sz));
        f.seekg(0, std::ios::beg);
        return static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), sz));
    };
    std::vector<unsigned char> atlasBytes;
    std::vector<unsigned char> skelBytes;
    if (!readBytes(atlasPath, atlasBytes) || !readBytes(skelPath, skelBytes)) {
        nlohmann::json err = {{"ok", false}, {"error", "failed to read atlas or skel"}};
        std::printf("%s\n", err.dump().c_str());
        return 1;
    }
    spine::Atlas atlas(reinterpret_cast<const char*>(atlasBytes.data()),
                       static_cast<int>(atlasBytes.size()), "", &texLoader, true);
    spine::SkeletonBinary binary(&atlas);
    std::unique_ptr<spine::SkeletonData> data(binary.readSkeletonData(
        skelBytes.data(), static_cast<int>(skelBytes.size())));
    if (!data) {
        nlohmann::json err = {{"ok", false}, {"error", std::string(binary.getError().buffer())}};
        std::printf("%s\n", err.dump().c_str());
        return 1;
    }
    nlohmann::json bones = nlohmann::json::array();
    auto& bList = data->getBones();
    for (size_t i = 0; i < bList.size(); ++i) {
        if (bList[i]) bones.push_back(std::string(bList[i]->getName().buffer()));
    }
    nlohmann::json anims = nlohmann::json::array();
    auto& aList = data->getAnimations();
    for (size_t i = 0; i < aList.size(); ++i) {
        if (aList[i]) anims.push_back(std::string(aList[i]->getName().buffer()));
    }
    nlohmann::json out = {{"ok", true}, {"bones", std::move(bones)}, {"animations", std::move(anims)}};
    std::printf("%s\n", out.dump().c_str());
    return 0;
}

int main(int argc, char** argv) {
    installCrashHandler();
    AppOptions opt = parseArgsFromWin32(argc, argv);
    if (!opt.inspectSkelPath.empty()) {
        return runInspectSkel(opt.inspectSkelPath);
    }
    if (opt.phase4Test) {
        return runPhase4Test(opt);
    }
    if (!opt.shittimTheme.empty()) {
        ba::ShittimRunnerOptions shittimOpts{};
        shittimOpts.theme = opt.shittimTheme;
        shittimOpts.shittimDir = resolveShittimDir(opt.shittimDir, getExeDir());
        shittimOpts.devtoolsJsonPath = opt.devtoolsJsonPath;
        shittimOpts.wallpaperMode = opt.wallpaperMode;
        shittimOpts.width = opt.width;
        shittimOpts.height = opt.height;
        shittimOpts.targetFps = opt.hasTargetFps ? opt.targetFps : 30;
        shittimOpts.vsync = opt.vsync;
        shittimOpts.muted = opt.muted;
        shittimOpts.gpuPref = opt.gpuPref;
        shittimOpts.ipcPipeName = opt.ipcPipeName;
        shittimOpts.studioHwnd = static_cast<uintptr_t>(opt.studioHwnd);
        shittimOpts.externalPolicy = opt.externalPolicy;
        shittimOpts.subtitleDisplayMode = opt.subtitleDisplayMode;
        shittimOpts.subtitleStyle = "comic";
        shittimOpts.bgmEnabled = opt.shittimBgmEnabled;
        shittimOpts.bgmVolume = opt.shittimBgmVolume;
        shittimOpts.bgmTrack = opt.shittimBgmTrack;
        return ba::RunShittimWallpaper(shittimOpts);
    }
    if (opt.renderer == "gpu" || opt.studioViewport) {
        ba::GpuRunnerOptions gopt{};
        gopt.charDir = opt.charDir;
        gopt.templateDir = opt.templateDir;
        gopt.ipcPipeName = opt.ipcPipeName;
        gopt.studioHwnd = opt.studioHwnd;
        gopt.parentHwnd = opt.parentHwnd;
        gopt.width = opt.width;
        gopt.height = opt.height;
        gopt.targetFps = opt.hasTargetFps ? opt.targetFps : 60;
        gopt.preferDiscreteGpu = (opt.gpuPref == ba::GpuPreference::HighPerformance);
        gopt.skipIntro = opt.skipIntro;
        gopt.ecoMode = opt.ecoMode;
        gopt.muted = opt.muted;
        gopt.showFps = opt.hasShowFps ? opt.showFps : false;
        gopt.wallpaperMode = opt.studioViewport ? false : opt.wallpaperMode;
        gopt.studioViewport = opt.studioViewport;
        gopt.externalPolicy = opt.externalPolicy;
        gopt.disableClickFx = opt.disableClickFx;
        gopt.smokeTest = opt.smokeTestFlag || (opt.smokeTestSec > 0.0f);
        gopt.gpuDriver = opt.gpuDriver;
        gopt.subtitleDisplayMode = opt.subtitleDisplayMode;
        gopt.hasScale = opt.hasScale;
        gopt.scale = opt.scale;
        gopt.hasOffsetX = opt.hasOffsetX;
        gopt.offsetX = opt.offsetX;
        gopt.hasOffsetY = opt.hasOffsetY;
        gopt.offsetY = opt.offsetY;
        gopt.hasParallax = opt.hasParallax;
        gopt.enableParallax = opt.enableParallax;
        gopt.parallaxStrength = opt.parallaxStrength;
        return ba::runGpuPlayer(gopt);
    }
    if (opt.wallpaperMode) {
        return runWallpaperMode(opt);
    }
    const bool isSmokeTest = (opt.smokeTestSec > 0.0f);
    const bool isHeadless = isSmokeTest || opt.phase2Test || opt.phase3Test || opt.stressInteract;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[SDL3] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    const int kInitWidth = opt.width;
    const int kInitHeight = opt.height;
    SDL_WindowFlags winFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if (isHeadless) {
        winFlags |= SDL_WINDOW_HIDDEN;
    } else if (opt.studioMode) {
        winFlags |= SDL_WINDOW_MAXIMIZED;
    }

    SDL_Window* window = SDL_CreateWindow(
        opt.studioMode ? "BA-L2D-Studio — Native D3D11 Lobby DevTools" : "BA-L2D-Windows — Native D3D11 Player",
        kInitWidth,
        kInitHeight,
        winFlags);

    if (!window) {
        std::fprintf(stderr, "[SDL3] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    HWND hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (!hwnd) {
        std::fprintf(stderr, "[Win32] Failed to retrieve HWND from SDL3 window.\n");
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    int pixelW = kInitWidth, pixelH = kInitHeight;
    SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);

    ba::D3D11Context gfx;
    if (!gfx.init(hwnd, static_cast<uint32_t>(pixelW), static_cast<uint32_t>(pixelH), opt.gpuPref)) {
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    const std::filesystem::path exeDir = getExeDir();

    ba::SpineRendererD3D11 renderer;
    if (!renderer.init(gfx.device(), exeDir / "shaders" / "spine_d3d11.hlsl")) {
        std::fprintf(stderr, "[Renderer] Failed to initialize SpineRendererD3D11.\n");
        gfx.shutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    ba::PostProcessD3D11 postProcess;
    postProcess.init(gfx.device(), gfx.width(), gfx.height(), exeDir / "shaders" / "postprocess_d3d11.hlsl");

    ba::VfxLayersD3D11 vfxLayers;
    vfxLayers.init(gfx.device(), exeDir / "shaders" / "bokeh_glitter_d3d11.hlsl");

    ba::ClickFxD3D11 clickFx;
    clickFx.init(gfx.device(), gfx.width(), gfx.height(), exeDir / "shaders" / "click_fx_d3d11.hlsl");

    ba::SubtitleRendererD3D11 subtitleRenderer;
    subtitleRenderer.init(gfx.device());

    if (opt.phase2Test || opt.phase3Test || opt.stressInteract) {
        const int rc = opt.stressInteract
                           ? runStressInteractTest(gfx, renderer, postProcess, vfxLayers, clickFx, subtitleRenderer)
                           : (opt.phase3Test
                                  ? runPhase3Test(gfx, renderer, postProcess, vfxLayers, clickFx)
                                  : runPhase2Test(gfx, subtitleRenderer));
        subtitleRenderer.shutdown();
        clickFx.shutdown();
        vfxLayers.shutdown();
        postProcess.shutdown();
        renderer.shutdown();
        gfx.shutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return rc;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    {
        ImGuiStyle& st = ImGui::GetStyle();
        st.WindowRounding = 0.0f;
        st.ChildRounding = 6.0f;
        st.FrameRounding = 5.0f;
        st.PopupRounding = 6.0f;
        st.TabRounding = 5.0f;
        st.GrabRounding = 12.0f;
        st.GrabMinSize = 10.0f;
        st.ScrollbarRounding = 3.0f;
        st.ScrollbarSize = 6.0f;
        st.FrameBorderSize = 1.0f;
        st.ChildBorderSize = 1.0f;
        st.WindowPadding = ImVec2(10.0f, 10.0f);
        st.FramePadding = ImVec2(7.0f, 4.0f);
        st.ItemSpacing = ImVec2(6.0f, 6.0f);
        st.Colors[ImGuiCol_Text] = ImVec4(0.886f, 0.910f, 0.941f, 1.00f);
        st.Colors[ImGuiCol_TextDisabled] = ImVec4(0.580f, 0.639f, 0.722f, 1.00f);
        st.Colors[ImGuiCol_WindowBg] = ImVec4(0.059f, 0.086f, 0.133f, 0.91f);
        st.Colors[ImGuiCol_ChildBg] = ImVec4(0.043f, 0.067f, 0.106f, 0.55f);
        st.Colors[ImGuiCol_PopupBg] = ImVec4(0.043f, 0.067f, 0.106f, 0.96f);
        st.Colors[ImGuiCol_Border] = ImVec4(0.580f, 0.639f, 0.722f, 0.18f);
        st.Colors[ImGuiCol_FrameBg] = ImVec4(0.043f, 0.067f, 0.106f, 0.74f);
        st.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.118f, 0.161f, 0.231f, 0.85f);
        st.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.071f, 0.541f, 0.980f, 0.24f);
        st.Colors[ImGuiCol_TitleBg] = ImVec4(0.043f, 0.067f, 0.106f, 0.96f);
        st.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.059f, 0.086f, 0.133f, 0.98f);
        st.Colors[ImGuiCol_Header] = ImVec4(0.118f, 0.161f, 0.231f, 0.70f);
        st.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.071f, 0.541f, 0.980f, 0.24f);
        st.Colors[ImGuiCol_HeaderActive] = ImVec4(0.071f, 0.541f, 0.980f, 0.36f);
        st.Colors[ImGuiCol_Button] = ImVec4(0.118f, 0.161f, 0.231f, 0.72f);
        st.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.200f, 0.255f, 0.333f, 0.88f);
        st.Colors[ImGuiCol_ButtonActive] = ImVec4(0.071f, 0.541f, 0.980f, 0.35f);
        st.Colors[ImGuiCol_CheckMark] = ImVec4(0.071f, 0.541f, 0.980f, 1.00f);
        st.Colors[ImGuiCol_SliderGrab] = ImVec4(0.071f, 0.541f, 0.980f, 0.95f);
        st.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.220f, 0.741f, 0.973f, 1.00f);
        st.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
        st.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.580f, 0.639f, 0.722f, 0.26f);
        st.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.580f, 0.639f, 0.722f, 0.45f);
        st.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.071f, 0.541f, 0.980f, 0.85f);
        st.Colors[ImGuiCol_Separator] = ImVec4(0.580f, 0.639f, 0.722f, 0.16f);
    }

    ImFont* uiTitleFont = nullptr;
    ImFont* uiMonoFont = nullptr;
    {
        std::error_code fontEc;
        ImFontConfig fc{};
        fc.OversampleH = 3;
        fc.OversampleV = 2;
        fc.PixelSnapH = true;
        std::string hudFontPath;
        for (const char* candidate : {R"(C:\Windows\Fonts\segoeui.ttf)", R"(C:\Windows\Fonts\arial.ttf)"}) {
            if (std::filesystem::exists(candidate, fontEc)) {
                hudFontPath = candidate;
                break;
            }
        }
        if (!hudFontPath.empty()) {
            io.Fonts->AddFontFromFileTTF(hudFontPath.c_str(), 14.5f, &fc);
        } else {
            io.Fonts->AddFontDefault();
        }
        if (std::filesystem::exists(R"(C:\Windows\Fonts\segoeuib.ttf)", fontEc)) {
            uiTitleFont = io.Fonts->AddFontFromFileTTF(R"(C:\Windows\Fonts\segoeuib.ttf)", 15.5f, &fc);
        }
        if (std::filesystem::exists(R"(C:\Windows\Fonts\consola.ttf)", fontEc)) {
            uiMonoFont = io.Fonts->AddFontFromFileTTF(R"(C:\Windows\Fonts\consola.ttf)", 12.5f, &fc);
        }
    }

    ImGui_ImplSDL3_InitForD3D(window);
    ImGui_ImplDX11_Init(gfx.device(), gfx.context());

    ba::AudioEngine audio;
    if (!isSmokeTest) audio.init();

    ba::CharacterConfig charCfg = ba::loadCharacterConfig(opt.charDir);
    ba::SpineCharacter character;
    bool loaded = false;

    character.setBgmCallback([&]() {
        if (!isSmokeTest && !charCfg.bgmPath.empty()) {
            audio.playBgm(charCfg.bgmPath, true);
        }
    });
    character.setIntroCutCallback([&](int cutIdx, bool hasSeed, int seed) {
        vfxLayers.onIntroCut(cutIdx, hasSeed, seed);
    });
    character.setFinalCutPostCallback([&](float durationMs) {
        if (character.config().postProcess.hasAnyEffect) {
            postProcess.playStartIntro(character.config().postProcess, std::max(0.05f, durationMs * 0.001f));
        }
    });

    if (charCfg.valid) {
        if (opt.ecoMode) charCfg.postProcess.ecoMode = true;
        character.resizeViewport(static_cast<float>(gfx.width()), static_cast<float>(gfx.height()));
        loaded = character.load(std::make_unique<ba::D3D11TextureLoader>(gfx.device()), charCfg, !opt.skipIntro);
        if (loaded) {
            ba::ViewportCameraConfig cam = character.cameraConfig();
            if (opt.hasScale) cam.l2dScale = opt.scale;
            if (opt.hasOffsetX) cam.l2dOffsetX = opt.offsetX;
            if (opt.hasOffsetY) cam.l2dOffsetY = opt.offsetY;
            if (opt.hasParallax) cam.enableParallax = opt.enableParallax;
            if (opt.parallaxStrength > 0.0f) cam.parallaxStrength = opt.parallaxStrength;
            character.setCameraConfig(cam);

            vfxLayers.enableBokeh = charCfg.defaultBokehShow;
            vfxLayers.userBokehOpacity = charCfg.defaultBokehOpacity;
            vfxLayers.enableGlitter = charCfg.defaultGlitterShow;
            vfxLayers.userGlitterOpacity = charCfg.defaultGlitterOpacity;
            vfxLayers.loadForCharacter(charCfg, static_cast<float>(gfx.width()), static_cast<float>(gfx.height()));

            clickFx.setEnabled(charCfg.defaultClickFx);
            clickFx.setClickEnabled(charCfg.defaultClickFxClick);
            clickFx.setTrailEnabled(charCfg.defaultClickFxTrail);
            clickFx.setEcoMode(charCfg.postProcess.ecoMode);

            if (!opt.skipIntro && charCfg.postProcess.hasAnyEffect) {
                postProcess.playStartIntro(character.config().postProcess, charCfg.postProcessIntroMs * 0.001f);
            }
        }
    }

    if (isSmokeTest && !loaded) {
        std::fprintf(stderr, "{\"ok\":false,\"error\":\"%s\"}\n",
                     (charCfg.valid ? character.lastError() : charCfg.errorMessage).c_str());
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplSDL3_Shutdown();
        ImGui::DestroyContext();
        subtitleRenderer.shutdown();
        clickFx.shutdown();
        vfxLayers.shutdown();
        postProcess.shutdown();
        renderer.shutdown();
        gfx.shutdown();
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 2;
    }

    ba::TouchPhysics touchPhysics;
    ba::DevToolsPanel devTools;
    ba::PerfMonitor perf;
    StageBlitD3D11 stageBlit;

    if (loaded) {
        audio.setVolume(charCfg.defaultBgmVolume);
        audio.setVoiceVolume(charCfg.defaultVoiceVolume);
        touchPhysics.bindCharacter(character);
        gfx.trim();
    }

    character.setEventCallback([&](const std::string& strVal, const std::string& evName) {
        touchPhysics.onSpineEvent(strVal, evName, character, audio);
    });
    character.setTalkCompleteCallback([&]() {
        touchPhysics.onTalkAnimationComplete();
    });

    bool running = true;
    bool paused = false;
    bool windowFocused = true;
    bool windowMinimized = false;
    bool showHud = true;
    bool showDevTools = opt.studioMode;
    bool showHitboxes = opt.studioMode;
    bool enablePostProcess = charCfg.postProcess.hasAnyEffect;
    bool vsync = opt.vsync;
    float timeScale = 1.0f;

    float smokeElapsed = 0.0f;
    uint32_t smokeFrames = 0;
    uint32_t smokeSoftMaskPasses = 0;
    uint32_t smokeDrawCalls = 0;
    uint32_t smokeTriangles = 0;
    float smokeMaxParallaxX = 0.0f;

    Uint64 lastCounter = SDL_GetPerformanceCounter();
    const double perfFreq = static_cast<double>(SDL_GetPerformanceFrequency());

    auto computeStageViewport = [&]() -> ba::StageViewportRect {
        const float sceneW = std::max(1.0f, static_cast<float>(gfx.width()));
        const float sceneH = std::max(1.0f, static_cast<float>(gfx.height()));
        int winW = 0, winH = 0;
        SDL_GetWindowSize(window, &winW, &winH);
        const float dispW = (winW > 0) ? static_cast<float>(winW) : sceneW;
        const float dispH = (winH > 0) ? static_cast<float>(winH) : sceneH;
        const float fbScaleX = sceneW / dispW;
        const float fbScaleY = sceneH / dispH;

        ba::StageViewportRect r{};
        r.sceneW = sceneW;
        r.sceneH = sceneH;
        if (!showDevTools) {
            r.logW = dispW;
            r.logH = dispH;
            r.physW = sceneW;
            r.physH = sceneH;
            r.fitted = false;
            return r;
        }

        const float dockW = devTools.totalDockWidth();
        const float tlH = devTools.isTimelineOpen() ? devTools.timelineHeight() : 0.0f;
        const float availX = devTools.isDockedRight() ? 0.0f : dockW;
        const float availY = 0.0f;
        const float availW = std::max(64.0f, dispW - dockW);
        const float availH = std::max(64.0f, dispH - tlH);

        const float targetAspect = sceneW / sceneH;
        float fitW = availW;
        float fitH = availH;
        if (availW / availH > targetAspect) {
            fitH = availH;
            fitW = fitH * targetAspect;
        } else {
            fitW = availW;
            fitH = fitW / targetAspect;
        }
        const float fitX = availX + (availW - fitW) * 0.5f;
        const float fitY = availY + (availH - fitH) * 0.5f;

        const float px0 = std::clamp(std::round(fitX * fbScaleX), 0.0f, sceneW - 1.0f);
        const float py0 = std::clamp(std::round(fitY * fbScaleY), 0.0f, sceneH - 1.0f);
        const float pw = std::clamp(std::round(fitW * fbScaleX), 1.0f, sceneW - px0);
        const float ph = std::clamp(std::round(fitH * fbScaleY), 1.0f, sceneH - py0);

        r.physX = px0;
        r.physY = py0;
        r.physW = pw;
        r.physH = ph;
        r.logX = px0 / fbScaleX;
        r.logY = py0 / fbScaleY;
        r.logW = pw / fbScaleX;
        r.logH = ph / fbScaleY;
        r.fitted = true;
        return r;
    };

    while (running) {
        ba::StageViewportRect stageRect = computeStageViewport();
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            ImGui_ImplSDL3_ProcessEvent(&ev);

            if (ev.type == SDL_EVENT_QUIT) {
                running = false;
            } else if (ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
                       ev.type == SDL_EVENT_WINDOW_RESIZED) {
                int w = 0, h = 0;
                SDL_GetWindowSizeInPixels(window, &w, &h);
                if (w > 0 && h > 0) {
                    stageBlit.releaseTarget();
                    gfx.resize(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
                    postProcess.resize(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
                    vfxLayers.resize(static_cast<float>(w), static_cast<float>(h));
                    clickFx.resize(static_cast<uint32_t>(w), static_cast<uint32_t>(h));
                    character.resizeViewport(static_cast<float>(w), static_cast<float>(h));
                    stageRect = computeStageViewport();
                }
            } else if (ev.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                windowFocused = false;
                if (loaded) touchPhysics.onPointerUp(character);
                clickFx.clearPointers();
            } else if (ev.type == SDL_EVENT_WINDOW_FOCUS_GAINED) {
                windowFocused = true;
            } else if (ev.type == SDL_EVENT_WINDOW_MINIMIZED) {
                windowMinimized = true;
                gfx.trim();
            } else if (ev.type == SDL_EVENT_WINDOW_RESTORED) {
                windowMinimized = false;
            } else if (ev.type == SDL_EVENT_KEY_DOWN) {
                const bool altDown = (ev.key.mod & SDL_KMOD_ALT) != 0;
                const bool ctrlOrMeta = (ev.key.mod & (SDL_KMOD_CTRL | SDL_KMOD_GUI)) != 0;
                ba::DevToolsRuntimeState hotkeyRt{
                    &showHitboxes, &paused, &timeScale, &enablePostProcess,
                    &audio, &touchPhysics, gfx.device(), gfx.context(), uiTitleFont, uiMonoFont
                };
                if (ev.key.key == SDLK_F1) {
                    showHud = !showHud;
                } else if (ev.key.key == SDLK_F2 || (altDown && !ctrlOrMeta && ev.key.key == SDLK_B && !io.WantCaptureKeyboard)) {
                    showDevTools = !showDevTools;
                    if (!showDevTools && loaded) devTools.onClose(character, vfxLayers, hotkeyRt);
                } else if (ev.key.key == SDLK_H && !ctrlOrMeta && !io.WantCaptureKeyboard) {
                    showHitboxes = !showHitboxes;
                } else if (!altDown && !ctrlOrMeta && !io.WantCaptureKeyboard && ev.key.key == SDLK_B) {
                    devTools.toggleTab(showDevTools, ba::DevToolsPanel::Tab::Bokeh, character, vfxLayers, hotkeyRt);
                } else if (!altDown && !ctrlOrMeta && !io.WantCaptureKeyboard && ev.key.key == SDLK_G) {
                    devTools.toggleTab(showDevTools, ba::DevToolsPanel::Tab::Glitter, character, vfxLayers, hotkeyRt);
                } else if (ev.key.key == SDLK_SPACE && !io.WantCaptureKeyboard) {
                    paused = !paused;
                    audio.setPaused(paused);
                    touchPhysics.setPaused(paused);
                    clickFx.setPaused(paused);
                } else if (ev.key.key == SDLK_R && !io.WantCaptureKeyboard) {
                    ba::ViewportCameraConfig cam = character.cameraConfig();
                    cam.l2dScale = charCfg.defaultL2dScale;
                    cam.l2dOffsetX = charCfg.defaultL2dOffsetX;
                    cam.l2dOffsetY = charCfg.defaultL2dOffsetY;
                    character.setCameraConfig(cam);
                }
            } else if (!io.WantCaptureMouse) {
                ba::DevToolsRuntimeState evRt{
                    &showHitboxes, &paused, &timeScale, &enablePostProcess,
                    &audio, &touchPhysics, gfx.device(), gfx.context(), uiTitleFont, uiMonoFont
                };
                const bool canvasToolActive = loaded && devTools.isCanvasToolActive(showDevTools, evRt);
                const bool canvasWheelConsumed = loaded && devTools.consumesCanvasWheel(showDevTools, evRt);

                const float vpW = static_cast<float>(gfx.width());
                const float vpH = static_cast<float>(gfx.height());
                float dpiScaleX = 1.0f, dpiScaleY = 1.0f;
                int winW = 1, winH = 1;
                SDL_GetWindowSize(window, &winW, &winH);
                if (winW > 0 && winH > 0) {
                    dpiScaleX = vpW / static_cast<float>(winW);
                    dpiScaleY = vpH / static_cast<float>(winH);
                }

                if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
                    if (!canvasWheelConsumed) {
                        ba::ViewportCameraConfig cam = character.cameraConfig();
                        const float factor = (ev.wheel.y > 0.0f) ? 1.05f : 0.95238f;
                        cam.l2dScale = std::clamp(cam.l2dScale * factor, 0.2f, 4.0f);
                        character.setCameraConfig(cam);
                    }
                } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
                    if (ev.button.button == SDL_BUTTON_LEFT && loaded && !canvasToolActive) {
                        const float wx = ev.button.x * dpiScaleX;
                        const float wy = ev.button.y * dpiScaleY;
                        if (!showDevTools || stageRect.containsWindowPhys(wx, wy)) {
                            float sx = wx, sy = wy;
                            stageRect.windowPhysToScenePhys(wx, wy, sx, sy);
                            touchPhysics.onPointerDown(sx, sy, character, audio);
                            clickFx.onPointerDown(sx, sy, 1);
                        }
                    }
                } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP) {
                    if (ev.button.button == SDL_BUTTON_LEFT && loaded && !canvasToolActive) {
                        touchPhysics.onPointerUp(character);
                        clickFx.onPointerUp(1);
                    }
                } else if (ev.type == SDL_EVENT_MOUSE_MOTION) {
                    const float wx = ev.motion.x * dpiScaleX;
                    const float wy = ev.motion.y * dpiScaleY;
                    float sx = wx, sy = wy;
                    stageRect.windowPhysToScenePhys(wx, wy, sx, sy);
                    const float clampX = std::clamp(sx, 0.0f, vpW);
                    const float clampY = std::clamp(sy, 0.0f, vpH);
                    character.setParallaxPointer((clampX / std::max(1.0f, vpW)) * 2.0f - 1.0f,
                                                 (clampY / std::max(1.0f, vpH)) * 2.0f - 1.0f);
                    if (loaded && !canvasToolActive) {
                        touchPhysics.onPointerMove(sx, sy, character, audio);
                        clickFx.onPointerMove(sx, sy, 1);
                    }
                }
            }
        }

        if (!isSmokeTest && windowMinimized) {
            SDL_Delay(100);
            lastCounter = SDL_GetPerformanceCounter();
            continue;
        }

        stageRect = computeStageViewport();

        const Uint64 nowCounter = SDL_GetPerformanceCounter();
        float dt = static_cast<float>(static_cast<double>(nowCounter - lastCounter) / perfFreq);
        lastCounter = nowCounter;
        dt = std::clamp(dt, 0.0f, 0.1f);
        if (isSmokeTest && opt.smokeStepDt > 0.0f) {
            dt = opt.smokeStepDt;
        }

        perf.update(dt);

        if (isSmokeTest && opt.enableParallax) {
            character.setParallaxPointer(std::sin(smokeElapsed * 2.0f), std::cos(smokeElapsed * 1.5f));
        }

        if (loaded && !paused) {
            ba::DevToolsRuntimeState stepRt{
                &showHitboxes, &paused, &timeScale, &enablePostProcess,
                &audio, &touchPhysics, gfx.device(), gfx.context(), uiTitleFont, uiMonoFont
            };
            touchPhysics.setEditMode(devTools.isCanvasToolActive(showDevTools, stepRt));
            const float stepDt = dt * timeScale;
            const bool busy = touchPhysics.isInteractionLocked() ||
                              touchPhysics.isDragging() ||
                              touchPhysics.activeState() != ba::InteractionState::None;
            character.setInteractionBusy(busy);
            character.update(stepDt,
                             [&]() { touchPhysics.clearAppliedTouchOffset(character); },
                             [&]() { touchPhysics.stepSpring(stepDt, character); });
            touchPhysics.updateSubtitles(stepDt);
        }
        audio.update(dt);
        if (loaded) {
            clickFx.setEcoMode(character.config().postProcess.ecoMode);
            postProcess.updateIntro(dt * timeScale, paused, character.config().postProcess);
            vfxLayers.update(dt * timeScale, paused, character.elapsedTime());
            clickFx.update(dt * timeScale);
        }

        float fadeRgba[4]{};
        const bool hasFade = loaded && !showHitboxes && character.getFadeOverlay(fadeRgba);
        const float fadeAmount = hasFade ? fadeRgba[3] : 0.0f;

        const float clearColor[4] = {0.0f, 0.0f, 0.067f, 1.0f};
        const bool usePost = loaded && postProcess.isReady() &&
                             !postProcess.isBypassed(character.config().postProcess, enablePostProcess);
        const bool useStageOffscreen = showDevTools && stageBlit.ensureReady(gfx.device(), gfx.width(), gfx.height());
        ID3D11RenderTargetView* sceneRtv = useStageOffscreen ? stageBlit.rtv() : gfx.backbufferRtv();
        if (usePost) {
            postProcess.beginScenePass(gfx.context(), clearColor, character.config().postProcess);
        } else if (useStageOffscreen) {
            ID3D11RenderTargetView* rtvs[] = {sceneRtv};
            gfx.context()->OMSetRenderTargets(1, rtvs, nullptr);
            D3D11_VIEWPORT fullVp{0.0f, 0.0f, static_cast<float>(gfx.width()), static_cast<float>(gfx.height()), 0.0f, 1.0f};
            gfx.context()->RSSetViewports(1, &fullVp);
            gfx.context()->ClearRenderTargetView(sceneRtv, clearColor);
        } else {
            gfx.beginFrame(clearColor);
        }
        if (loaded) {
            renderer.drawCharacter(gfx.context(), character, gfx.width(), gfx.height());
            vfxLayers.draw(gfx.context(), static_cast<float>(gfx.width()), static_cast<float>(gfx.height()),
                           fadeAmount, character.maskLagOffset(), character.cameraConfig().l2dScale);
        }
        if (usePost) {
            postProcess.resolveToBackbuffer(gfx.context(), sceneRtv,
                                            character.config().postProcess, enablePostProcess);
        }
        if (hasFade) {
            renderer.drawFullscreenOverlay(gfx.context(), fadeRgba);
        }
        if (loaded && !isSmokeTest) {
            subtitleRenderer.draw(gfx.context(), sceneRtv,
                                  static_cast<float>(gfx.width()), static_cast<float>(gfx.height()),
                                  touchPhysics.displayedSubtitleStrings(),
                                  touchPhysics.subtitleAlpha(),
                                  character.config().defaultSubtitleStyle);
            clickFx.draw(gfx.context(), sceneRtv);
        }
        if (useStageOffscreen) {
            static constexpr float kStageBackdrop[4] = {0.031f, 0.047f, 0.078f, 1.0f};
            gfx.beginFrame(kStageBackdrop);
            stageBlit.blit(gfx.context(), stageRect, gfx.width(), gfx.height());
        }

        if (isSmokeTest) {
            const auto& rs = renderer.lastStats();
            smokeSoftMaskPasses = std::max(smokeSoftMaskPasses, rs.softMaskPasses);
            smokeDrawCalls = rs.drawCalls;
            smokeTriangles = rs.triangleCount;
            if (character.studentLayer()) {
                smokeMaxParallaxX = std::max(smokeMaxParallaxX, std::abs(character.effectiveCamX()));
            }
            smokeElapsed += dt;
            smokeFrames += 1;
            if (smokeElapsed >= opt.smokeTestSec) running = false;
        }

        if (!isSmokeTest || opt.studioMode) {
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();

            ba::DevToolsRuntimeState dtRt{
                &showHitboxes, &paused, &timeScale, &enablePostProcess,
                &audio, &touchPhysics, gfx.device(), gfx.context(), uiTitleFont, uiMonoFont, stageRect
            };

            if (showDevTools && stageRect.fitted) {
                ImGui::GetBackgroundDrawList()->AddRect(
                    ImVec2(stageRect.logX, stageRect.logY),
                    ImVec2(stageRect.logX + stageRect.logW, stageRect.logY + stageRect.logH),
                    IM_COL32(148, 163, 184, 56), 0.0f, 0, 1.0f);
            }

            if (!showDevTools && showHitboxes && loaded) {
                ImDrawList* bgList = ImGui::GetBackgroundDrawList();
                const float fbX = (io.DisplaySize.x > 0.0f) ? (static_cast<float>(gfx.width()) / io.DisplaySize.x) : 1.0f;
                const float fbY = (io.DisplaySize.y > 0.0f) ? (static_cast<float>(gfx.height()) / io.DisplaySize.y) : 1.0f;
                auto boxes = touchPhysics.getDebugHitboxes(character);
                for (auto b : boxes) {
                    b.centerX /= fbX;
                    b.centerY /= fbY;
                    b.halfW /= fbX;
                    b.halfH /= fbY;
                    drawRotatedHitboxOverlay(bgList, b);
                }
            }

            if (!showDevTools) {
                static bool topLeftHovered = false;
                ImGui::SetNextWindowPos(ImVec2(10.0f, 10.0f), ImGuiCond_Always);
                ImGui::SetNextWindowBgAlpha(0.88f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 10.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 5.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0.0f, 0.0f));
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.580f, 0.639f, 0.722f, 0.22f));
                ImGui::Begin("##TopLeftPill", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav);
                if (ImGui::Button("Lobby DevTools (F2)")) {
                    showDevTools = true;
                }
                if (topLeftHovered && loaded) {
                    ImGui::SameLine();
                    if (ImGui::Button("Replay Intro")) {
                        audio.stopVoice();
                        touchPhysics.reset();
                        touchPhysics.bindCharacter(character);
                        vfxLayers.resetTimeline();
                        character.replayIntro();
                        postProcess.playStartIntro(character.config().postProcess,
                                                   character.config().postProcessIntroMs * 0.001f);
                    }
                }
                topLeftHovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_RootAndChildWindows);
                ImGui::End();
                ImGui::PopStyleColor();
                ImGui::PopStyleVar(5);
            }

            if (showHud) {
                const float dispW = io.DisplaySize.x;
                const float availRightX = (showDevTools && devTools.isDockedRight())
                    ? std::max(64.0f, dispW - devTools.totalDockWidth())
                    : dispW;
                const auto& ps = perf.stats();
                const bool isLinear = enablePostProcess &&
                                      character.config().postProcess.useLinear &&
                                      character.config().postProcess.toggleLinear;
                ImGui::SetNextWindowPos(ImVec2(std::max(12.0f, availRightX - 12.0f), 10.0f), ImGuiCond_Always, ImVec2(1.0f, 0.0f));
                ImGui::SetNextWindowBgAlpha(0.84f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 12.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 5.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
                ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, ImVec2(0.0f, 0.0f));
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.580f, 0.639f, 0.722f, 0.22f));
                ImGui::Begin("##StatusPill", nullptr,
                             ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs);
                if (uiMonoFont) ImGui::PushFont(uiMonoFont);
                if (loaded) {
                    const char* ecoTag = character.config().postProcess.ecoMode ? " | Eco" : "";
                    ImGui::Text("%.1f FPS | %.2f ms | %.0f MB | %s | %s%s",
                                ps.fps, ps.frameTimeMs, ps.workingSetMB,
                                postProcess.bufferLabel(),
                                isLinear ? "Linear" : "sRGB",
                                ecoTag);
                } else {
                    ImGui::TextColored(ImVec4(1.0f, 0.4f, 0.4f, 1.0f), "Load error: %s",
                                       charCfg.valid ? character.lastError().c_str() : charCfg.errorMessage.c_str());
                }
                if (uiMonoFont) ImGui::PopFont();
                ImGui::End();
                ImGui::PopStyleColor();
                ImGui::PopStyleVar(4);
            }

            devTools.draw(showDevTools, character, postProcess, vfxLayers, clickFx, dtRt);

            ImGui::Render();
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        }

        if (!isSmokeTest && windowMinimized) {
            SDL_Delay(100);
            continue;
        }
        gfx.present(isSmokeTest ? false : vsync);
        if (!isSmokeTest && !windowFocused) {
            SDL_Delay(32);
        }
    }

    if (isSmokeTest) {
        perf.update(0.0f);
        const auto& ps = perf.stats();
        const auto& st = character.parityStats();
        std::printf(
            "{\"ok\":true,\"adapter\":\"%s\",\"sid\":\"%s\",\"resourceId\":\"%s\","
            "\"frames\":%u,\"elapsed\":%.2f,\"fps\":%.1f,\"ramMB\":%.1f,"
            "\"layers\":%zu,\"softMask\":%s,\"softMaskPasses\":%u,"
            "\"slotOverrides\":%zu,\"introCuts\":%zu,\"cutTransitions\":%d,"
            "\"repeatingOverlays\":%zu,\"idleR\":%s,\"idleRPool\":%zu,\"idleRTriggers\":%d,"
            "\"hasStartedIdle\":%s,\"track0\":\"%s\","
            "\"maxFade\":%.3f,\"minZoom\":%.3f,\"maxZoom\":%.3f,"
            "\"lagX\":[%.4f,%.4f],\"lagY\":[%.4f,%.4f],\"lagScale\":[%.3f,%.3f],"
            "\"draws\":%u,\"tris\":%u,\"talkCount\":%zu}\n",
            gfx.adapterInfo().name.c_str(),
            charCfg.sid.c_str(),
            charCfg.resourceId.c_str(),
            smokeFrames,
            smokeElapsed,
            ps.fps,
            ps.workingSetMB,
            st.layerCount,
            st.softMaskActive ? "true" : "false",
            smokeSoftMaskPasses,
            st.slotOverrideMatchCount,
            st.introCutCount,
            st.introCutTransitions,
            st.repeatingOverlayCount,
            st.idleRConfigured ? "true" : "false",
            st.idleRPoolCount,
            st.idleRTriggerCount,
            character.isIdleReady() ? "true" : "false",
            character.currentTrack0Anim().c_str(),
            st.maxFadeAlpha,
            st.minZoomScale,
            st.maxZoomScale,
            st.minMaskLagX, st.maxMaskLagX,
            st.minMaskLagY, st.maxMaskLagY,
            st.minMaskLagScale, st.maxMaskLagScale,
            smokeDrawCalls,
            smokeTriangles,
            character.talkSentences().size());
    }

    audio.shutdown();
    character.unload();
    devTools.shutdown();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    subtitleRenderer.shutdown();
    clickFx.shutdown();
    vfxLayers.shutdown();
    postProcess.shutdown();
    renderer.shutdown();
    stageBlit.shutdown();
    gfx.shutdown();
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
