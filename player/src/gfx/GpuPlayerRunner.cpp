#include "EmbeddedSpirvShaders.h"
#include "gfx/GpuPlayerRunner.h"

#include "audio/AudioEngine.h"
#include "core/CharacterConfig.h"
#include "core/PerfMonitor.h"
#include "core/ProjectProperties.h"
#include "gfx/ClickFxGpu.h"
#include "gfx/GpuContext.h"
#include "gfx/GpuTextureLoader.h"
#include "gfx/PostProcessGpu.h"
#include "gfx/PreviewCaptureEncoder.h"
#include "gfx/SpineRendererGpu.h"
#include "gfx/SubtitleRendererGpu.h"
#include "gfx/VfxLayersGpu.h"
#include "platform/IIpcServer.h"
#include "spine/SpineCharacter.h"
#include "spine/TouchPhysics.h"

#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <spine/Animation.h>
#include <spine/AnimationState.h>
#include <spine/Attachment.h>
#include <spine/Bone.h>
#include <spine/BoneData.h>
#include <spine/MeshAttachment.h>
#include <spine/RegionAttachment.h>
#include <spine/Skeleton.h>
#include <spine/SkeletonData.h>
#include <spine/Slot.h>
#include <spine/SlotData.h>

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
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <regex>
#include <string>
#include <thread>
#include <unordered_map>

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

constexpr float kPi = 3.14159265358979323846f;
constexpr const char* kVfxPhaseNames[3] = {"beforeZoom", "duringZoom", "afterZoom"};
constexpr const char* kHitboxKeys[6] = {"pat1", "pat2", "talk", "talk2", "look", "cheek"};

nlohmann::json jnum(double v, int decimals = 4) {
    if (!std::isfinite(v)) return 0;
    const double scale = std::pow(10.0, decimals);
    double r = std::round(v * scale) / scale;
    if (r == 0.0) r = 0.0;
    const double nearest = std::round(r);
    if (std::abs(r - nearest) < 1e-9 && std::abs(nearest) < 9e15) {
        return static_cast<int64_t>(std::llround(nearest));
    }
    return r;
}

float wrapAnglePi(float a) {
    while (a > kPi) a -= 2.0f * kPi;
    while (a < -kPi) a += 2.0f * kPi;
    if (std::abs(a) < 0.03f) a = 0.0f;
    return a;
}

HitboxBounds* hitboxPtrForKey(CharacterConfig& cfg, const std::string& key) {
    if (key == "pat1" || key == "pat") return &cfg.pat1Bounds;
    if (key == "pat2") return &cfg.pat2Bounds;
    if (key == "talk") return &cfg.talkBounds;
    if (key == "talk2") return &cfg.talk2Bounds;
    if (key == "look") return &cfg.lookBounds;
    if (key == "cheek" || key == "chin") return &cfg.cheekBounds;
    return nullptr;
}

const HitboxBounds* hitboxPtrForKey(const CharacterConfig& cfg, const std::string& key) {
    if (key == "pat1" || key == "pat") return &cfg.pat1Bounds;
    if (key == "pat2") return &cfg.pat2Bounds;
    if (key == "talk") return &cfg.talkBounds;
    if (key == "talk2") return &cfg.talk2Bounds;
    if (key == "look") return &cfg.lookBounds;
    if (key == "cheek" || key == "chin") return &cfg.cheekBounds;
    return nullptr;
}

HitboxBounds defaultBoundsForKey(const std::string& key) {
    if (key == "talk" || key == "talk2") return {true, 0.06f, 0.08f, 0.0f, 0.06f, 0.0f};
    if (key == "cheek" || key == "chin") return {true, 0.05f, 0.05f, 0.0f, 0.0f, 0.0f};
    return {true, 0.06f, 0.05f, 0.0f, 0.0f, 0.0f};
}

void hitboxStyle(const std::string& key, const char*& label, float rgb[3]) {
    if (key == "pat1" || key == "pat") { label = "PAT 1"; rgb[0] = 0.18f; rgb[1] = 0.85f; rgb[2] = 0.42f; }
    else if (key == "pat2")            { label = "PAT 2"; rgb[0] = 0.13f; rgb[1] = 0.83f; rgb[2] = 0.93f; }
    else if (key == "talk")            { label = "TALK";  rgb[0] = 0.96f; rgb[1] = 0.68f; rgb[2] = 0.16f; }
    else if (key == "talk2")           { label = "TALK 2"; rgb[0] = 0.98f; rgb[1] = 0.52f; rgb[2] = 0.24f; }
    else if (key == "look")            { label = "LOOK";  rgb[0] = 0.35f; rgb[1] = 0.65f; rgb[2] = 0.98f; }
    else if (key == "cheek" || key == "chin") { label = "CHEEK"; rgb[0] = 0.96f; rgb[1] = 0.44f; rgb[2] = 0.71f; }
    else                               { label = key.c_str(); rgb[0] = 0.71f; rgb[1] = 0.71f; rgb[2] = 1.0f; }
}

std::string formatHexColorRgb(const std::array<float, 3>& rgb) {
    auto ch = [](float v) -> int { return std::clamp(static_cast<int>(std::lround(v * 255.0f)), 0, 255); };
    char buf[16]{};
    std::snprintf(buf, sizeof(buf), "#%02X%02X%02X", ch(rgb[0]), ch(rgb[1]), ch(rgb[2]));
    return buf;
}

bool readJsonFileLocal(const std::filesystem::path& p, nlohmann::json& out) {
    std::error_code ec;
    if (!std::filesystem::exists(p, ec)) return false;
    std::ifstream ifs(p, std::ios::binary);
    if (!ifs) return false;
    nlohmann::json parsed = nlohmann::json::parse(ifs, nullptr, false);
    if (parsed.is_discarded()) return false;
    out = std::move(parsed);
    return true;
}

bool writeJsonAtomicLocal(const std::filesystem::path& filePath, const nlohmann::json& doc, std::string& outErr) {
    std::error_code ec;
    std::filesystem::create_directories(filePath.parent_path(), ec);
    std::filesystem::path tmpPath = filePath;
    tmpPath += ".tmp";
    {
        std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
        if (!ofs) {
            outErr = "Open failed";
            return false;
        }
        ofs << doc.dump(2) << '\n';
        if (!ofs.good()) {
            outErr = "Write failed";
            return false;
        }
    }
    std::filesystem::rename(tmpPath, filePath, ec);
    if (ec) {
        std::error_code ec2;
        std::filesystem::copy_file(tmpPath, filePath, std::filesystem::copy_options::overwrite_existing, ec2);
        std::filesystem::remove(tmpPath, ec2);
        if (ec2) {
            outErr = "Rename failed: " + ec2.message();
            return false;
        }
    }
    return true;
}

nlohmann::json buildBokehJsonSnippetLocal(const VfxLayersCore& vfx, const nlohmann::json* existingEntry) {
    using nlohmann::json;
    json out = (existingEntry && existingEntry->is_object()) ? *existingEntry : json::object();
    out["seed"] = vfx.bokehSeed();
    out["crossLayerMinDist"] = jnum(vfx.bokehCrossLayerMinDist(), 2);
    out["ringCenter"] = jnum(vfx.bokehRingCenter(), 2);
    out["ringFalloff"] = jnum(vfx.bokehRingFalloff(), 2);
    out["color"] = formatHexColorRgb(vfx.bokehColor());

    json tl = (out.contains("timeline") && out["timeline"].is_object()) ? out["timeline"] : json::object();
    tl["zoomStart"] = jnum(vfx.bokehZoomStart(), 3);
    tl["zoomEnd"] = jnum(vfx.bokehZoomEnd(), 3);
    out["timeline"] = std::move(tl);

    json masks = (out.contains("masks") && out["masks"].is_object()) ? out["masks"] : json::object();
    for (int p = 0; p < 3; ++p) {
        if (!masks.contains(kVfxPhaseNames[p])) {
            masks[kVfxPhaseNames[p]] = std::string("./masks/bokeh_") + kVfxPhaseNames[p] + ".png";
        }
    }
    out["masks"] = std::move(masks);

    const char* lNames[] = {"large", "small"};
    json layers = (out.contains("layers") && out["layers"].is_object()) ? out["layers"] : json::object();
    json sizeScale = json::object();
    json opScale = json::object();
    for (int l = 0; l < 2; ++l) {
        json lObj = (layers.contains(lNames[l]) && layers[lNames[l]].is_object()) ? layers[lNames[l]] : json::object();
        json ssL = json::object();
        json osL = json::object();
        for (int p = 0; p < 3; ++p) {
            const auto& pc = vfx.bokehPhaseCfg(l, p);
            json pObj = (lObj.contains(kVfxPhaseNames[p]) && lObj[kVfxPhaseNames[p]].is_object())
                            ? lObj[kVfxPhaseNames[p]] : json::object();
            pObj["count"] = pc.count;
            pObj["minSpacingRatio"] = jnum(pc.minSpacingRatio, 2);
            pObj["shape"] = pc.isGradient ? "gradient" : "solid";
            pObj["edgeSoftness"] = jnum(pc.edgeSoftness, 2);
            pObj["opacity"] = jnum(pc.opacity, 2);
            pObj["ringCenter"] = jnum(pc.ringCenter, 2);
            pObj["ringFalloff"] = jnum(pc.ringFalloff, 2);
            lObj[kVfxPhaseNames[p]] = std::move(pObj);
            ssL[kVfxPhaseNames[p]] = jnum(pc.sizeScale, 2);
            osL[kVfxPhaseNames[p]] = jnum(pc.opacityScale, 2);
        }
        layers[lNames[l]] = std::move(lObj);
        sizeScale[lNames[l]] = std::move(ssL);
        opScale[lNames[l]] = std::move(osL);
    }
    out["layers"] = std::move(layers);

    json manual = json::array();
    for (int l = 0; l < 2; ++l) {
        for (int p = 0; p < 3; ++p) {
            for (const auto& pt : vfx.bokehManualPoints(l, p)) {
                manual.push_back(json{{"phase", kVfxPhaseNames[p]}, {"layer", lNames[l]},
                                      {"x", jnum(pt.x, 4)}, {"y", jnum(pt.y, 4)}});
            }
        }
    }
    out["manualPositions"] = std::move(manual);
    out["sizeScale"] = std::move(sizeScale);
    out["opacityScale"] = std::move(opScale);
    return out;
}

nlohmann::json buildGlitterJsonSnippetLocal(const VfxLayersCore& vfx, const nlohmann::json* existingEntry) {
    using nlohmann::json;
    json out = (existingEntry && existingEntry->is_object()) ? *existingEntry : json::object();
    out["seed"] = vfx.glitterSeed();
    out["color"] = formatHexColorRgb(vfx.glitterColor());
    json tl = (out.contains("timeline") && out["timeline"].is_object()) ? out["timeline"] : json::object();
    tl["zoomStart"] = jnum(vfx.glitterZoomStart(), 3);
    tl["zoomEnd"] = jnum(vfx.glitterZoomEnd(), 3);
    out["timeline"] = std::move(tl);

    json masks = (out.contains("masks") && out["masks"].is_object()) ? out["masks"] : json::object();
    for (int p = 0; p < 3; ++p) {
        if (!masks.contains(kVfxPhaseNames[p])) {
            masks[kVfxPhaseNames[p]] = std::string("./masks/glitter_") + kVfxPhaseNames[p] + ".png";
        }
    }
    out["masks"] = std::move(masks);

    json layers = (out.contains("layers") && out["layers"].is_object()) ? out["layers"] : json::object();
    for (int p = 0; p < 3; ++p) {
        const auto& gc = vfx.glitterPhaseCfg(p);
        json pObj = (layers.contains(kVfxPhaseNames[p]) && layers[kVfxPhaseNames[p]].is_object())
                        ? layers[kVfxPhaseNames[p]] : json::object();
        pObj["enabled"] = gc.enabled;
        pObj["count"] = gc.count;
        pObj["minSize"] = jnum(gc.minSize, 2);
        pObj["maxSize"] = jnum(gc.maxSize, 2);
        pObj["opacity"] = jnum(gc.opacity, 2);
        pObj["speed"] = jnum(gc.speed, 4);
        pObj["twinkleSpeed"] = jnum(gc.twinkleSpeed, 2);
        layers[kVfxPhaseNames[p]] = std::move(pObj);
    }
    out["layers"] = std::move(layers);
    return out;
}

struct DevOverlayGpu {
    struct CachedLabel {
        SDL_GPUTexture* tex = nullptr;
        uint32_t w = 0;
        uint32_t h = 0;
    };
    struct LabelDraw {
        std::string text;
        float x = 0.0f;
        float y = 0.0f;
        float r = 1.0f;
        float g = 1.0f;
        float b = 1.0f;
        bool center = false;
    };

    SDL_GPUDevice* device = nullptr;
    SDL_GPUGraphicsPipeline* pipeline = nullptr;
    SDL_GPUSampler* sampler = nullptr;
    SDL_GPUTexture* whiteTex = nullptr;
    bool whiteUploaded = false;
    SDL_GPUTexture* maskTex = nullptr;
    SDL_GPUTransferBuffer* maskTransfer = nullptr;
    bool maskTexReady = false;
    bool drawMaskQuad = false;
    float maskX = 0.0f, maskY = 0.0f, maskW = 0.0f, maskH = 0.0f;
    float maskTint[4] = {0.22f, 0.74f, 0.97f, 0.36f};
    SDL_GPUBuffer* vb = nullptr;
    SDL_GPUBuffer* ib = nullptr;
    SDL_GPUTransferBuffer* transfer = nullptr;
    uint32_t vbCap = 0;
    uint32_t ibCap = 0;
    uint32_t transferCap = 0;
    OverlayRasterizer rasterizer;
    std::unordered_map<std::string, CachedLabel> labelCache;
    std::vector<LabelDraw> queuedLabels;

    std::vector<SpineGpuVertex> verts;
    std::vector<uint16_t> indices;
    float invW = 1.0f;
    float invH = 1.0f;

    bool init(SDL_GPUDevice* dev, SDL_GPUTextureFormat fmt) {
        shutdown();
        if (!dev || fmt == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
        device = dev;
        rasterizer.init();

        SDL_GPUShader* vs = createGpuShader(device, ba::spirv::kSpineVSMain, ba::dxil::kSpineVSMain,
                                            "VSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, "DevOverlayGpu");
        SDL_GPUShader* ps = createGpuShader(device, ba::spirv::kSpinePSMain, ba::dxil::kSpinePSMain,
                                            "PSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "DevOverlayGpu");
        if (!vs || !ps) {
            if (ps) SDL_ReleaseGPUShader(device, ps);
            if (vs) SDL_ReleaseGPUShader(device, vs);
            return false;
        }

        const SDL_GPUVertexBufferDescription vbDesc{0, static_cast<Uint32>(sizeof(SpineGpuVertex)), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
        const SDL_GPUVertexAttribute attrs[4] = {
            {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(SpineGpuVertex, x))},
            {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(SpineGpuVertex, u))},
            {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(SpineGpuVertex, r))},
            {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(SpineGpuVertex, dr))},
        };
        SDL_GPUColorTargetDescription colorDesc{};
        colorDesc.format = fmt;
        colorDesc.blend_state.enable_blend = true;
        colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
        colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
        colorDesc.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G |
                                                 SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;

        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vs;
        pi.fragment_shader = ps;
        pi.vertex_input_state.vertex_buffer_descriptions = &vbDesc;
        pi.vertex_input_state.num_vertex_buffers = 1;
        pi.vertex_input_state.vertex_attributes = attrs;
        pi.vertex_input_state.num_vertex_attributes = 4;
        pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        pi.target_info.color_target_descriptions = &colorDesc;
        pi.target_info.num_color_targets = 1;
        pipeline = SDL_CreateGPUGraphicsPipeline(device, &pi);
        SDL_ReleaseGPUShader(device, ps);
        SDL_ReleaseGPUShader(device, vs);
        if (!pipeline) return false;

        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = SDL_GPU_FILTER_LINEAR;
        si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
        si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        sampler = SDL_CreateGPUSampler(device, &si);

        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = 1;
        ti.height = 1;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        whiteTex = SDL_CreateGPUTexture(device, &ti);
        whiteUploaded = false;

        verts.reserve(4096);
        indices.reserve(8192);
        return sampler != nullptr && whiteTex != nullptr;
    }

    void shutdown() {
        if (device) {
            for (auto& kv : labelCache) {
                if (kv.second.tex) SDL_ReleaseGPUTexture(device, kv.second.tex);
            }
            if (maskTransfer) SDL_ReleaseGPUTransferBuffer(device, maskTransfer);
            if (maskTex) SDL_ReleaseGPUTexture(device, maskTex);
            if (whiteTex) SDL_ReleaseGPUTexture(device, whiteTex);
            if (transfer) SDL_ReleaseGPUTransferBuffer(device, transfer);
            if (ib) SDL_ReleaseGPUBuffer(device, ib);
            if (vb) SDL_ReleaseGPUBuffer(device, vb);
            if (sampler) SDL_ReleaseGPUSampler(device, sampler);
            if (pipeline) SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
        }
        labelCache.clear();
        queuedLabels.clear();
        maskTransfer = nullptr;
        maskTex = nullptr;
        maskTexReady = false;
        drawMaskQuad = false;
        whiteTex = nullptr;
        whiteUploaded = false;
        transfer = nullptr;
        ib = nullptr;
        vb = nullptr;
        vbCap = ibCap = transferCap = 0;
        sampler = nullptr;
        pipeline = nullptr;
        rasterizer.shutdown();
        device = nullptr;
    }

    void begin(float vpW, float vpH) {
        verts.clear();
        indices.clear();
        queuedLabels.clear();
        drawMaskQuad = false;
        invW = (vpW > 1.0f) ? (2.0f / vpW) : 0.0f;
        invH = (vpH > 1.0f) ? (2.0f / vpH) : 0.0f;
    }

    void addQuadFilled(float ax, float ay, float bx, float by, float cx, float cy, float dx, float dy,
                       float r, float g, float b, float a) {
        if (verts.size() + 4 > 65000) return;
        const uint16_t base = static_cast<uint16_t>(verts.size());
        verts.push_back(makeV(ax, ay, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(bx, by, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(cx, cy, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(dx, dy, 0.5f, 0.5f, r, g, b, a));
        indices.push_back(base);
        indices.push_back(static_cast<uint16_t>(base + 1));
        indices.push_back(static_cast<uint16_t>(base + 2));
        indices.push_back(base);
        indices.push_back(static_cast<uint16_t>(base + 2));
        indices.push_back(static_cast<uint16_t>(base + 3));
    }

    void addRectFilled(float x, float y, float w, float h, float r, float g, float b, float a) {
        addQuadFilled(x, y, x + w, y, x + w, y + h, x, y + h, r, g, b, a);
    }

    void addRectOutline(float x, float y, float w, float h, float t, float r, float g, float b, float a) {
        addLine(x, y, x + w, y, t, r, g, b, a);
        addLine(x + w, y, x + w, y + h, t, r, g, b, a);
        addLine(x + w, y + h, x, y + h, t, r, g, b, a);
        addLine(x, y + h, x, y, t, r, g, b, a);
    }

    void addLabel(const std::string& text, float x, float y, float r, float g, float b, bool center = false) {
        if (!text.empty()) queuedLabels.push_back({text, x, y, r, g, b, center});
    }

    void setMaskOverlay(float x, float y, float w, float h, float r, float g, float b, float a) {
        drawMaskQuad = true;
        maskX = x; maskY = y; maskW = w; maskH = h;
        maskTint[0] = r; maskTint[1] = g; maskTint[2] = b; maskTint[3] = a;
    }

    bool uploadMaskGrid(SDL_GPUCommandBuffer* cmd, const std::array<uint8_t, VfxLayersCore::kMaskW * VfxLayersCore::kMaskH>& grid) {
        if (!device || !cmd) return false;
        constexpr uint32_t kW = static_cast<uint32_t>(VfxLayersCore::kMaskW);
        constexpr uint32_t kH = static_cast<uint32_t>(VfxLayersCore::kMaskH);
        constexpr uint32_t kBytes = kW * kH * 4u;
        if (!maskTex) {
            SDL_GPUTextureCreateInfo ti{};
            ti.type = SDL_GPU_TEXTURETYPE_2D;
            ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
            ti.width = kW;
            ti.height = kH;
            ti.layer_count_or_depth = 1;
            ti.num_levels = 1;
            maskTex = SDL_CreateGPUTexture(device, &ti);
        }
        if (!maskTransfer) {
            SDL_GPUTransferBufferCreateInfo tbi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, kBytes, 0};
            maskTransfer = SDL_CreateGPUTransferBuffer(device, &tbi);
        }
        if (!maskTex || !maskTransfer) return false;

        auto* dst = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device, maskTransfer, true));
        if (!dst) return false;
        for (size_t i = 0; i < grid.size(); ++i) {
            const uint8_t on = grid[i] ? 255u : 0u;
            dst[i * 4u + 0u] = on;
            dst[i * 4u + 1u] = on;
            dst[i * 4u + 2u] = on;
            dst[i * 4u + 3u] = on;
        }
        SDL_UnmapGPUTransferBuffer(device, maskTransfer);

        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
        if (!cp) return false;
        SDL_GPUTextureTransferInfo src{maskTransfer, 0, kW, kH};
        SDL_GPUTextureRegion region{maskTex, 0, 0, 0, 0, 0, kW, kH, 1};
        SDL_UploadToGPUTexture(cp, &src, &region, false);
        SDL_EndGPUCopyPass(cp);
        maskTexReady = true;
        return true;
    }

    SpineGpuVertex makeV(float px, float py, float u, float v, float r, float g, float b, float a) const {
        return SpineGpuVertex{px * invW - 1.0f, 1.0f - py * invH, u, v, r, g, b, a, 0.0f, 0.0f, 0.0f, 0.0f};
    }

    void addTri(float ax, float ay, float bx, float by, float cx, float cy, float r, float g, float b, float a) {
        if (verts.size() + 3 > 65000) return;
        const uint16_t base = static_cast<uint16_t>(verts.size());
        verts.push_back(makeV(ax, ay, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(bx, by, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(cx, cy, 0.5f, 0.5f, r, g, b, a));
        indices.push_back(base);
        indices.push_back(static_cast<uint16_t>(base + 1));
        indices.push_back(static_cast<uint16_t>(base + 2));
    }

    void addLine(float x0, float y0, float x1, float y1, float width, float r, float g, float b, float a) {
        const float dx = x1 - x0, dy = y1 - y0;
        const float len = std::sqrt(dx * dx + dy * dy);
        if (len < 0.25f || verts.size() + 4 > 65000) return;
        const float hw = width * 0.5f;
        const float nx = (-dy / len) * hw;
        const float ny = (dx / len) * hw;
        const uint16_t base = static_cast<uint16_t>(verts.size());
        verts.push_back(makeV(x0 + nx, y0 + ny, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(x0 - nx, y0 - ny, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(x1 - nx, y1 - ny, 0.5f, 0.5f, r, g, b, a));
        verts.push_back(makeV(x1 + nx, y1 + ny, 0.5f, 0.5f, r, g, b, a));
        indices.push_back(base);
        indices.push_back(static_cast<uint16_t>(base + 1));
        indices.push_back(static_cast<uint16_t>(base + 2));
        indices.push_back(base);
        indices.push_back(static_cast<uint16_t>(base + 2));
        indices.push_back(static_cast<uint16_t>(base + 3));
    }

    void addCircle(float cx, float cy, float radius, float r, float g, float b, float a) {
        constexpr int kSegs = 12;
        if (verts.size() + kSegs + 1 > 65000) return;
        const uint16_t center = static_cast<uint16_t>(verts.size());
        verts.push_back(makeV(cx, cy, 0.5f, 0.5f, r, g, b, a));
        for (int i = 0; i < kSegs; ++i) {
            const float ang = static_cast<float>(i) * (6.2831853f / kSegs);
            verts.push_back(makeV(cx + std::cos(ang) * radius, cy + std::sin(ang) * radius, 0.5f, 0.5f, r, g, b, a));
        }
        for (int i = 0; i < kSegs; ++i) {
            indices.push_back(center);
            indices.push_back(static_cast<uint16_t>(center + 1 + i));
            indices.push_back(static_cast<uint16_t>(center + 1 + ((i + 1) % kSegs)));
        }
    }

    void addRing(float cx, float cy, float radius, float thickness, float r, float g, float b, float a) {
        constexpr int kSegs = 16;
        for (int i = 0; i < kSegs; ++i) {
            const float a0 = static_cast<float>(i) * (6.2831853f / kSegs);
            const float a1 = static_cast<float>(i + 1) * (6.2831853f / kSegs);
            addLine(cx + std::cos(a0) * radius, cy + std::sin(a0) * radius,
                    cx + std::cos(a1) * radius, cy + std::sin(a1) * radius,
                    thickness, r, g, b, a);
        }
    }

    void addCrosshair(float cx, float cy, float r, float g, float b) {
        addRing(cx, cy, 7.0f, 1.5f, r, g, b, 1.0f);
        addLine(cx - 13.0f, cy, cx + 13.0f, cy, 1.5f, r, g, b, 1.0f);
        addLine(cx, cy - 13.0f, cx, cy + 13.0f, 1.5f, r, g, b, 1.0f);
    }

    const CachedLabel* ensureCachedLabel(SDL_GPUCommandBuffer* cmd, const std::string& text) {
        if (text.empty()) return nullptr;
        auto it = labelCache.find(text);
        if (it != labelCache.end() && it->second.tex) return &it->second;
        if (labelCache.size() >= 32) {
            for (auto& kv : labelCache) {
                if (kv.second.tex) SDL_ReleaseGPUTexture(device, kv.second.tex);
            }
            labelCache.clear();
        }
        RasterImage img;
        if (!rasterizer.rasterizeCornerHud(text, img) || img.width == 0 || img.height == 0) return nullptr;
        SDL_GPUTextureCreateInfo ti{};
        ti.type = SDL_GPU_TEXTURETYPE_2D;
        ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ti.width = img.width;
        ti.height = img.height;
        ti.layer_count_or_depth = 1;
        ti.num_levels = 1;
        SDL_GPUTexture* tex = SDL_CreateGPUTexture(device, &ti);
        if (!tex) return nullptr;
        const uint32_t bytes = img.width * img.height * 4u;
        SDL_GPUTransferBufferCreateInfo tbi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
        SDL_GPUTransferBuffer* tb = SDL_CreateGPUTransferBuffer(device, &tbi);
        if (!tb) {
            SDL_ReleaseGPUTexture(device, tex);
            return nullptr;
        }
        void* p = SDL_MapGPUTransferBuffer(device, tb, false);
        if (p) {
            std::memcpy(p, img.rgba.data(), bytes);
            SDL_UnmapGPUTransferBuffer(device, tb);
            SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
            if (cp) {
                SDL_GPUTextureTransferInfo src{tb, 0, img.width, img.height};
                SDL_GPUTextureRegion dst{tex, 0, 0, 0, 0, 0, img.width, img.height, 1};
                SDL_UploadToGPUTexture(cp, &src, &dst, false);
                SDL_EndGPUCopyPass(cp);
            }
        }
        SDL_ReleaseGPUTransferBuffer(device, tb);
        auto [ins, _] = labelCache.emplace(text, CachedLabel{tex, img.width, img.height});
        return &ins->second;
    }

    void draw(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* target, float vpW, float vpH) {
        if (!device || !pipeline || !cmd || !target) return;
        const bool hasMask = drawMaskQuad && maskTexReady && maskTex != nullptr;
        struct ResolvedLabel {
            SDL_GPUTexture* tex;
            uint32_t firstIdx;
        };
        std::vector<ResolvedLabel> resolvedLabels;
        resolvedLabels.reserve(queuedLabels.size());

        const uint32_t geomIdxCount = static_cast<uint32_t>(indices.size());
        auto appendQuad = [&](float x, float y, float w, float h, float r, float g, float b, float a) -> uint32_t {
            if (verts.size() + 4 > 65000) return UINT32_MAX;
            const uint32_t firstIdx = static_cast<uint32_t>(indices.size());
            const uint16_t base = static_cast<uint16_t>(verts.size());
            verts.push_back(makeV(x, y, 0.0f, 0.0f, r, g, b, a));
            verts.push_back(makeV(x, y + h, 0.0f, 1.0f, r, g, b, a));
            verts.push_back(makeV(x + w, y + h, 1.0f, 1.0f, r, g, b, a));
            verts.push_back(makeV(x + w, y, 1.0f, 0.0f, r, g, b, a));
            indices.push_back(base);
            indices.push_back(static_cast<uint16_t>(base + 1));
            indices.push_back(static_cast<uint16_t>(base + 2));
            indices.push_back(base);
            indices.push_back(static_cast<uint16_t>(base + 2));
            indices.push_back(static_cast<uint16_t>(base + 3));
            return firstIdx;
        };

        uint32_t maskFirstIdx = UINT32_MAX;
        if (hasMask) {
            maskFirstIdx = appendQuad(maskX, maskY, maskW, maskH, maskTint[0], maskTint[1], maskTint[2], maskTint[3]);
        }
        for (const auto& ql : queuedLabels) {
            const CachedLabel* cl = ensureCachedLabel(cmd, ql.text);
            if (!cl || !cl->tex) continue;
            const float lw = static_cast<float>(cl->w);
            const float lh = static_cast<float>(cl->h);
            const float rawX = ql.center ? (ql.x - lw * 0.5f) : (ql.x + 10.0f);
            const float rawY = ql.center ? (ql.y - lh * 0.5f) : (ql.y - lh - 8.0f);
            const float lx = std::clamp(rawX, 4.0f, std::max(4.0f, vpW - lw - 4.0f));
            const float ly = std::clamp(rawY, 4.0f, std::max(4.0f, vpH - lh - 4.0f));
            const uint32_t fi = appendQuad(lx, ly, lw, lh, ql.r, ql.g, ql.b, 1.0f);
            if (fi != UINT32_MAX) resolvedLabels.push_back({cl->tex, fi});
        }
        if (geomIdxCount == 0 && maskFirstIdx == UINT32_MAX && resolvedLabels.empty()) return;

        const uint32_t vbBytes = static_cast<uint32_t>(verts.size() * sizeof(SpineGpuVertex));
        const uint32_t ibBytes = static_cast<uint32_t>(indices.size() * sizeof(uint16_t));
        const uint32_t totalBytes = vbBytes + ibBytes + (whiteUploaded ? 0u : 4u);
        if (vbBytes > vbCap) {
            if (vb) SDL_ReleaseGPUBuffer(device, vb);
            vbCap = std::max(vbBytes, 65536u);
            SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_VERTEX, vbCap, 0};
            vb = SDL_CreateGPUBuffer(device, &bi);
        }
        if (ibBytes > ibCap) {
            if (ib) SDL_ReleaseGPUBuffer(device, ib);
            ibCap = std::max(ibBytes, 32768u);
            SDL_GPUBufferCreateInfo bi{SDL_GPU_BUFFERUSAGE_INDEX, ibCap, 0};
            ib = SDL_CreateGPUBuffer(device, &bi);
        }
        if (totalBytes > transferCap) {
            if (transfer) SDL_ReleaseGPUTransferBuffer(device, transfer);
            transferCap = std::max(totalBytes, 98304u);
            SDL_GPUTransferBufferCreateInfo tbi{SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, transferCap, 0};
            transfer = SDL_CreateGPUTransferBuffer(device, &tbi);
        }
        if (!vb || !ib || !transfer) return;

        auto* dst = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(device, transfer, true));
        if (!dst) return;
        std::memcpy(dst, verts.data(), vbBytes);
        std::memcpy(dst + vbBytes, indices.data(), ibBytes);
        if (!whiteUploaded) {
            const uint8_t px[4] = {255, 255, 255, 255};
            std::memcpy(dst + vbBytes + ibBytes, px, 4);
        }
        SDL_UnmapGPUTransferBuffer(device, transfer);

        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
        if (cp) {
            SDL_GPUTransferBufferLocation vsSrc{transfer, 0};
            SDL_GPUBufferRegion vsDst{vb, 0, vbBytes};
            SDL_UploadToGPUBuffer(cp, &vsSrc, &vsDst, true);
            SDL_GPUTransferBufferLocation isSrc{transfer, vbBytes};
            SDL_GPUBufferRegion isDst{ib, 0, ibBytes};
            SDL_UploadToGPUBuffer(cp, &isSrc, &isDst, true);
            if (!whiteUploaded) {
                SDL_GPUTextureTransferInfo ws{transfer, vbBytes + ibBytes, 1, 1};
                SDL_GPUTextureRegion wd{whiteTex, 0, 0, 0, 0, 0, 1, 1, 1};
                SDL_UploadToGPUTexture(cp, &ws, &wd, false);
                whiteUploaded = true;
            }
            SDL_EndGPUCopyPass(cp);
        }

        SDL_GPUColorTargetInfo ct{};
        ct.texture = target;
        ct.load_op = SDL_GPU_LOADOP_LOAD;
        ct.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
        if (!pass) return;
        const SDL_GPUViewport vp{0.0f, 0.0f, vpW, vpH, 0.0f, 1.0f};
        SDL_SetGPUViewport(pass, &vp);
        SDL_BindGPUGraphicsPipeline(pass, pipeline);
        const float identity[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
        SDL_PushGPUVertexUniformData(cmd, 0, identity, sizeof(identity));
        SDL_GPUBufferBinding vbb{vb, 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vbb, 1);
        SDL_GPUBufferBinding ibb{ib, 0};
        SDL_BindGPUIndexBuffer(pass, &ibb, SDL_GPU_INDEXELEMENTSIZE_16BIT);

        if (maskFirstIdx != UINT32_MAX) {
            SDL_GPUTextureSamplerBinding tsb{maskTex, sampler};
            SDL_BindGPUFragmentSamplers(pass, 0, &tsb, 1);
            SDL_DrawGPUIndexedPrimitives(pass, 6, 1, maskFirstIdx, 0, 0);
        }
        if (geomIdxCount > 0) {
            SDL_GPUTextureSamplerBinding tsb{whiteTex, sampler};
            SDL_BindGPUFragmentSamplers(pass, 0, &tsb, 1);
            SDL_DrawGPUIndexedPrimitives(pass, geomIdxCount, 1, 0, 0, 0);
        }
        for (const auto& rl : resolvedLabels) {
            SDL_GPUTextureSamplerBinding tsb{rl.tex, sampler};
            SDL_BindGPUFragmentSamplers(pass, 0, &tsb, 1);
            SDL_DrawGPUIndexedPrimitives(pass, 6, 1, rl.firstIdx, 0, 0);
        }
        SDL_EndGPURenderPass(pass);
    }
};

struct GpuRuntimeState {
    GpuContext gpu;
    PostProcessGpu postProcess;
    SpineRendererGpu spineRenderer;
    VfxLayersGpu vfxLayers;
    ClickFxGpu clickFx;
    SubtitleRendererGpu subtitleRenderer;
    DevOverlayGpu devOverlay;
    AudioEngine audio;
    TouchPhysics touchPhysics;
    SpineCharacter character;
    CharacterConfig charCfg;

    uint32_t width = 1280;
    uint32_t height = 720;
    struct StageRect {
        uint32_t x = 0;
        uint32_t y = 0;
        uint32_t w = 1280;
        uint32_t h = 720;
    };
    StageRect stageRect{0, 0, 1280, 720};
    bool loaded = false;
    bool enablePostProcess = false;
    bool paused = false;
    bool muted = false;
    bool showFps = false;
    bool skipIntro = false;
    int targetFps = 60;
    std::string defaultSubtitleDisplayMode;
    std::string subtitleDisplayMode = "memorial"; // "bubble" or "memorial"
    std::string bubbleTailMode = "auto";
    float bubbleOffsetX = 0.0f;
    float bubbleOffsetY = 0.0f;
    float bubblePreviewRemainingSec = 0.0f;
    float bubblePreviewFade = 0.0f;
    std::string lastBubbleText;
    bool diag = false;
    int diagFrame = 0;
    std::filesystem::path currentCharDir;
    float devDofFocus = 0.0f;
    bool needsRedraw = false;
    SDL_Window* sdlWindow = nullptr;
    uint64_t embeddedHwnd = 0;
    bool showBonesOverlay = false;
    std::string selectedBone;
    std::string hoveredBone;
    std::string hoveredSlot;

    // Interactive Hitbox Editor state
    bool showHitboxOverlay = false;
    bool hitboxEditMode = false;
    std::string selectedHitbox;
    uint32_t hitboxRev = 0;
    struct HitboxDragState {
        bool active = false;
        std::string key;
        int mode = 0; // 0=move, 1=rotate, 2..9=resize handles (TL,TC,TR,MR,BR,BC,BL,ML)
        float startStageX = 0.0f;
        float startStageY = 0.0f;
        float centerStageX = 0.0f;
        float centerStageY = 0.0f;
        float origOffX = 0.0f;
        float origOffY = 0.0f;
        float origHalfW = 0.06f;
        float origHalfH = 0.05f;
        float origAngle = 0.0f;
    } hitboxDrag;

    // VFX Mask Brush & Live Editing state
    std::string vfxEditMode; // "" | "bokeh" | "glitter"
    int vfxEditPhase = 0;    // 0=before, 1=during, 2=after
    bool vfxMaskVisible = false;
    bool vfxBrushActive = false;
    bool vfxBrushErase = false;
    float vfxBrushRadius = 6.0f;
    bool vfxManualMode = false;
    int vfxManualLayer = 0;
    bool vfxShowClearance = false;
    float vfxCursorStageX = -1.0f;
    float vfxCursorStageY = -1.0f;
    bool vfxMaskDirty = true;
    bool vfxMaskUploadedIsBokeh = true;
    int vfxMaskUploadedPhase = -1;
    bool vfxPainting = false;
    bool vfxPaintErase = false;
    uint32_t vfxRev = 0;

    // Wallpaper Engine-style 1:1 Preview Capture (Photo + 30 FPS Animated GIF < 1 MB)
    bool previewCropActive = false;
    float previewCropCx = 0.5f;
    float previewCropCy = 0.45f;
    float previewCropSize = 0.72f;
    struct PreviewCropDrag {
        bool active = false;
        int mode = 0; // 0=move, 1=TL, 2=TR, 3=BR, 4=BL
        float startPx = 0.0f;
        float startPy = 0.0f;
        float startCx = 0.5f;
        float startCy = 0.45f;
        float startSize = 0.72f;
    } previewCropDrag;

    SDL_GPUTexture* previewCaptureTex = nullptr;
    uint32_t previewCaptureTexW = 0;
    uint32_t previewCaptureTexH = 0;
    SDL_GPUTransferBuffer* previewReadbackBuf = nullptr;
    uint32_t previewReadbackBufBytes = 0;

    enum class PreviewCapState { Idle, Recording, Encoding, Ready, Error };
    PreviewCapState previewCapState = PreviewCapState::Idle;
    bool previewCapAnimated = false;
    int previewCapTargetFps = 30;
    float previewCapDurationSec = 2.5f;
    int previewCapTargetFrames = 1;
    int previewCapCapturedFrames = 0;
    double previewCapAccumSec = 0.0;
    std::vector<ba::preview::RgbaFrame> previewCapFrames;

    std::mutex previewMtx;
    std::thread previewEncodeThread;
    std::atomic<bool> previewEncodeRunning{false};
    std::atomic<bool> previewEncodeDone{false};
    bool previewEncodeOk = false;
    std::string previewEncodeErr;
    std::string previewMime;
    std::string previewExt;
    std::vector<uint8_t> previewEncodedBytes;
    std::string previewDataUrl;

    void computePreviewCropStageRect(int& outX, int& outY, int& outS) {
        const int sw = std::max(1, static_cast<int>(stageRect.w));
        const int sh = std::max(1, static_cast<int>(stageRect.h));
        const int minDim = std::max(1, std::min(sw, sh));
        previewCropSize = std::clamp(previewCropSize, 0.15f, 1.0f);
        int s = std::clamp(static_cast<int>(std::lround(previewCropSize * static_cast<float>(minDim))), 16, minDim);
        const float halfS = static_cast<float>(s) * 0.5f;
        float cxPx = previewCropCx * static_cast<float>(sw);
        float cyPx = previewCropCy * static_cast<float>(sh);
        cxPx = std::clamp(cxPx, halfS, static_cast<float>(sw) - halfS);
        cyPx = std::clamp(cyPx, halfS, static_cast<float>(sh) - halfS);
        previewCropCx = cxPx / static_cast<float>(sw);
        previewCropCy = cyPx / static_cast<float>(sh);
        outX = std::clamp(static_cast<int>(std::lround(cxPx - halfS)), 0, std::max(0, sw - s));
        outY = std::clamp(static_cast<int>(std::lround(cyPx - halfS)), 0, std::max(0, sh - s));
        outS = s;
    }

    void handlePreviewCropWheel(float wheelY) {
        if (std::abs(wheelY) < 0.001f) return;
        const float step = (wheelY > 0.0f) ? 0.04f : -0.04f;
        previewCropSize = std::clamp(previewCropSize + step, 0.15f, 1.0f);
        int rx = 0, ry = 0, rs = 0;
        computePreviewCropStageRect(rx, ry, rs);
        needsRedraw = true;
    }

    bool handlePreviewCropPointerDown(float px, float py) {
        if (!previewCropActive) return false;
        if (previewCapState == PreviewCapState::Recording || previewCapState == PreviewCapState::Encoding) return true;
        int rx = 0, ry = 0, rs = 0;
        computePreviewCropStageRect(rx, ry, rs);
        const float x0 = static_cast<float>(stageRect.x + rx);
        const float y0 = static_cast<float>(stageRect.y + ry);
        const float x1 = x0 + static_cast<float>(rs);
        const float y1 = y0 + static_cast<float>(rs);
        constexpr float kHandleR = 16.0f;
        auto nearPt = [&](float tx, float ty) {
            return std::abs(px - tx) <= kHandleR && std::abs(py - ty) <= kHandleR;
        };
        int hitMode = -1;
        if (nearPt(x0, y0)) hitMode = 1;
        else if (nearPt(x1, y0)) hitMode = 2;
        else if (nearPt(x1, y1)) hitMode = 3;
        else if (nearPt(x0, y1)) hitMode = 4;
        else if (px >= x0 && px <= x1 && py >= y0 && py <= y1) hitMode = 0;

        if (hitMode >= 0) {
            previewCropDrag.active = true;
            previewCropDrag.mode = hitMode;
            previewCropDrag.startPx = px;
            previewCropDrag.startPy = py;
            previewCropDrag.startCx = previewCropCx;
            previewCropDrag.startCy = previewCropCy;
            previewCropDrag.startSize = previewCropSize;
            needsRedraw = true;
        }
        return true;
    }

    bool handlePreviewCropPointerMove(float px, float py) {
        if (!previewCropDrag.active) return false;
        const float sw = static_cast<float>(std::max(1u, stageRect.w));
        const float sh = static_cast<float>(std::max(1u, stageRect.h));
        const float minDim = std::max(1.0f, std::min(sw, sh));
        const float dx = px - previewCropDrag.startPx;
        const float dy = py - previewCropDrag.startPy;
        if (previewCropDrag.mode == 0) {
            previewCropCx = previewCropDrag.startCx + dx / sw;
            previewCropCy = previewCropDrag.startCy + dy / sh;
        } else {
            const float sxSign = (previewCropDrag.mode == 1 || previewCropDrag.mode == 4) ? -1.0f : 1.0f;
            const float sySign = (previewCropDrag.mode == 1 || previewCropDrag.mode == 2) ? -1.0f : 1.0f;
            const float deltaPx = (dx * sxSign + dy * sySign);
            previewCropSize = std::clamp(previewCropDrag.startSize + deltaPx / minDim, 0.15f, 1.0f);
        }
        int rx = 0, ry = 0, rs = 0;
        computePreviewCropStageRect(rx, ry, rs);
        needsRedraw = true;
        return true;
    }

    bool handlePreviewCropPointerUp() {
        if (!previewCropDrag.active) return false;
        previewCropDrag.active = false;
        needsRedraw = true;
        return true;
    }

    void joinPreviewEncodeThread() {
        if (previewEncodeThread.joinable()) {
            previewEncodeThread.join();
        }
        previewEncodeRunning.store(false);
    }

    void releasePreviewGpuResources() {
        if (previewReadbackBuf && gpu.device()) {
            SDL_ReleaseGPUTransferBuffer(gpu.device(), previewReadbackBuf);
        }
        previewReadbackBuf = nullptr;
        previewReadbackBufBytes = 0;
        if (previewCaptureTex && gpu.device()) {
            SDL_ReleaseGPUTexture(gpu.device(), previewCaptureTex);
        }
        previewCaptureTex = nullptr;
        previewCaptureTexW = 0;
        previewCaptureTexH = 0;
    }

    bool ensurePreviewCaptureResources(uint32_t texW, uint32_t texH, uint32_t needBytes) {
        if (!gpu.device() || texW == 0 || texH == 0) return false;
        if (!previewCaptureTex || previewCaptureTexW != texW || previewCaptureTexH != texH) {
            if (previewCaptureTex) {
                SDL_ReleaseGPUTexture(gpu.device(), previewCaptureTex);
                previewCaptureTex = nullptr;
            }
            SDL_GPUTextureCreateInfo ti{};
            ti.type = SDL_GPU_TEXTURETYPE_2D;
            ti.format = gpu.swapchainFormat();
            ti.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
            ti.width = texW;
            ti.height = texH;
            ti.layer_count_or_depth = 1;
            ti.num_levels = 1;
            ti.sample_count = SDL_GPU_SAMPLECOUNT_1;
            previewCaptureTex = SDL_CreateGPUTexture(gpu.device(), &ti);
            if (!previewCaptureTex) return false;
            previewCaptureTexW = texW;
            previewCaptureTexH = texH;
        }
        if (!previewReadbackBuf || previewReadbackBufBytes < needBytes) {
            if (previewReadbackBuf) {
                SDL_ReleaseGPUTransferBuffer(gpu.device(), previewReadbackBuf);
                previewReadbackBuf = nullptr;
            }
            SDL_GPUTransferBufferCreateInfo bi{};
            bi.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
            bi.size = needBytes;
            previewReadbackBuf = SDL_CreateGPUTransferBuffer(gpu.device(), &bi);
            if (!previewReadbackBuf) return false;
            previewReadbackBufBytes = needBytes;
        }
        return true;
    }

    void discardPreviewCapture() {
        joinPreviewEncodeThread();
        std::lock_guard<std::mutex> lk(previewMtx);
        previewCapState = PreviewCapState::Idle;
        previewCapFrames.clear();
        previewCapCapturedFrames = 0;
        previewCapTargetFrames = 1;
        previewCapAccumSec = 0.0;
        previewEncodeDone.store(false);
        previewEncodeOk = false;
        previewEncodeErr.clear();
        previewMime.clear();
        previewExt.clear();
        previewEncodedBytes.clear();
        previewDataUrl.clear();
        needsRedraw = true;
    }

    void startPreviewEncodeAsync() {
        joinPreviewEncodeThread();
        std::vector<ba::preview::RgbaFrame> frames = std::move(previewCapFrames);
        previewCapFrames.clear();
        const bool isAnim = previewCapAnimated;
        const int fps = previewCapTargetFps;
        previewCapState = PreviewCapState::Encoding;
        previewEncodeDone.store(false);
        previewEncodeRunning.store(true);
        previewEncodeThread = std::thread([this, frames = std::move(frames), isAnim, fps]() mutable {
            constexpr size_t kMaxBytes = 980u * 1024u;
            std::vector<uint8_t> encoded;
            std::string err;
            bool ok = false;
            if (frames.empty()) {
                err = "no captured frames";
            } else if (!isAnim) {
                ok = ba::preview::encodeJpegUnderBudget(frames[0], kMaxBytes, encoded, err);
            } else {
                ok = ba::preview::encodeGifUnderBudget(frames, fps, kMaxBytes, encoded, err);
            }
            std::string mime = isAnim ? "image/gif" : "image/jpeg";
            std::string ext = isAnim ? ".gif" : ".jpg";
            std::string dataUrl;
            if (ok && !encoded.empty()) {
                dataUrl = "data:" + mime + ";base64," + ba::preview::base64Encode(encoded);
            }
            {
                std::lock_guard<std::mutex> lk(previewMtx);
                previewEncodeOk = ok;
                previewEncodeErr = std::move(err);
                previewMime = std::move(mime);
                previewExt = std::move(ext);
                previewEncodedBytes = std::move(encoded);
                previewDataUrl = std::move(dataUrl);
                previewCapState = ok ? PreviewCapState::Ready : PreviewCapState::Error;
            }
            previewEncodeRunning.store(false);
            previewEncodeDone.store(true);
        });
    }

    bool savePreviewCaptureToCharDir(std::string& outSavedName, std::string& outErr) {
        if (currentCharDir.empty()) {
            outErr = "no active character";
            return false;
        }
        std::vector<uint8_t> bytes;
        std::string ext;
        {
            std::lock_guard<std::mutex> lk(previewMtx);
            if (previewCapState != PreviewCapState::Ready || previewEncodedBytes.empty()) {
                outErr = "no captured preview ready to save";
                return false;
            }
            bytes = previewEncodedBytes;
            ext = previewExt;
        }
        const std::string fileName = "preview" + ext;
        const std::filesystem::path dstPath = currentCharDir / fileName;
        const std::filesystem::path tmpPath = currentCharDir / (fileName + ".tmp");
        {
            std::ofstream ofs(tmpPath, std::ios::binary | std::ios::trunc);
            if (!ofs) {
                outErr = "failed to open temp preview file for writing";
                return false;
            }
            ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            ofs.flush();
            if (!ofs.good()) {
                outErr = "failed to write preview bytes";
                return false;
            }
        }
        std::error_code ec;
        std::filesystem::rename(tmpPath, dstPath, ec);
        if (ec) {
            std::filesystem::remove(dstPath, ec);
            ec.clear();
            std::filesystem::rename(tmpPath, dstPath, ec);
            if (ec) {
                std::filesystem::remove(tmpPath, ec);
                outErr = "failed to replace preview file";
                return false;
            }
        }
        const std::filesystem::path projPath = currentCharDir / "project.json";
        nlohmann::json proj = nlohmann::json::object();
        readJsonFileLocal(projPath, proj);
        if (!proj.is_object()) proj = nlohmann::json::object();
        proj["preview"] = fileName;
        if (!writeJsonAtomicLocal(projPath, proj, outErr)) {
            return false;
        }
        outSavedName = fileName;
        return true;
    }

    GpuRunnerOptions opt;

    struct ProjectedHitbox {
        std::string key;
        std::string boneName;
        float cx = 0.0f;
        float cy = 0.0f;
        float hw = 0.0f;
        float hh = 0.0f;
        float angle = 0.0f;
        bool validOnCfg = false;
    };

    std::vector<ProjectedHitbox> collectHitboxes() const {
        std::vector<ProjectedHitbox> items;
        if (!loaded) return items;
        const CharacterConfig& cfg = character.config();
        const auto& boneMap = character.touchBoneMap();
        const float vpW = std::max(1.0f, character.viewportWidth());
        const float vpH = std::max(1.0f, character.viewportHeight());
        for (const char* k : kHitboxKeys) {
            const HitboxBounds* hb = hitboxPtrForKey(cfg, k);
            if (!hb) continue;
            auto bit = boneMap.find(k);
            const bool hasBone = (bit != boneMap.end() && bit->second.bone != nullptr);
            if (!hasBone && !hb->valid) continue;
            const HitboxBounds eff = hb->valid ? *hb : (std::string(k) == "look" ? HitboxBounds{} : defaultBoundsForKey(k));
            if (!eff.valid) continue;
            const float baseX = hasBone ? bit->second.screenX : (vpW * 0.5f);
            const float baseY = hasBone ? bit->second.screenY : (vpH * 0.5f);
            const char* rawBone = hasBone ? bit->second.bone->getData().getName().buffer() : nullptr;
            items.push_back({
                k,
                rawBone ? std::string(rawBone) : std::string("stage"),
                baseX + eff.offsetX * vpW,
                baseY + eff.offsetY * vpH,
                eff.halfW * vpW,
                eff.halfH * vpH,
                eff.angle,
                hb->valid
            });
        }
        return items;
    }

    bool handleHitboxPointerDown(float winPx, float winPy) {
        if (!opt.studioViewport || !loaded || !hitboxEditMode) return false;
        const float sx = winPx - static_cast<float>(stageRect.x);
        const float sy = winPy - static_cast<float>(stageRect.y);
        auto items = collectHitboxes();
        std::stable_partition(items.begin(), items.end(), [&](const ProjectedHitbox& it) {
            return it.key == selectedHitbox;
        });
        CharacterConfig& cfg = character.mutableConfig();
        for (const auto& item : items) {
            const float c = std::cos(item.angle);
            const float s = std::sin(item.angle);
            auto toWin = [&](float lx, float ly, float& ox, float& oy) {
                ox = static_cast<float>(stageRect.x) + item.cx + lx * c - ly * s;
                oy = static_cast<float>(stageRect.y) + item.cy + lx * s + ly * c;
            };
            float kx = 0.0f, ky = 0.0f;
            toWin(0.0f, -item.hh - 22.0f, kx, ky);
            const float rd2 = (winPx - kx) * (winPx - kx) + (winPy - ky) * (winPy - ky);
            if (rd2 <= 64.0f) {
                HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                selectedHitbox = item.key;
                hitboxDrag = {true, item.key, 1, sx, sy, item.cx, item.cy,
                              cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
                ++hitboxRev;
                needsRedraw = true;
                return true;
            }
            const float hOff[8][2] = {
                {-item.hw, -item.hh}, {0.0f, -item.hh}, {item.hw, -item.hh},
                {item.hw, 0.0f}, {item.hw, item.hh}, {0.0f, item.hh},
                {-item.hw, item.hh}, {-item.hw, 0.0f}
            };
            for (int h = 0; h < 8; ++h) {
                float hx = 0.0f, hy = 0.0f;
                toWin(hOff[h][0], hOff[h][1], hx, hy);
                if (std::abs(winPx - hx) <= 7.0f && std::abs(winPy - hy) <= 7.0f) {
                    HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                    const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                    selectedHitbox = item.key;
                    hitboxDrag = {true, item.key, 2 + h, sx, sy, item.cx, item.cy,
                                  cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
                    ++hitboxRev;
                    needsRedraw = true;
                    return true;
                }
            }
            const float dx = sx - item.cx;
            const float dy = sy - item.cy;
            const float lx = dx * c + dy * s;
            const float ly = -dx * s + dy * c;
            if (std::abs(lx) <= item.hw && std::abs(ly) <= item.hh) {
                HitboxBounds* hb = hitboxPtrForKey(cfg, item.key);
                const HitboxBounds cur = (hb && hb->valid) ? *hb : defaultBoundsForKey(item.key);
                selectedHitbox = item.key;
                hitboxDrag = {true, item.key, 0, sx, sy, item.cx, item.cy,
                              cur.offsetX, cur.offsetY, cur.halfW, cur.halfH, cur.angle};
                ++hitboxRev;
                needsRedraw = true;
                return true;
            }
        }
        return false;
    }

    bool handleHitboxPointerMove(float winPx, float winPy) {
        if (!hitboxDrag.active || !loaded) return false;
        const float vpW = std::max(1.0f, character.viewportWidth());
        const float vpH = std::max(1.0f, character.viewportHeight());
        const float sx = winPx - static_cast<float>(stageRect.x);
        const float sy = winPy - static_cast<float>(stageRect.y);
        if (HitboxBounds* hb = hitboxPtrForKey(character.mutableConfig(), hitboxDrag.key)) {
            hb->valid = true;
            const float dx = sx - hitboxDrag.startStageX;
            const float dy = sy - hitboxDrag.startStageY;
            if (hitboxDrag.mode == 0) {
                hb->offsetX = hitboxDrag.origOffX + dx / vpW;
                hb->offsetY = hitboxDrag.origOffY + dy / vpH;
            } else if (hitboxDrag.mode == 1) {
                const float ang = std::atan2(sy - hitboxDrag.centerStageY,
                                             sx - hitboxDrag.centerStageX) + kPi * 0.5f;
                hb->angle = wrapAnglePi(ang);
            } else {
                const float c = std::cos(-hitboxDrag.origAngle);
                const float s = std::sin(-hitboxDrag.origAngle);
                const float ldx = dx * c - dy * s;
                const float ldy = dx * s + dy * c;
                const int hm = hitboxDrag.mode;
                const bool hasL = (hm == 2 || hm == 8 || hm == 9);
                const bool hasR = (hm == 4 || hm == 5 || hm == 6);
                const bool hasT = (hm == 2 || hm == 3 || hm == 4);
                const bool hasB = (hm == 6 || hm == 7 || hm == 8);
                float nextHW = hitboxDrag.origHalfW;
                float nextHH = hitboxDrag.origHalfH;
                if (hasR) nextHW += ldx * 0.5f / vpW;
                if (hasL) nextHW -= ldx * 0.5f / vpW;
                if (hasB) nextHH += ldy * 0.5f / vpH;
                if (hasT) nextHH -= ldy * 0.5f / vpH;
                hb->halfW = std::max(12.0f / vpW, nextHW);
                hb->halfH = std::max(12.0f / vpH, nextHH);
            }
            ++hitboxRev;
            needsRedraw = true;
        }
        return true;
    }

    bool handleHitboxPointerUp() {
        if (!hitboxDrag.active) return false;
        hitboxDrag.active = false;
        ++hitboxRev;
        needsRedraw = true;
        return true;
    }

    void stageToVfxMaskNorm(float sx, float sy, float& outNx, float& outNy) const {
        const float stageW = std::max(1.0f, static_cast<float>(stageRect.w));
        const float stageH = std::max(1.0f, static_cast<float>(stageRect.h));
        const float vs = std::clamp(character.devCanvasZoom(), 0.25f, 2.0f);
        const MaskLagOffset lag = character.maskLagOffset();
        const float camScale = std::max(0.05f, lag.scale);
        const float unzoomedX = 0.5f + (sx / stageW - 0.5f) / vs;
        const float unzoomedY = 0.5f + (sy / stageH - 0.5f) / vs;
        outNx = std::clamp(0.5f + (unzoomedX - 0.5f - lag.x) / camScale, 0.0f, 1.0f);
        outNy = std::clamp(0.5f + (unzoomedY - 0.5f - lag.y) / camScale, 0.0f, 1.0f);
    }

    void paintVfxMaskAtStage(float sx, float sy, bool erase) {
        if (vfxEditMode != "bokeh" && vfxEditMode != "glitter") return;
        float nx = 0.5f, ny = 0.5f;
        stageToVfxMaskNorm(sx, sy, nx, ny);
        const bool isBokeh = (vfxEditMode == "bokeh");
        vfxLayers.paintMaskCircle(isBokeh, vfxEditPhase, nx, ny, vfxBrushRadius, erase);
        vfxMaskDirty = true;
        needsRedraw = true;
    }

    nlohmann::json buildHitboxesJson() const {
        const CharacterConfig& cfg = loaded ? character.config() : charCfg;
        nlohmann::json slots = nlohmann::json::object();
        for (const char* k : kHitboxKeys) {
            const HitboxBounds* hb = hitboxPtrForKey(cfg, k);
            const HitboxBounds eff = (hb && hb->valid) ? *hb : defaultBoundsForKey(k);
            const std::string roleKey = (std::string(k) == "pat1") ? "pat" : std::string(k);
            slots[k] = {
                {"valid", hb ? hb->valid : false},
                {"hw", jnum(eff.halfW, 4)},
                {"hh", jnum(eff.halfH, 4)},
                {"ox", jnum(eff.offsetX, 4)},
                {"oy", jnum(eff.offsetY, 4)},
                {"rot", jnum(eff.angle, 4)},
                {"bone", getRoleBone(cfg, roleKey)}
            };
        }
        return {
            {"ok", true},
            {"cmd", "dev.getHitboxes"},
            {"showHitboxOverlay", showHitboxOverlay},
            {"hitboxEditMode", hitboxEditMode},
            {"selectedHitbox", selectedHitbox},
            {"hitboxRev", hitboxRev},
            {"hitboxes", std::move(slots)}
        };
    }

    nlohmann::json buildVfxJson() const {
        const auto bCounts = vfxLayers.bokehMaskValidCounts();
        const auto gCounts = vfxLayers.glitterMaskValidCounts();
        const auto bCol = vfxLayers.bokehColor();
        const auto gCol = vfxLayers.glitterColor();
        nlohmann::json bLayers = nlohmann::json::array();
        for (int l = 0; l < static_cast<int>(VfxLayersCore::kLayerCount); ++l) {
            nlohmann::json arr = nlohmann::json::array();
            for (int p = 0; p < static_cast<int>(VfxLayersCore::kPhaseCount); ++p) {
                const auto& c = vfxLayers.bokehPhaseCfg(l, p);
                arr.push_back({
                    {"enabled", c.enabled},
                    {"count", c.count},
                    {"minRadius", jnum(c.minRadius, 2)},
                    {"maxRadius", jnum(c.maxRadius, 2)},
                    {"minSpacingRatio", jnum(c.minSpacingRatio, 2)},
                    {"opacity", jnum(c.opacity, 2)},
                    {"edgeSoftness", jnum(c.edgeSoftness, 2)},
                    {"randomness", jnum(c.randomness, 2)},
                    {"duration", jnum(c.duration, 2)},
                    {"ringCenter", jnum(c.ringCenter, 2)},
                    {"ringFalloff", jnum(c.ringFalloff, 2)},
                    {"isGradient", c.isGradient},
                    {"sizeScale", jnum(c.sizeScale, 2)},
                    {"opacityScale", jnum(c.opacityScale, 2)}
                });
            }
            bLayers.push_back(std::move(arr));
        }
        nlohmann::json gPhases = nlohmann::json::array();
        for (int p = 0; p < static_cast<int>(VfxLayersCore::kPhaseCount); ++p) {
            const auto& c = vfxLayers.glitterPhaseCfg(p);
            gPhases.push_back({
                {"enabled", c.enabled},
                {"count", c.count},
                {"minSize", jnum(c.minSize, 2)},
                {"maxSize", jnum(c.maxSize, 2)},
                {"opacity", jnum(c.opacity, 2)},
                {"speed", jnum(c.speed, 4)},
                {"twinkleSpeed", jnum(c.twinkleSpeed, 2)}
            });
        }
        return {
            {"ok", true},
            {"cmd", "dev.getVfx"},
            {"edit", {
                {"mode", vfxEditMode},
                {"phase", vfxEditPhase},
                {"maskVisible", vfxMaskVisible},
                {"brushActive", vfxBrushActive},
                {"brushErase", vfxBrushErase},
                {"brushRadius", jnum(vfxBrushRadius, 1)},
                {"manualMode", vfxManualMode},
                {"manualLayer", vfxManualLayer},
                {"showClearance", vfxShowClearance}
            }},
            {"bokeh", {
                {"enabled", vfxLayers.enableBokeh},
                {"cfgEnabled", vfxLayers.hasBokeh()},
                {"opacity", jnum(vfxLayers.userBokehOpacity, 3)},
                {"phaseLock", vfxLayers.bokehPhaseLock},
                {"freeze", vfxLayers.bokehFreeze},
                {"seed", vfxLayers.bokehSeed()},
                {"crossLayerMinDist", jnum(vfxLayers.bokehCrossLayerMinDist(), 2)},
                {"ringCenter", jnum(vfxLayers.bokehRingCenter(), 2)},
                {"ringFalloff", jnum(vfxLayers.bokehRingFalloff(), 2)},
                {"color", {jnum(bCol[0], 3), jnum(bCol[1], 3), jnum(bCol[2], 3)}},
                {"maskValidCounts", {bCounts[0], bCounts[1], bCounts[2]}},
                {"manualCounts", {
                    vfxLayers.bokehManualCountForPhase(0),
                    vfxLayers.bokehManualCountForPhase(1),
                    vfxLayers.bokehManualCountForPhase(2)
                }},
                {"manualTotal", vfxLayers.bokehManualCount()},
                {"layers", std::move(bLayers)}
            }},
            {"glitter", {
                {"enabled", vfxLayers.enableGlitter},
                {"cfgEnabled", vfxLayers.hasGlitter()},
                {"opacity", jnum(vfxLayers.userGlitterOpacity, 3)},
                {"phaseLock", vfxLayers.glitterPhaseLock},
                {"freeze", vfxLayers.glitterFreeze},
                {"seed", vfxLayers.glitterSeed()},
                {"color", {jnum(gCol[0], 3), jnum(gCol[1], 3), jnum(gCol[2], 3)}},
                {"maskValidCounts", {gCounts[0], gCounts[1], gCounts[2]}},
                {"phases", std::move(gPhases)}
            }}
        };
    }

    static bool wildcardMatchIcase(const std::string& pat, const std::string& str) {
        size_t p = 0, s = 0, star = std::string::npos, match = 0;
        while (s < str.size()) {
            if (p < pat.size() && pat[p] == '*') {
                star = p++;
                match = s;
            } else if (p < pat.size() &&
                       std::tolower(static_cast<unsigned char>(pat[p])) ==
                       std::tolower(static_cast<unsigned char>(str[s]))) {
                ++p; ++s;
            } else if (star != std::string::npos) {
                p = star + 1;
                s = ++match;
            } else {
                return false;
            }
        }
        while (p < pat.size() && pat[p] == '*') ++p;
        return p == pat.size();
    }

    static std::string getRoleBone(const CharacterConfig& cfg, const std::string& role) {
        auto fromBinding = [&](const char* key, const std::string& direct) -> std::string {
            if (!direct.empty()) return direct;
            auto it = cfg.boneBindings.find(key);
            return (it != cfg.boneBindings.end()) ? it->second.hitbox : std::string{};
        };
        if (role == "look") return fromBinding("look", cfg.lookBone);
        if (role == "pat") return fromBinding("pat1", cfg.pat1Bone);
        if (role == "pat2") return fromBinding("pat2", cfg.pat2Bone);
        if (role == "talk") return fromBinding("talk", cfg.talkBone);
        if (role == "talk2") return fromBinding("talk2", cfg.talk2Bone);
        if (role == "cheek") return fromBinding("cheek", cfg.cheekBone);
        return {};
    }

    static std::string roleForBone(const CharacterConfig& cfg, const std::string& boneName) {
        if (boneName.empty()) return {};
        for (const char* r : {"look", "pat", "pat2", "talk", "talk2", "cheek"}) {
            if (getRoleBone(cfg, r) == boneName) return r;
        }
        return {};
    }

    nlohmann::json buildBoneRolesJson() const {
        const CharacterConfig& cfg = loaded ? character.config() : charCfg;
        return {
            {"look", getRoleBone(cfg, "look")},
            {"pat", getRoleBone(cfg, "pat")},
            {"pat2", getRoleBone(cfg, "pat2")},
            {"talk", getRoleBone(cfg, "talk")},
            {"talk2", getRoleBone(cfg, "talk2")},
            {"cheek", getRoleBone(cfg, "cheek")}
        };
    }

    static void assignBoneRoleInConfig(CharacterConfig& cfg, const std::string& bone, const std::string& rawRole) {
        const std::string role = (rawRole == "none") ? "" : rawRole;
        auto clearIf = [&](std::string& field, const char* bindKey) {
            if (field == bone) field.clear();
            auto it = cfg.boneBindings.find(bindKey);
            if (it != cfg.boneBindings.end() && it->second.hitbox == bone) {
                cfg.boneBindings.erase(it);
            }
        };
        if (!bone.empty()) {
            clearIf(cfg.lookBone, "look");
            clearIf(cfg.pat1Bone, "pat1");
            clearIf(cfg.pat2Bone, "pat2");
            clearIf(cfg.talkBone, "talk");
            clearIf(cfg.talk2Bone, "talk2");
            clearIf(cfg.cheekBone, "cheek");
        }
        auto setTarget = [&](std::string& field, const char* bindKey) {
            field = bone;
            if (bone.empty()) {
                cfg.boneBindings.erase(bindKey);
            } else {
                cfg.boneBindings[bindKey] = {bone, bone};
                if (std::find(cfg.boneOrder.begin(), cfg.boneOrder.end(), bindKey) == cfg.boneOrder.end()) {
                    cfg.boneOrder.emplace_back(bindKey);
                }
            }
        };
        if (role == "look") setTarget(cfg.lookBone, "look");
        else if (role == "pat") setTarget(cfg.pat1Bone, "pat1");
        else if (role == "pat2") setTarget(cfg.pat2Bone, "pat2");
        else if (role == "talk") setTarget(cfg.talkBone, "talk");
        else if (role == "talk2") setTarget(cfg.talk2Bone, "talk2");
        else if (role == "cheek") setTarget(cfg.cheekBone, "cheek");
    }

    StageRect computeStageRect(uint32_t winW, uint32_t winH) const {
        winW = std::max(1u, winW);
        winH = std::max(1u, winH);
        if (!opt.studioViewport) return {0u, 0u, winW, winH};
        constexpr double kTargetAspect = 16.0 / 9.0;
        const double winAspect = static_cast<double>(winW) / static_cast<double>(winH);
        uint32_t sw = winW;
        uint32_t sh = winH;
        if (winAspect > kTargetAspect) {
            sw = std::max(1u, static_cast<uint32_t>(std::lround(static_cast<double>(winH) * kTargetAspect)));
            sw = std::min(sw, winW);
        } else {
            sh = std::max(1u, static_cast<uint32_t>(std::lround(static_cast<double>(winW) / kTargetAspect)));
            sh = std::min(sh, winH);
        }
        return {(winW - sw) / 2u, (winH - sh) / 2u, sw, sh};
    }

    void stageWorldToScreen(float wx, float wy, float& outX, float& outY) const {
        character.worldToScreen(wx, wy, outX, outY);
        outX += static_cast<float>(stageRect.x);
        outY += static_cast<float>(stageRect.y);
    }

    static float distToSegmentSq(float px, float py, float x0, float y0, float x1, float y1) {
        const float dx = x1 - x0;
        const float dy = y1 - y0;
        const float lenSq = dx * dx + dy * dy;
        if (lenSq <= 1e-6f) {
            return (px - x0) * (px - x0) + (py - y0) * (py - y0);
        }
        const float t = std::clamp(((px - x0) * dx + (py - y0) * dy) / lenSq, 0.0f, 1.0f);
        const float cx = x0 + t * dx;
        const float cy = y0 + t * dy;
        return (px - cx) * (px - cx) + (py - cy) * (py - cy);
    }

    std::string findNearestBoneAt(float px, float py, float maxRadiusPx = 14.0f) const {
        if (!loaded || !character.skeleton()) return {};
        float bestD2 = maxRadiusPx * maxRadiusPx;
        std::string bestBone;
        auto& bones = character.skeleton()->getBones();
        for (size_t i = 0; i < bones.size(); ++i) {
            spine::Bone* b = bones[i];
            if (!b) continue;
            float x0 = 0.0f, y0 = 0.0f;
            stageWorldToScreen(b->getWorldX(), b->getWorldY(), x0, y0);
            const float boneLen = b->getData().getLength();
            float d2 = 0.0f;
            if (boneLen > 0.001f) {
                float x1 = 0.0f, y1 = 0.0f;
                stageWorldToScreen(b->getWorldX() + boneLen * b->getA(),
                                   b->getWorldY() + boneLen * b->getC(), x1, y1);
                d2 = distToSegmentSq(px, py, x0, y0, x1, y1);
            } else {
                const float dx = x0 - px;
                const float dy = y0 - py;
                d2 = dx * dx + dy * dy;
            }
            if (d2 <= bestD2) {
                bestD2 = d2;
                bestBone = b->getData().getName().buffer();
            }
        }
        return bestBone;
    }

    bool initRenderers(SDL_Window* window, uint32_t w, uint32_t h, const GpuRunnerOptions& options,
                       const char* preferredDriver = nullptr) {
        opt = options;
        diag = (SDL_getenv("BA_DIAG_WALLPAPER") != nullptr);
        width = std::max(1u, w);
        height = std::max(1u, h);
        stageRect = computeStageRect(width, height);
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
        if (!postProcess.init(gpu.device(), gpu.swapchainFormat(), stageRect.w, stageRect.h)) {
            std::fprintf(stderr, "[GpuRunner] PostProcessGpu::init failed\n");
            return false;
        }
        if (!spineRenderer.init(gpu.device(), postProcess.sceneFormat(), postProcess.msaaSampleCountEnum(), gpu.swapchainFormat())) {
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
        if (options.studioViewport) {
            devOverlay.init(gpu.device(), gpu.swapchainFormat());
        }
        if (!options.smokeTest) {
            audio.init();
            audio.setMuted(muted);
        }
        return true;
    }

    void shutdownAll() {
        joinPreviewEncodeThread();
        if (gpu.device()) {
            SDL_WaitForGPUIdle(gpu.device());
        }
        releasePreviewGpuResources();
        // Unload Spine atlases BEFORE destroying SDL_GPUDevice so GpuTextureLoader::unload runs cleanly
        character.unload();
        touchPhysics.reset();
        devOverlay.shutdown();
        subtitleRenderer.shutdown();
        clickFx.shutdown();
        vfxLayers.shutdown();
        spineRenderer.shutdown();
        postProcess.shutdown();
        audio.shutdown();
        gpu.shutdown();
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

        if (const auto* v = unwrapFirst({"ba_click_fx", "enable_click_fx", "click_fx"})) {
            if (tryReadPropBool(*v, bVal)) clickFx.setEnabled(!opt.disableClickFx && bVal);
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

    static std::string pathToUtf8(const std::filesystem::path& p) {
        const auto u8 = p.u8string();
        return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
    }

    nlohmann::json buildPostProcessJson() const {
        const PostProcessParams& pp = loaded ? character.config().postProcess : charCfg.postProcess;
        return {
            {"enabled", enablePostProcess},
            {"chromaticAberration", pp.toggleCA},
            {"colorAdjustments", pp.toggleColorAdj},
            {"depthOfField", pp.toggleDOF},
            {"liftGammaGain", pp.toggleLGG},
            {"paniniProjection", pp.togglePanini},
            {"linearColorSpace", pp.toggleLinear},
            {"hdrBuffer", pp.toggleHdr},
            {"hdrActive", postProcess.isHdr()},
            {"exposure", pp.postExposure},
            {"contrast", pp.contrast},
            {"saturation", pp.saturation},
            {"colorFilter", {pp.colorFilter[0], pp.colorFilter[1], pp.colorFilter[2]}},
            {"caIntensity", pp.caIntensity},
            {"dofFocus", devDofFocus},
            {"dofRadius", pp.dofRadius},
            {"paniniDist", pp.paniniDistance},
            {"paniniCrop", pp.paniniCrop},
            {"lift", {pp.lift[0], pp.lift[1], pp.lift[2], pp.lift[3]}},
            {"gamma", {pp.gamma[0], pp.gamma[1], pp.gamma[2], pp.gamma[3]}},
            {"gain", {pp.gain[0], pp.gain[1], pp.gain[2], pp.gain[3]}}
        };
    }

    void applyPostProcessJson(const nlohmann::json& j) {
        if (!j.is_object()) return;
        PostProcessParams& pp = loaded ? character.mutableConfig().postProcess : charCfg.postProcess;
        bool bVal = false;
        float fVal = 0.0f;
        if (j.contains("enabled") && tryReadPropBool(j["enabled"], bVal)) {
            enablePostProcess = bVal;
        }
        if (j.contains("chromaticAberration") && tryReadPropBool(j["chromaticAberration"], bVal)) pp.toggleCA = bVal;
        if (j.contains("colorAdjustments") && tryReadPropBool(j["colorAdjustments"], bVal)) pp.toggleColorAdj = bVal;
        if (j.contains("depthOfField") && tryReadPropBool(j["depthOfField"], bVal)) pp.toggleDOF = bVal;
        if (j.contains("liftGammaGain") && tryReadPropBool(j["liftGammaGain"], bVal)) pp.toggleLGG = bVal;
        if (j.contains("paniniProjection") && tryReadPropBool(j["paniniProjection"], bVal)) pp.togglePanini = bVal;
        if (j.contains("linearColorSpace") && tryReadPropBool(j["linearColorSpace"], bVal)) pp.toggleLinear = bVal;
        if (j.contains("hdrBuffer") && tryReadPropBool(j["hdrBuffer"], bVal)) pp.toggleHdr = bVal;
        if (j.contains("colorFilter") && j["colorFilter"].is_array() && j["colorFilter"].size() >= 3) {
            for (size_t i = 0; i < 3; ++i) {
                if (tryReadPropFloat(j["colorFilter"][i], fVal)) pp.colorFilter[i] = std::clamp(fVal, 0.0f, 4.0f);
            }
            pp.colorFilterEdited = (std::fabs(pp.colorFilter[0] - 1.0f) > 1e-4f ||
                                    std::fabs(pp.colorFilter[1] - 1.0f) > 1e-4f ||
                                    std::fabs(pp.colorFilter[2] - 1.0f) > 1e-4f);
        }
        if (j.contains("exposure") && tryReadPropFloat(j["exposure"], fVal)) {
            pp.postExposure = std::clamp(fVal, -5.0f, 5.0f);
        }
        if (j.contains("contrast") && tryReadPropFloat(j["contrast"], fVal)) {
            pp.contrast = std::clamp(fVal, -100.0f, 100.0f);
        }
        if (j.contains("saturation") && tryReadPropFloat(j["saturation"], fVal)) {
            pp.saturation = std::clamp(fVal, -100.0f, 100.0f);
        }
        if (j.contains("caIntensity") && tryReadPropFloat(j["caIntensity"], fVal)) {
            pp.caIntensity = std::clamp(fVal, 0.0f, 1.0f);
        }
        if (j.contains("dofFocus") && tryReadPropFloat(j["dofFocus"], fVal)) {
            devDofFocus = std::clamp(fVal, 0.0f, 100.0f);
        }
        if (j.contains("dofRadius") && tryReadPropFloat(j["dofRadius"], fVal)) {
            pp.dofRadius = std::clamp(fVal, 0.0f, 32.0f);
            pp.baseDofRadius = pp.dofRadius;
        }
        if (j.contains("paniniDist") && tryReadPropFloat(j["paniniDist"], fVal)) {
            pp.paniniDistance = std::clamp(fVal, 0.0f, 1.0f);
        }
        if (j.contains("paniniCrop") && tryReadPropFloat(j["paniniCrop"], fVal)) {
            pp.paniniCrop = std::clamp(fVal, 0.0f, 1.0f);
        }
        auto readVec4 = [&](const char* key, std::array<float, 4>& dst) {
            if (!j.contains(key)) return;
            const auto& v = j[key];
            if (v.is_array()) {
                for (size_t i = 0; i < 4 && i < v.size(); ++i) {
                    if (tryReadPropFloat(v[i], fVal)) dst[i] = fVal;
                }
            } else if (tryReadPropFloat(v, fVal)) {
                dst[3] = fVal;
            }
        };
        readVec4("lift", pp.lift);
        readVec4("gamma", pp.gamma);
        readVec4("gain", pp.gain);

        auto isId4 = [](const std::array<float, 4>& v) {
            return std::fabs(v[0] - 1.0f) < 1e-4f && std::fabs(v[1] - 1.0f) < 1e-4f &&
                   std::fabs(v[2] - 1.0f) < 1e-4f && std::fabs(v[3]) < 1e-4f;
        };
        pp.useColorAdj = (std::fabs(pp.postExposure) > 1e-4f || std::fabs(pp.contrast) > 1e-4f ||
                          std::fabs(pp.saturation) > 1e-4f || pp.colorFilterEdited);
        pp.useCA = (pp.caIntensity > 1e-4f);
        pp.useDOF = (pp.dofRadius > 1e-4f);
        pp.usePanini = (std::fabs(pp.paniniDistance) > 1e-4f);
        pp.useLGG = (!isId4(pp.lift) || !isId4(pp.gamma) || !isId4(pp.gain));
        pp.hasAnyEffect = pp.useColorAdj || pp.useCA || pp.useDOF || pp.usePanini || pp.useLGG;
        charCfg.postProcess = pp;
        postProcess.stopIntro(pp);
        syncScenePipelines();
        needsRedraw = true;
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
            } else if (cmd == "dev.getState") {
                const auto& ps = perf.stats();
                const auto t0 = loaded ? character.getTrackInfo(0) : SpineCharacter::TrackInfo{};
                const auto t1 = loaded ? character.getTrackInfo(1) : SpineCharacter::TrackInfo{};
                nlohmann::json anims = nlohmann::json::array();
                if (loaded && character.studentLayer() && character.studentLayer()->skeletonData) {
                    auto& rawAnims = character.studentLayer()->skeletonData->getAnimations();
                    for (size_t i = 0; i < rawAnims.size(); ++i) {
                        if (auto* a = rawAnims[i]) {
                            anims.push_back({{"name", a->getName().buffer()}, {"duration", a->getDuration()}});
                        }
                    }
                } else if (loaded) {
                    for (const auto& nm : character.animationNames()) {
                        anims.push_back({{"name", nm}, {"duration", 0.0f}});
                    }
                }
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "dev.getState"},
                    {"loaded", loaded},
                    {"charDir", pathToUtf8(currentCharDir)},
                    {"fps", ps.fps},
                    {"frameMs", ps.frameTimeMs},
                    {"width", width},
                    {"height", height},
                    {"paused", getPausedFn()},
                    {"muted", audio.isMuted()},
                    {"ecoMode", loaded ? character.config().postProcess.ecoMode : charCfg.postProcess.ecoMode},
                    {"track0", {{"name", t0.name}, {"time", t0.time}, {"duration", t0.duration}, {"loop", t0.loop}}},
                    {"track1", {{"name", t1.name}, {"time", t1.time}, {"duration", t1.duration}, {"loop", t1.loop}}},
                    {"time", t0.time},
                    {"duration", t0.duration},
                    {"loop", t0.loop},
                    {"hwnd", embeddedHwnd},
                    {"sid", charCfg.sid},
                    {"showBones", showBonesOverlay},
                    {"selectedBone", selectedBone},
                    {"hoveredBone", hoveredBone},
                    {"hoveredSlot", hoveredSlot},
                    {"showHitboxOverlay", showHitboxOverlay},
                    {"hitboxEditMode", hitboxEditMode},
                    {"selectedHitbox", selectedHitbox},
                    {"hitboxRev", hitboxRev},
                    {"vfxRev", vfxRev},
                    {"vfxBrushRadius", jnum(vfxBrushRadius, 1)},
                    {"animations", std::move(anims)},
                    {"postProcess", buildPostProcessJson()}
                });
            } else if (cmd == "dev.setRect") {
                const int rx = cmdMsg.value("x", 0);
                const int ry = cmdMsg.value("y", 0);
                const int rw = std::max(64, cmdMsg.value("w", static_cast<int>(width)));
                const int rh = std::max(64, cmdMsg.value("h", static_cast<int>(height)));
                const bool showWin = cmdMsg.value("show", true);
#ifdef _WIN32
                if (embeddedHwnd != 0) {
                    HWND h = reinterpret_cast<HWND>(static_cast<uintptr_t>(embeddedHwnd));
                    const UINT visFlag = showWin ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;
                    SetWindowPos(h, nullptr, rx, ry, rw, rh, SWP_NOZORDER | SWP_NOACTIVATE | visFlag);
                } else if (sdlWindow) {
                    SDL_SetWindowPosition(sdlWindow, rx, ry);
                    SDL_SetWindowSize(sdlWindow, rw, rh);
                }
#else
                if (sdlWindow) {
                    SDL_SetWindowPosition(sdlWindow, rx, ry);
                    SDL_SetWindowSize(sdlWindow, rw, rh);
                    if (showWin) SDL_ShowWindow(sdlWindow);
                    else SDL_HideWindow(sdlWindow);
                }
#endif
                int pw = rw, ph = rh;
                if (sdlWindow) {
                    SDL_GetWindowSizeInPixels(sdlWindow, &pw, &ph);
                }
                handleResize(static_cast<uint32_t>(std::max(64, pw)), static_cast<uint32_t>(std::max(64, ph)));
                ipc->sendResponse({{"ok", true}, {"cmd", "dev.setRect"}, {"x", rx}, {"y", ry}, {"w", rw}, {"h", rh}});
            } else if (cmd == "dev.getBones") {
                if (!loaded || !character.skeleton()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.getBones"}, {"error", "no character loaded"}});
                } else {
                    const CharacterConfig& cfg = character.config();
                    nlohmann::json bonesJson = nlohmann::json::array();
                    auto& bones = character.skeleton()->getBones();
                    for (size_t i = 0; i < bones.size(); ++i) {
                        spine::Bone* b = bones[i];
                        if (!b) continue;
                        const std::string nm = b->getData().getName().buffer();
                        const std::string parent = b->getParent() ? b->getParent()->getData().getName().buffer() : "";
                        bonesJson.push_back({
                            {"name", nm},
                            {"parent", parent},
                            {"x", b->getWorldX()},
                            {"y", b->getWorldY()},
                            {"length", b->getData().getLength()},
                            {"role", roleForBone(cfg, nm)}
                        });
                    }
                    ipc->sendResponse({
                        {"ok", true},
                        {"cmd", "dev.getBones"},
                        {"bones", std::move(bonesJson)},
                        {"roles", buildBoneRolesJson()},
                        {"selectedBone", selectedBone}
                    });
                }
            } else if (cmd == "dev.setBoneRole") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setBoneRole"}, {"error", "no character loaded"}});
                } else {
                    const std::string bone = cmdMsg.value("bone", "");
                    const std::string role = cmdMsg.value("role", "");
                    assignBoneRoleInConfig(character.mutableConfig(), bone, role);
                    character.rebuildBoneAnchors();
                    touchPhysics.bindCharacter(character);
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.setBoneRole"}, {"roles", buildBoneRolesJson()}});
                }
            } else if (cmd == "dev.autoMapBones") {
                if (!loaded || !character.skeleton()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.autoMapBones"}, {"error", "no character loaded"}});
                } else {
                    const bool overwrite = cmdMsg.value("overwrite", false);
                    std::vector<std::string> boneNames;
                    auto& bones = character.skeleton()->getBones();
                    boneNames.reserve(bones.size());
                    for (size_t i = 0; i < bones.size(); ++i) {
                        if (bones[i]) boneNames.emplace_back(bones[i]->getData().getName().buffer());
                    }
                    CharacterConfig& cfg = character.mutableConfig();
                    auto findMatch = [&](const std::vector<std::regex>& patterns, const std::string& excl) -> std::string {
                        for (const auto& re : patterns) {
                            for (const auto& bn : boneNames) {
                                if (bn != excl && std::regex_search(bn, re)) return bn;
                            }
                        }
                        return {};
                    };
                    auto mapRole = [&](const std::string& role, const std::vector<std::regex>& patterns,
                                       const std::string& excl = "") -> std::string {
                        if (!overwrite && !getRoleBone(cfg, role).empty()) return getRoleBone(cfg, role);
                        const std::string hit = findMatch(patterns, excl);
                        if (!hit.empty()) assignBoneRoleInConfig(cfg, hit, role);
                        return hit;
                    };
                    mapRole("look", {
                        std::regex("^touch_eye_key$", std::regex::icase),
                        std::regex("^touch_eye$", std::regex::icase),
                        std::regex("eye.*target|look", std::regex::icase),
                        std::regex("^head$", std::regex::icase)
                    });
                    const std::string patBone = mapRole("pat", {
                        std::regex("^touch_point_key$", std::regex::icase),
                        std::regex("^touch_point(_?0?1)?$", std::regex::icase),
                        std::regex("pat(_?0?1)?", std::regex::icase),
                        std::regex("^head$", std::regex::icase)
                    });
                    mapRole("pat2", {
                        std::regex("^touch_point_?0?2$", std::regex::icase),
                        std::regex("pat.*2|touch.*2", std::regex::icase)
                    }, patBone);
                    mapRole("talk", {
                        std::regex("^hip$", std::regex::icase),
                        std::regex("^body$", std::regex::icase),
                        std::regex("^torso$", std::regex::icase),
                        std::regex("^chest$", std::regex::icase)
                    });
                    mapRole("cheek", {
                        std::regex("^right_chin$", std::regex::icase),
                        std::regex("^touch_cheek$", std::regex::icase),
                        std::regex("cheek|pinch", std::regex::icase)
                    });
                    character.rebuildBoneAnchors();
                    touchPhysics.bindCharacter(character);
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.autoMapBones"}, {"roles", buildBoneRolesJson()}});
                }
            } else if (cmd == "dev.setOverlay") {
                if (cmdMsg.contains("showBones") && cmdMsg["showBones"].is_boolean()) {
                    showBonesOverlay = cmdMsg["showBones"].get<bool>();
                    needsRedraw = true;
                }
                if (cmdMsg.contains("selectedBone") && cmdMsg["selectedBone"].is_string()) {
                    selectedBone = cmdMsg["selectedBone"].get<std::string>();
                    needsRedraw = true;
                }
                if (cmdMsg.contains("hoveredBone") && cmdMsg["hoveredBone"].is_string()) {
                    hoveredBone = cmdMsg["hoveredBone"].get<std::string>();
                    needsRedraw = true;
                }
                if (cmdMsg.contains("hoveredSlot") && cmdMsg["hoveredSlot"].is_string()) {
                    hoveredSlot = cmdMsg["hoveredSlot"].get<std::string>();
                    needsRedraw = true;
                }
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "dev.setOverlay"},
                    {"showBones", showBonesOverlay},
                    {"selectedBone", selectedBone},
                    {"hoveredBone", hoveredBone},
                    {"hoveredSlot", hoveredSlot}
                });
            } else if (cmd == "dev.getSlots") {
                if (!loaded || !character.skeleton()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.getSlots"}, {"error", "no character loaded"}});
                } else {
                    const auto& rules = character.config().slotOverrides;
                    nlohmann::json slotsJson = nlohmann::json::array();
                    auto& slots = character.skeleton()->getSlots();
                    for (size_t i = 0; i < slots.size(); ++i) {
                        spine::Slot* sl = slots[i];
                        if (!sl) continue;
                        const std::string nm = sl->getData().getName().buffer();
                        const std::string att = sl->getAttachment() ? sl->getAttachment()->getName().buffer() : "";
                        nlohmann::json ovAlpha = nullptr;
                        for (const auto& r : rules) {
                            if (wildcardMatchIcase(r.pattern, nm)) {
                                if (r.hasForceAlpha) ovAlpha = r.forceAlpha;
                                else if (r.hasAlphaMult) ovAlpha = r.alphaMult;
                                else if (r.hasVisible && !r.visible) ovAlpha = 0.0f;
                            }
                        }
                        slotsJson.push_back({
                            {"name", nm},
                            {"alpha", sl->getColor().a},
                            {"attachment", att},
                            {"overrideAlpha", ovAlpha}
                        });
                    }
                    nlohmann::json ovJson = nlohmann::json::array();
                    for (const auto& r : rules) {
                        const float a = r.hasForceAlpha ? r.forceAlpha : (r.hasAlphaMult ? r.alphaMult : (r.hasVisible && !r.visible ? 0.0f : 1.0f));
                        ovJson.push_back({{"pattern", r.pattern}, {"alpha", a}});
                    }
                    ipc->sendResponse({
                        {"ok", true},
                        {"cmd", "dev.getSlots"},
                        {"slots", std::move(slotsJson)},
                        {"slotOverrides", std::move(ovJson)}
                    });
                }
            } else if (cmd == "dev.setSlotOverride") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setSlotOverride"}, {"error", "no character loaded"}});
                } else {
                    const std::string pattern = cmdMsg.value("pattern", "");
                    const bool remove = cmdMsg.value("remove", false);
                    const bool clearAll = cmdMsg.value("clearAll", false);
                    auto& rules = character.mutableConfig().slotOverrides;
                    if (clearAll) {
                        rules.clear();
                    } else if (pattern.empty()) {
                        ipc->sendResponse({{"ok", false}, {"cmd", "dev.setSlotOverride"}, {"error", "missing pattern"}});
                        continue;
                    } else if (remove) {
                        rules.erase(std::remove_if(rules.begin(), rules.end(),
                                                   [&](const SlotOverrideRule& r) { return r.pattern == pattern; }),
                                    rules.end());
                    } else {
                        const float alpha = std::clamp(cmdMsg.value("alpha", 1.0f), 0.0f, 1.0f);
                        auto it = std::find_if(rules.begin(), rules.end(),
                                               [&](const SlotOverrideRule& r) { return r.pattern == pattern; });
                        if (it == rules.end()) {
                            SlotOverrideRule r;
                            r.pattern = pattern;
                            r.hasAlphaMult = true;
                            r.alphaMult = alpha;
                            rules.push_back(std::move(r));
                        } else {
                            it->hasAlphaMult = true;
                            it->alphaMult = alpha;
                            it->hasForceAlpha = false;
                            it->hasVisible = false;
                        }
                        std::stable_sort(rules.begin(), rules.end(), [](const SlotOverrideRule& a, const SlotOverrideRule& b) {
                            const bool aw = a.pattern.find('*') != std::string::npos;
                            const bool bw = b.pattern.find('*') != std::string::npos;
                            return aw && !bw;
                        });
                    }
                    character.applySlotOverrides(rules);
                    character.applyPoseNow();
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.setSlotOverride"}, {"pattern", pattern}, {"removed", remove || clearAll}});
                }
            } else if (cmd == "dev.previewSubtitle") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.previewSubtitle"}, {"error", "no character loaded"}});
                } else {
                    const int idx = cmdMsg.value("index", -1);
                    const bool withAudio = cmdMsg.value("withAudio", false);
                    const bool pin = cmdMsg.value("pin", false);
                    SubtitleLine entry;
                    std::string prevText;
                    const auto& subs = character.config().subtitles;
                    if (idx >= 0 && static_cast<size_t>(idx) < subs.size()) {
                        entry = subs[static_cast<size_t>(idx)];
                        if (entry.append && idx > 0) {
                            prevText = subs[static_cast<size_t>(idx) - 1].subtitle;
                        }
                    }
                    if (cmdMsg.contains("text") && cmdMsg["text"].is_string()) {
                        entry.subtitle = cmdMsg["text"].get<std::string>();
                    }
                    if (cmdMsg.contains("prevText") && cmdMsg["prevText"].is_string()) {
                        prevText = cmdMsg["prevText"].get<std::string>();
                    }
                    if (cmdMsg.contains("file") && cmdMsg["file"].is_string()) {
                        entry.file = cmdMsg["file"].get<std::string>();
                    }
                    bool audioPlayed = false;
                    if (withAudio) {
                        std::filesystem::path audioPath = entry.audioPath;
                        if (audioPath.empty() && !entry.file.empty()) {
                            const auto vr = touchPhysics.resolveVoice(entry.file);
                            if (vr.foundAudio) audioPath = vr.audioPath;
                        }
                        if (!audioPath.empty()) {
                            audioPlayed = audio.playVoice(audioPath);
                        }
                    }
                    touchPhysics.previewSubtitle(entry.subtitle, prevText, pin);
                    needsRedraw = true;
                    ipc->sendResponse({
                        {"ok", true},
                        {"cmd", "dev.previewSubtitle"},
                        {"index", idx},
                        {"text", entry.subtitle},
                        {"prevText", prevText},
                        {"pin", pin},
                        {"audioPlayed", audioPlayed}
                    });
                }
            } else if (cmd == "dev.setAnim") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setAnim"}, {"error", "no character loaded"}});
                } else if (cmdMsg.value("resetIdle", false)) {
                    character.resetToIdlePose();
                    if (getPausedFn()) {
                        character.setTrackPaused(0, true);
                        character.applyPoseNow();
                    }
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.setAnim"}, {"resetIdle", true}});
                } else {
                    const int track = std::clamp(cmdMsg.value("track", 0), 0, 1);
                    const bool clear = cmdMsg.value("clear", false);
                    if (clear) {
                        character.clearTrack(track);
                        character.applyPoseNow();
                        needsRedraw = true;
                        ipc->sendResponse({{"ok", true}, {"cmd", "dev.setAnim"}, {"track", track}, {"cleared", true}});
                    } else {
                        const std::string name = cmdMsg.value("name", "");
                        const bool loop = cmdMsg.value("loop", true);
                        if (name.empty()) {
                            ipc->sendResponse({{"ok", false}, {"cmd", "dev.setAnim"}, {"error", "missing anim name"}});
                        } else {
                            character.playAnimation(name, track, loop);
                            if (getPausedFn()) {
                                character.setTrackPaused(track, true);
                                character.applyPoseNow();
                            }
                            needsRedraw = true;
                            ipc->sendResponse({{"ok", true}, {"cmd", "dev.setAnim"}, {"track", track}, {"name", name}, {"loop", loop}});
                        }
                    }
                }
            } else if (cmd == "dev.setPureMode") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setPureMode"}, {"error", "no character loaded"}});
                } else {
                    const bool enabled = cmdMsg.value("enabled", false);
                    if (enabled) {
                        touchPhysics.resetTouchState();
                        character.setParallaxPointer(0.0f, 0.0f);
                    }
                    character.setPureMode(enabled);
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.setPureMode"}, {"enabled", enabled}});
                }
            } else if (cmd == "dev.setCanvasZoom") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setCanvasZoom"}, {"error", "no character loaded"}});
                } else {
                    const float z = std::clamp(cmdMsg.value("zoom", 1.0f), 0.25f, 2.0f);
                    character.setDevCanvasZoom(z);
                    vfxLayers.debugViewScale = z;
                    needsRedraw = true;
                    ipc->sendResponse({{"ok", true}, {"cmd", "dev.setCanvasZoom"}, {"zoom", z}, {"l2dScale", character.cameraConfig().l2dScale}});
                }
            } else if (cmd == "dev.setTimeline") {
                if (cmdMsg.contains("paused") && cmdMsg["paused"].is_boolean()) {
                    const bool p = cmdMsg["paused"].get<bool>();
                    setPausedFn(p);
                    if (loaded) character.setTrackPaused(0, p);
                }
                if (loaded) {
                    if (cmdMsg.contains("loop") && cmdMsg["loop"].is_boolean()) {
                        if (auto* st = character.animationState()) {
                            if (auto* te = st->getCurrent(0)) {
                                te->setLoop(cmdMsg["loop"].get<bool>());
                            }
                        }
                    }
                    if (cmdMsg.contains("time") && cmdMsg["time"].is_number()) {
                        character.seekTrack(0, std::max(0.0f, cmdMsg["time"].get<float>()));
                        character.applyPoseNow();
                        needsRedraw = true;
                    }
                    if (cmdMsg.contains("stepFrames") && cmdMsg["stepFrames"].is_number_integer()) {
                        const int steps = cmdMsg["stepFrames"].get<int>();
                        const auto t0 = character.getTrackInfo(0);
                        float nextT = t0.time + static_cast<float>(steps) * (1.0f / 60.0f);
                        if (t0.duration > 1e-4f) {
                            if (t0.loop) {
                                nextT = std::fmod(nextT, t0.duration);
                                if (nextT < 0.0f) nextT += t0.duration;
                            } else {
                                nextT = std::clamp(nextT, 0.0f, t0.duration);
                            }
                        } else {
                            nextT = std::max(0.0f, nextT);
                        }
                        character.seekTrack(0, nextT);
                        character.applyPoseNow();
                        needsRedraw = true;
                    }
                }
                const auto t0 = loaded ? character.getTrackInfo(0) : SpineCharacter::TrackInfo{};
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "dev.setTimeline"},
                    {"paused", getPausedFn()},
                    {"time", t0.time},
                    {"duration", t0.duration},
                    {"loop", t0.loop}
                });
            } else if (cmd == "dev.setPostProcess") {
                const nlohmann::json& patch = (cmdMsg.contains("postProcess") && cmdMsg["postProcess"].is_object())
                    ? cmdMsg["postProcess"]
                    : cmdMsg;
                applyPostProcessJson(patch);
                ipc->sendResponse({{"ok", true}, {"cmd", "dev.setPostProcess"}, {"postProcess", buildPostProcessJson()}});
            } else if (cmd == "dev.getHitboxes") {
                ipc->sendResponse(buildHitboxesJson());
            } else if (cmd == "dev.setHitboxOverlay") {
                if (cmdMsg.contains("show") && cmdMsg["show"].is_boolean()) {
                    showHitboxOverlay = cmdMsg["show"].get<bool>();
                }
                if (cmdMsg.contains("editMode") && cmdMsg["editMode"].is_boolean()) {
                    hitboxEditMode = cmdMsg["editMode"].get<bool>();
                    if (hitboxEditMode && (!cmdMsg.contains("show") || !cmdMsg["show"].is_boolean())) {
                        showHitboxOverlay = true;
                    }
                    if (!hitboxEditMode) hitboxDrag.active = false;
                }
                if (cmdMsg.contains("selected") && cmdMsg["selected"].is_string()) {
                    selectedHitbox = cmdMsg["selected"].get<std::string>();
                }
                needsRedraw = true;
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "dev.setHitboxOverlay"},
                    {"showHitboxOverlay", showHitboxOverlay},
                    {"hitboxEditMode", hitboxEditMode},
                    {"selectedHitbox", selectedHitbox}
                });
            } else if (cmd == "dev.setHitbox") {
                const std::string key = cmdMsg.value("key", "");
                CharacterConfig& cfg = loaded ? character.mutableConfig() : charCfg;
                HitboxBounds* hb = hitboxPtrForKey(cfg, key);
                if (!hb) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.setHitbox"}, {"error", "invalid hitbox key"}});
                } else {
                    const bool doClear = cmdMsg.value("clear", false) ||
                                         (cmdMsg.contains("valid") && cmdMsg["valid"].is_boolean() && !cmdMsg["valid"].get<bool>());
                    if (doClear) {
                        *hb = HitboxBounds{};
                    } else {
                        if (!hb->valid) *hb = defaultBoundsForKey(key);
                        hb->valid = true;
                        if (cmdMsg.contains("hw") && cmdMsg["hw"].is_number()) {
                            hb->halfW = std::clamp(cmdMsg["hw"].get<float>(), 0.005f, 1.0f);
                        }
                        if (cmdMsg.contains("hh") && cmdMsg["hh"].is_number()) {
                            hb->halfH = std::clamp(cmdMsg["hh"].get<float>(), 0.005f, 1.0f);
                        }
                        if (cmdMsg.contains("ox") && cmdMsg["ox"].is_number()) {
                            hb->offsetX = std::clamp(cmdMsg["ox"].get<float>(), -1.0f, 1.0f);
                        }
                        if (cmdMsg.contains("oy") && cmdMsg["oy"].is_number()) {
                            hb->offsetY = std::clamp(cmdMsg["oy"].get<float>(), -1.0f, 1.0f);
                        }
                        if (cmdMsg.contains("rot") && cmdMsg["rot"].is_number()) {
                            hb->angle = wrapAnglePi(cmdMsg["rot"].get<float>());
                        }
                    }
                    selectedHitbox = key;
                    ++hitboxRev;
                    needsRedraw = true;
                    nlohmann::json res = buildHitboxesJson();
                    res["cmd"] = "dev.setHitbox";
                    ipc->sendResponse(std::move(res));
                }
            } else if (cmd == "dev.getVfx") {
                ipc->sendResponse(buildVfxJson());
            } else if (cmd == "dev.setVfx") {
                bool ok = true;
                std::string errMsg;
                if (cmdMsg.contains("mode") && cmdMsg["mode"].is_string()) {
                    const std::string m = cmdMsg["mode"].get<std::string>();
                    if (m.empty() || m == "bokeh" || m == "glitter") {
                        if (vfxEditMode != m) {
                            vfxEditMode = m;
                            vfxMaskDirty = true;
                            if (vfxEditMode.empty()) {
                                vfxBrushActive = false;
                                vfxMaskVisible = false;
                                vfxManualMode = false;
                                vfxPainting = false;
                            }
                        }
                    }
                }
                if (cmdMsg.contains("phase") && cmdMsg["phase"].is_number_integer()) {
                    const int nextP = std::clamp(cmdMsg["phase"].get<int>(), 0, 2);
                    if (nextP != vfxEditPhase) {
                        vfxEditPhase = nextP;
                        vfxMaskDirty = true;
                    }
                }
                if (cmdMsg.contains("maskVisible") && cmdMsg["maskVisible"].is_boolean()) {
                    vfxMaskVisible = cmdMsg["maskVisible"].get<bool>();
                    if (!vfxMaskVisible) {
                        vfxBrushActive = false;
                        vfxPainting = false;
                    }
                }
                if (cmdMsg.contains("brushActive") && cmdMsg["brushActive"].is_boolean()) {
                    vfxBrushActive = cmdMsg["brushActive"].get<bool>();
                    if (vfxBrushActive) vfxManualMode = false;
                    else vfxPainting = false;
                }
                if (cmdMsg.contains("brushErase") && cmdMsg["brushErase"].is_boolean()) {
                    vfxBrushErase = cmdMsg["brushErase"].get<bool>();
                }
                if (cmdMsg.contains("brushRadius") && cmdMsg["brushRadius"].is_number()) {
                    vfxBrushRadius = std::clamp(cmdMsg["brushRadius"].get<float>(), 1.0f, 45.0f);
                }
                if (cmdMsg.contains("manualMode") && cmdMsg["manualMode"].is_boolean()) {
                    vfxManualMode = cmdMsg["manualMode"].get<bool>();
                    if (vfxManualMode) {
                        vfxBrushActive = false;
                        vfxPainting = false;
                    }
                }
                if (cmdMsg.contains("manualLayer") && cmdMsg["manualLayer"].is_number_integer()) {
                    vfxManualLayer = std::clamp(cmdMsg["manualLayer"].get<int>(), 0, static_cast<int>(VfxLayersCore::kLayerCount) - 1);
                }
                if (cmdMsg.contains("showClearance") && cmdMsg["showClearance"].is_boolean()) {
                    vfxShowClearance = cmdMsg["showClearance"].get<bool>();
                }

                const std::string target = cmdMsg.value("target", vfxEditMode.empty() ? std::string("bokeh") : vfxEditMode);
                const bool isBokeh = (target != "glitter");
                const int effPhase = std::clamp(cmdMsg.value("phase", vfxEditPhase), 0, 2);
                const int effLayer = std::clamp(cmdMsg.value("layer", vfxManualLayer), 0, static_cast<int>(VfxLayersCore::kLayerCount) - 1);

                if (cmdMsg.contains("enabled") && cmdMsg["enabled"].is_boolean()) {
                    const bool en = cmdMsg["enabled"].get<bool>();
                    if (isBokeh) {
                        vfxLayers.enableBokeh = en;
                        if (en) vfxLayers.setBokehCfgEnabled(true);
                    } else {
                        vfxLayers.enableGlitter = en;
                        if (en) vfxLayers.setGlitterCfgEnabled(true);
                    }
                }
                if (cmdMsg.contains("opacity") && cmdMsg["opacity"].is_number()) {
                    const float op = std::clamp(cmdMsg["opacity"].get<float>(), 0.0f, 1.0f);
                    if (isBokeh) vfxLayers.userBokehOpacity = op;
                    else vfxLayers.userGlitterOpacity = op;
                }
                if (cmdMsg.contains("phaseLock") && cmdMsg["phaseLock"].is_number_integer()) {
                    const int pl = std::clamp(cmdMsg["phaseLock"].get<int>(), -1, 2);
                    if (isBokeh) vfxLayers.bokehPhaseLock = pl;
                    else vfxLayers.glitterPhaseLock = pl;
                    if (pl < 0) {
                        const int liveP = vfxLayers.livePhase(isBokeh);
                        if (liveP != vfxEditPhase) {
                            vfxEditPhase = liveP;
                            vfxMaskDirty = true;
                        }
                    }
                }
                if (cmdMsg.contains("freeze") && cmdMsg["freeze"].is_boolean()) {
                    if (isBokeh) vfxLayers.bokehFreeze = cmdMsg["freeze"].get<bool>();
                    else vfxLayers.glitterFreeze = cmdMsg["freeze"].get<bool>();
                }
                if (cmdMsg.contains("seed") && cmdMsg["seed"].is_number_integer()) {
                    const uint32_t sd = static_cast<uint32_t>(std::max<int64_t>(1, cmdMsg["seed"].get<int64_t>()));
                    if (isBokeh) vfxLayers.setBokehSeed(sd);
                    else vfxLayers.setGlitterSeed(sd);
                }
                if (cmdMsg.contains("color") && cmdMsg["color"].is_array() && cmdMsg["color"].size() >= 3) {
                    const std::array<float, 3> col = {
                        std::clamp(cmdMsg["color"][0].get<float>(), 0.0f, 1.0f),
                        std::clamp(cmdMsg["color"][1].get<float>(), 0.0f, 1.0f),
                        std::clamp(cmdMsg["color"][2].get<float>(), 0.0f, 1.0f)
                    };
                    if (isBokeh) vfxLayers.setBokehColor(col);
                    else vfxLayers.setGlitterColor(col);
                }
                if (isBokeh && cmdMsg.contains("crossLayerMinDist") && cmdMsg["crossLayerMinDist"].is_number()) {
                    vfxLayers.setBokehCrossLayerMinDist(cmdMsg["crossLayerMinDist"].get<float>());
                }
                if (isBokeh && cmdMsg.contains("ringCenter") && cmdMsg["ringCenter"].is_number()) {
                    const float rc = std::clamp(cmdMsg["ringCenter"].get<float>(), 0.0f, 1.0f);
                    for (int l = 0; l < static_cast<int>(VfxLayersCore::kLayerCount); ++l)
                        for (int p = 0; p < static_cast<int>(VfxLayersCore::kPhaseCount); ++p)
                            vfxLayers.bokehPhaseCfg(l, p).ringCenter = rc;
                }
                if (isBokeh && cmdMsg.contains("ringFalloff") && cmdMsg["ringFalloff"].is_number()) {
                    const float rf = std::clamp(cmdMsg["ringFalloff"].get<float>(), 0.2f, 6.0f);
                    for (int l = 0; l < static_cast<int>(VfxLayersCore::kLayerCount); ++l)
                        for (int p = 0; p < static_cast<int>(VfxLayersCore::kPhaseCount); ++p)
                            vfxLayers.bokehPhaseCfg(l, p).ringFalloff = rf;
                }

                if (cmdMsg.contains("cfg") && cmdMsg["cfg"].is_object()) {
                    const auto& c = cmdMsg["cfg"];
                    if (isBokeh) {
                        auto& bc = vfxLayers.bokehPhaseCfg(effLayer, effPhase);
                        bool needRebuild = false;
                        if (c.contains("enabled") && c["enabled"].is_boolean()) { bc.enabled = c["enabled"].get<bool>(); needRebuild = true; }
                        if (c.contains("count") && c["count"].is_number_integer()) { bc.count = std::clamp(c["count"].get<int>(), 0, 80); needRebuild = true; }
                        if (c.contains("minRadius") && c["minRadius"].is_number()) { bc.minRadius = std::clamp(c["minRadius"].get<float>(), 5.0f, 500.0f); needRebuild = true; }
                        if (c.contains("maxRadius") && c["maxRadius"].is_number()) { bc.maxRadius = std::clamp(c["maxRadius"].get<float>(), bc.minRadius, 600.0f); needRebuild = true; }
                        if (c.contains("minSpacingRatio") && c["minSpacingRatio"].is_number()) { bc.minSpacingRatio = std::clamp(c["minSpacingRatio"].get<float>(), 0.0f, 2.0f); needRebuild = true; }
                        if (c.contains("opacity") && c["opacity"].is_number()) bc.opacity = std::clamp(c["opacity"].get<float>(), 0.0f, 2.0f);
                        if (c.contains("edgeSoftness") && c["edgeSoftness"].is_number()) bc.edgeSoftness = std::clamp(c["edgeSoftness"].get<float>(), 0.05f, 3.0f);
                        if (c.contains("randomness") && c["randomness"].is_number()) { bc.randomness = std::clamp(c["randomness"].get<float>(), 0.0f, 2.0f); needRebuild = true; }
                        if (c.contains("duration") && c["duration"].is_number()) { bc.duration = std::clamp(c["duration"].get<float>(), 1.0f, 30.0f); needRebuild = true; }
                        if (c.contains("ringCenter") && c["ringCenter"].is_number()) bc.ringCenter = std::clamp(c["ringCenter"].get<float>(), 0.0f, 1.0f);
                        if (c.contains("ringFalloff") && c["ringFalloff"].is_number()) bc.ringFalloff = std::clamp(c["ringFalloff"].get<float>(), 0.2f, 6.0f);
                        if (c.contains("isGradient") && c["isGradient"].is_boolean()) bc.isGradient = c["isGradient"].get<bool>();
                        if (c.contains("sizeScale") && c["sizeScale"].is_number()) bc.sizeScale = std::clamp(c["sizeScale"].get<float>(), 0.1f, 3.0f);
                        if (c.contains("opacityScale") && c["opacityScale"].is_number()) bc.opacityScale = std::clamp(c["opacityScale"].get<float>(), 0.0f, 3.0f);
                        if (needRebuild) vfxLayers.rebuildBokehPools();
                    } else {
                        auto& gc = vfxLayers.glitterPhaseCfg(effPhase);
                        bool needRebuild = false;
                        if (c.contains("enabled") && c["enabled"].is_boolean()) { gc.enabled = c["enabled"].get<bool>(); needRebuild = true; }
                        if (c.contains("count") && c["count"].is_number_integer()) { gc.count = std::clamp(c["count"].get<int>(), 0, 200); needRebuild = true; }
                        if (c.contains("minSize") && c["minSize"].is_number()) { gc.minSize = std::clamp(c["minSize"].get<float>(), 0.5f, 20.0f); needRebuild = true; }
                        if (c.contains("maxSize") && c["maxSize"].is_number()) { gc.maxSize = std::clamp(c["maxSize"].get<float>(), gc.minSize, 30.0f); needRebuild = true; }
                        if (c.contains("opacity") && c["opacity"].is_number()) gc.opacity = std::clamp(c["opacity"].get<float>(), 0.0f, 2.0f);
                        if (c.contains("speed") && c["speed"].is_number()) { gc.speed = std::clamp(c["speed"].get<float>(), 0.0f, 0.2f); needRebuild = true; }
                        if (c.contains("twinkleSpeed") && c["twinkleSpeed"].is_number()) { gc.twinkleSpeed = std::clamp(c["twinkleSpeed"].get<float>(), 0.1f, 15.0f); needRebuild = true; }
                        if (needRebuild) vfxLayers.rebuildGlitterPools();
                    }
                }

                const std::string action = cmdMsg.value("action", "");
                if (action == "paintMaskCircle") {
                    const float nx = std::clamp(cmdMsg.value("normX", 0.5f), 0.0f, 1.0f);
                    const float ny = std::clamp(cmdMsg.value("normY", 0.5f), 0.0f, 1.0f);
                    const float rad = std::clamp(cmdMsg.value("radius", vfxBrushRadius), 1.0f, 45.0f);
                    const bool er = cmdMsg.value("erase", false);
                    vfxLayers.paintMaskCircle(isBokeh, effPhase, nx, ny, rad, er);
                    vfxMaskDirty = true;
                    if (cmdMsg.value("rebuild", true)) {
                        if (isBokeh) vfxLayers.rebuildBokehPools();
                        else vfxLayers.rebuildGlitterPools();
                    }
                } else if (action == "rebuild") {
                    if (isBokeh) vfxLayers.rebuildBokehPools();
                    else vfxLayers.rebuildGlitterPools();
                } else if (action == "resetPhase") {
                    if (isBokeh) {
                        vfxLayers.resetBokehPhaseScales(effPhase);
                        vfxLayers.resetBokehSpacing(effLayer, effPhase);
                    } else {
                        vfxLayers.resetGlitterPhase(effPhase);
                    }
                } else if (action == "resetSpacing") {
                    if (isBokeh) vfxLayers.resetBokehSpacing(effLayer, effPhase);
                } else if (action == "copyMaskAll") {
                    vfxLayers.copyMaskToAllPhases(isBokeh, effPhase);
                    vfxMaskDirty = true;
                } else if (action == "resetMask") {
                    vfxLayers.resetMaskToDefault(isBokeh, effPhase);
                    vfxMaskDirty = true;
                } else if (action == "clearMask") {
                    vfxLayers.clearMask(isBokeh, effPhase);
                    vfxMaskDirty = true;
                } else if (action == "clearManual") {
                    if (isBokeh) vfxLayers.clearBokehManualPoints(effPhase);
                } else if (action == "saveMaskPng") {
                    if (currentCharDir.empty()) {
                        ok = false; errMsg = "no active character dir";
                    } else if (cmdMsg.value("allPhases", false)) {
                        for (int p = 0; p < 3; ++p) {
                            if (!vfxLayers.saveMaskPng(isBokeh, p, currentCharDir, errMsg)) { ok = false; break; }
                        }
                    } else {
                        ok = vfxLayers.saveMaskPng(isBokeh, effPhase, currentCharDir, errMsg);
                    }
                } else if (action == "saveVfxJson") {
                    if (currentCharDir.empty()) {
                        ok = false; errMsg = "no active character dir";
                    } else {
                        const std::filesystem::path p = currentCharDir / (isBokeh ? "bokeh.json" : "glitter.json");
                        nlohmann::json existing = nlohmann::json::object();
                        readJsonFileLocal(p, existing);
                        if (!existing.is_object()) existing = nlohmann::json::object();
                        const std::string key = (!charCfg.sid.empty() && existing.contains(charCfg.sid)) ? charCfg.sid : "default";
                        const nlohmann::json* prev = existing.contains(key) ? &existing[key] : nullptr;
                        existing[key] = isBokeh ? buildBokehJsonSnippetLocal(vfxLayers, prev)
                                                : buildGlitterJsonSnippetLocal(vfxLayers, prev);
                        ok = writeJsonAtomicLocal(p, existing, errMsg);
                    }
                }

                needsRedraw = true;
                nlohmann::json reply = buildVfxJson();
                reply["cmd"] = "dev.setVfx";
                reply["ok"] = ok;
                if (!ok && !errMsg.empty()) reply["error"] = errMsg;
                ipc->sendResponse(std::move(reply));
            } else if (cmd == "dev.setPreviewCrop") {
                if (cmdMsg.contains("active") && cmdMsg["active"].is_boolean()) {
                    previewCropActive = cmdMsg["active"].get<bool>();
                    if (!previewCropActive) {
                        previewCropDrag.active = false;
                    }
                }
                if (cmdMsg.contains("reset") && cmdMsg["reset"].is_boolean() && cmdMsg["reset"].get<bool>()) {
                    previewCropCx = 0.5f;
                    previewCropCy = 0.45f;
                    previewCropSize = 0.72f;
                }
                if (cmdMsg.contains("cx") && cmdMsg["cx"].is_number()) previewCropCx = cmdMsg["cx"].get<float>();
                if (cmdMsg.contains("cy") && cmdMsg["cy"].is_number()) previewCropCy = cmdMsg["cy"].get<float>();
                if (cmdMsg.contains("size") && cmdMsg["size"].is_number()) previewCropSize = cmdMsg["size"].get<float>();
                int rx = 0, ry = 0, rs = 0;
                computePreviewCropStageRect(rx, ry, rs);
                needsRedraw = true;
                ipc->sendResponse({
                    {"ok", true},
                    {"cmd", "dev.setPreviewCrop"},
                    {"active", previewCropActive},
                    {"cx", previewCropCx},
                    {"cy", previewCropCy},
                    {"size", previewCropSize}
                });
            } else if (cmd == "dev.capturePreview") {
                if (!loaded) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.capturePreview"}, {"error", "no active character"}});
                } else {
                    discardPreviewCapture();
                    const std::string mode = cmdMsg.value("mode", std::string("photo"));
                    previewCapAnimated = (mode == "gif" || mode == "animated");
                    previewCapTargetFps = std::clamp(cmdMsg.value("fps", 30), 10, 30);
                    previewCapDurationSec = std::clamp(cmdMsg.value("duration", 2.5f), 0.5f, 4.0f);
                    previewCapTargetFrames = previewCapAnimated
                        ? std::max(6, static_cast<int>(std::lround(previewCapDurationSec * static_cast<float>(previewCapTargetFps))))
                        : 1;
                    previewCapCapturedFrames = 0;
                    previewCapAccumSec = 0.0;
                    previewCapFrames.clear();
                    previewCapFrames.reserve(static_cast<size_t>(previewCapTargetFrames));
                    previewCapState = PreviewCapState::Recording;
                    needsRedraw = true;
                    ipc->sendResponse({
                        {"ok", true},
                        {"cmd", "dev.capturePreview"},
                        {"state", "recording"},
                        {"targetFrames", previewCapTargetFrames}
                    });
                }
            } else if (cmd == "dev.getPreviewStatus") {
                const bool includeData = cmdMsg.value("includeData", true);
                nlohmann::json reply = {{"ok", true}, {"cmd", "dev.getPreviewStatus"}};
                {
                    std::lock_guard<std::mutex> lk(previewMtx);
                    const char* st = "idle";
                    switch (previewCapState) {
                        case PreviewCapState::Idle: st = "idle"; break;
                        case PreviewCapState::Recording: st = "recording"; break;
                        case PreviewCapState::Encoding: st = "encoding"; break;
                        case PreviewCapState::Ready: st = "ready"; break;
                        case PreviewCapState::Error: st = "error"; break;
                    }
                    reply["state"] = st;
                    reply["animated"] = previewCapAnimated;
                    reply["capturedFrames"] = previewCapCapturedFrames;
                    reply["targetFrames"] = previewCapTargetFrames;
                    reply["progress"] = (previewCapTargetFrames > 0)
                        ? std::clamp(static_cast<float>(previewCapCapturedFrames) / static_cast<float>(previewCapTargetFrames), 0.0f, 1.0f)
                        : 0.0f;
                    if (previewCapState == PreviewCapState::Ready) {
                        reply["mime"] = previewMime;
                        reply["ext"] = previewExt;
                        if (includeData) reply["dataUrl"] = previewDataUrl;
                    } else if (previewCapState == PreviewCapState::Error) {
                        reply["error"] = previewEncodeErr;
                    }
                }
                ipc->sendResponse(std::move(reply));
            } else if (cmd == "dev.savePreview") {
                std::string savedName, err;
                const bool ok = savePreviewCaptureToCharDir(savedName, err);
                nlohmann::json reply = {{"ok", ok}, {"cmd", "dev.savePreview"}};
                if (ok) reply["file"] = savedName;
                else reply["error"] = err;
                ipc->sendResponse(std::move(reply));
            } else if (cmd == "dev.discardPreview") {
                discardPreviewCapture();
                ipc->sendResponse({{"ok", true}, {"cmd", "dev.discardPreview"}});
            } else if (cmd == "dev.reloadChar") {
                if (currentCharDir.empty()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "dev.reloadChar"}, {"error", "no active character"}});
                } else {
                    std::string err;
                    const bool ok = loadCharacterDir(currentCharDir, err);
                    ipc->sendResponse(ok ? nlohmann::json{{"ok", true}, {"cmd", "dev.reloadChar"}, {"charDir", pathToUtf8(currentCharDir)}}
                                         : nlohmann::json{{"ok", false}, {"cmd", "dev.reloadChar"}, {"error", err}});
                }
            } else if (cmd == "load" || cmd == "dev.loadChar") {
                const std::string dirUtf8 = cmdMsg.value("charDir", "");
                if (dirUtf8.empty()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", cmd}, {"error", "missing charDir"}});
                } else {
                    std::string err;
                    const bool ok = loadCharacterDir(
                        std::filesystem::path(reinterpret_cast<const char8_t*>(dirUtf8.c_str())), err);
                    ipc->sendResponse(ok ? nlohmann::json{{"ok", true}, {"cmd", cmd}, {"sid", charCfg.sid}, {"charDir", pathToUtf8(currentCharDir)}}
                                         : nlohmann::json{{"ok", false}, {"cmd", cmd}, {"error", err}});
                }
            } else if (cmd == "setProps") {
                if (!cmdMsg.contains("props") || !cmdMsg["props"].is_object()) {
                    ipc->sendResponse({{"ok", false}, {"cmd", "setProps"}, {"error", "missing props object"}});
                } else {
                    applyUserProperties(cmdMsg["props"], true);
                    needsRedraw = true;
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
        currentCharDir = dir;
        devDofFocus = 0.0f;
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
        nlohmann::json propsPayload = buildWePropertiesPayload(savedProps);
        const auto charOverrides = loadCharacterPropertyOverrides(makeCharacterKey(dir));
        if (!charOverrides.contains("subtitle_display_mode")) {
            propsPayload.erase("subtitle_display_mode");
        }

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
            if (character.config().postProcess.hasAnyEffect) {
                postProcess.playStartIntro(character.config().postProcess, std::max(0.05f, durMs * 0.001f));
            }
        });
        character.setEventCallback([this](const std::string& strVal, const std::string& evName) {
            touchPhysics.onSpineEvent(strVal, evName, character, audio);
        });
        character.setTalkCompleteCallback([this]() {
            touchPhysics.onTalkAnimationComplete();
        });

        character.resizeViewport(static_cast<float>(stageRect.w), static_cast<float>(stageRect.h));
        auto texLoader = std::make_unique<GpuTextureLoader>(gpu.device());
        {
            std::vector<std::filesystem::path> atlasPaths;
            atlasPaths.push_back(charCfg.atlasPath);
            for (const auto& sc : charCfg.extraScenes) {
                atlasPaths.push_back(
                    charCfg.rootDir /
                    std::filesystem::path(reinterpret_cast<const char8_t*>((sc.resourceName + ".atlas").c_str())));
            }
            texLoader->prefetchAtlasFiles(atlasPaths);
            texLoader->beginUploadBatch();
        }
        GpuTextureLoader* texLoaderRaw = texLoader.get();
        if (!character.load(std::move(texLoader), charCfg, !effSkipIntro)) {
            outErr = character.lastError().empty() ? "failed to load spine character" : character.lastError();
            return false;
        }
        texLoaderRaw->flushUploadBatch();

        loaded = true;
        enablePostProcess = charCfg.postProcess.hasAnyEffect;

        vfxLayers.enableBokeh = charCfg.defaultBokehShow;
        vfxLayers.userBokehOpacity = charCfg.defaultBokehOpacity;
        vfxLayers.enableGlitter = charCfg.defaultGlitterShow;
        vfxLayers.userGlitterOpacity = charCfg.defaultGlitterOpacity;
        vfxLayers.loadForCharacter(charCfg, static_cast<float>(stageRect.w), static_cast<float>(stageRect.h));
        vfxMaskDirty = true;
        vfxPainting = false;
        hitboxDrag.active = false;
        ++hitboxRev;

        clickFx.setEnabled(!opt.disableClickFx && charCfg.defaultClickFx);
        clickFx.setClickEnabled(charCfg.defaultClickFxClick);
        clickFx.setTrailEnabled(charCfg.defaultClickFxTrail);
        clickFx.setEcoMode(charCfg.postProcess.ecoMode);

        audio.setVolume(charCfg.defaultBgmVolume);
        audio.setVoiceVolume(charCfg.defaultVoiceVolume);
        showFps = opt.showFps;
        if (defaultSubtitleDisplayMode.empty()) {
            defaultSubtitleDisplayMode = (opt.subtitleDisplayMode == "bubble") ? "bubble" : "memorial";
        }
        subtitleDisplayMode = defaultSubtitleDisplayMode;
        bubbleTailMode = "auto";
        bubbleOffsetX = 0.0f;
        bubbleOffsetY = 0.0f;
        bubblePreviewRemainingSec = 0.0f;
        bubblePreviewFade = 0.0f;
        lastBubbleText.clear();
        applyUserProperties(propsPayload, false);

        ViewportCameraConfig cam = character.cameraConfig();
        if (opt.hasScale) cam.l2dScale = opt.scale;
        if (opt.hasOffsetX) cam.l2dOffsetX = opt.offsetX;
        if (opt.hasOffsetY) cam.l2dOffsetY = opt.offsetY;
        if (opt.hasParallax) {
            cam.enableParallax = opt.enableParallax;
            cam.parallaxStrength = opt.parallaxStrength;
        }
        character.setCameraConfig(cam);
        character.setDevCanvasZoom(1.0f);
        vfxLayers.debugViewScale = 1.0f;
        if (opt.showFps) showFps = true;
        if (opt.ecoMode) {
            character.mutableConfig().postProcess.ecoMode = true;
            clickFx.setEcoMode(true);
        }

        touchPhysics.bindCharacter(character);
        if (!effSkipIntro && character.config().postProcess.hasAnyEffect) {
            postProcess.playStartIntro(character.config().postProcess, charCfg.postProcessIntroMs * 0.001f);
        } else {
            postProcess.stopIntro(character.config().postProcess);
        }
        // Apply Studio-saved effects/postprocess.json override if present
        std::error_code ppEc;
        const auto ppOverridePath = dir / "effects" / "postprocess.json";
        if (std::filesystem::is_regular_file(ppOverridePath, ppEc)) {
            std::ifstream ppIn(ppOverridePath, std::ios::binary);
            if (ppIn) {
                const auto ppJson = nlohmann::json::parse(ppIn, nullptr, false);
                if (ppJson.is_object()) applyPostProcessJson(ppJson);
            }
        }
        needsRedraw = true;
        return true;
    }

    void handleResize(uint32_t w, uint32_t h) {
        if (w == 0 || h == 0 || (w == width && h == height)) return;
        width = w;
        height = h;
        stageRect = computeStageRect(w, h);
        gpu.resize(w, h);
        postProcess.resize(stageRect.w, stageRect.h);
        clickFx.resize(w, h);
        vfxLayers.resize(static_cast<float>(stageRect.w), static_cast<float>(stageRect.h));
        if (loaded) {
            character.resizeViewport(static_cast<float>(stageRect.w), static_cast<float>(stageRect.h));
        }
        needsRedraw = true;
    }

    void syncScenePipelines() {
        const PostProcessParams& pp = loaded ? character.config().postProcess : charCfg.postProcess;
        postProcess.prepareTargets(pp);
        const auto fmt = postProcess.sceneFormat();
        const auto sc = postProcess.msaaSampleCountEnum();
        if (spineRenderer.targetFormat() != fmt || spineRenderer.sampleCount() != sc) {
            spineRenderer.init(gpu.device(), fmt, sc, gpu.swapchainFormat());
        }
        if (vfxLayers.targetFormat() != fmt || vfxLayers.sampleCount() != sc) {
            vfxLayers.init(gpu.device(), fmt, sc);
        }
    }

    bool stepAndRender(float dt, const std::string& hudText) {
        const float safeDt = paused ? 0.0f : std::clamp(dt, 0.0f, 0.05f);
        const PostProcessParams& pp = loaded ? character.config().postProcess : charCfg.postProcess;

        if (loaded && !paused) {
            character.setInteractionBusy(
                touchPhysics.isInteractionLocked() ||
                touchPhysics.isDragging() ||
                touchPhysics.activeState() != InteractionState::None);
            character.update(
                safeDt,
                [this]() { touchPhysics.clearAppliedTouchOffset(character); },
                [this, safeDt]() { touchPhysics.stepSpring(safeDt, character); });
            touchPhysics.updateSubtitles(safeDt);
            const auto& curSubs = touchPhysics.displayedSubtitles();
            if (!curSubs.empty() && !curSubs.back().full.empty()) {
                lastBubbleText = curSubs.back().full;
                bubblePreviewRemainingSec = 0.0f;
                bubblePreviewFade = 0.0f;
            } else if (subtitleDisplayMode != "bubble") {
                bubblePreviewRemainingSec = 0.0f;
                bubblePreviewFade = 0.0f;
            } else if (bubblePreviewRemainingSec > 0.0f) {
                bubblePreviewRemainingSec = std::max(0.0f, bubblePreviewRemainingSec - safeDt);
                bubblePreviewFade = std::min(1.0f, bubblePreviewFade + safeDt / 0.24f);
            } else if (bubblePreviewFade > 0.0f) {
                bubblePreviewFade = std::max(0.0f, bubblePreviewFade - safeDt / 0.22f);
            }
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
            SDL_CancelGPUCommandBuffer(cmd);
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
        float fadeRgba[4]{};
        bool hasFade = false;
        if (loaded) {
            spineRenderer.drawCharacter(cmd, sceneTex, stageRect.w, stageRect.h, character, true, clearBg);
            logErrStep("spineRenderer.drawCharacter");
            hasFade = character.getFadeOverlay(fadeRgba);
            vfxLayers.draw(cmd, sceneTex, static_cast<float>(stageRect.w), static_cast<float>(stageRect.h),
                           hasFade ? fadeRgba[3] : 0.0f,
                           character.maskLagOffset(),
                           character.cameraConfig().l2dScale);
            logErrStep("vfxLayers.draw");
        } else {
            postProcess.beginScenePass(cmd, clearBg, pp);
            logErrStep("postProcess.beginScenePass");
        }

        const bool runEffects = !postProcess.isBypassed(pp, enablePostProcess);
        const SDL_GPUViewport stageVp{
            static_cast<float>(stageRect.x),
            static_cast<float>(stageRect.y),
            static_cast<float>(stageRect.w),
            static_cast<float>(stageRect.h),
            0.0f,
            1.0f
        };
        if (opt.studioViewport) {
            constexpr float kStudioLetterboxBg[4] = {9.0f / 255.0f, 13.0f / 255.0f, 20.0f / 255.0f, 1.0f};
            postProcess.resolveToBackbuffer(cmd, swapTex, pp, runEffects, &stageVp, kStudioLetterboxBg);
        } else {
            postProcess.resolveToBackbuffer(cmd, swapTex, pp, runEffects);
        }
        logErrStep("postProcess.resolveToBackbuffer");
        if (loaded && hasFade && fadeRgba[3] > 0.001f) {
            spineRenderer.drawFullscreenOverlay(cmd, swapTex, sw, sh, fadeRgba, opt.studioViewport ? &stageVp : nullptr);
            logErrStep("spineRenderer.drawFullscreenOverlay");
        }

        bool didCaptureFrame = false;
        int capCropX = 0, capCropY = 0, capCropS = 0;
        if (opt.studioViewport && loaded && previewCapState == PreviewCapState::Recording) {
            const double frameStep = 1.0 / static_cast<double>(std::max(1, previewCapTargetFps));
            if (previewCapAnimated && previewCapCapturedFrames > 0) {
                previewCapAccumSec += static_cast<double>(std::clamp(dt, 0.0f, 0.05f));
            }
            const bool wantGrab = !previewCapAnimated || previewCapCapturedFrames == 0 || previewCapAccumSec >= frameStep;
            if (wantGrab) {
                if (previewCapAnimated && previewCapCapturedFrames > 0) {
                    previewCapAccumSec = std::max(0.0, previewCapAccumSec - frameStep);
                }
                computePreviewCropStageRect(capCropX, capCropY, capCropS);
                const uint32_t needBytes = static_cast<uint32_t>(capCropS) * static_cast<uint32_t>(capCropS) * 4u;
                if (ensurePreviewCaptureResources(stageRect.w, stageRect.h, needBytes)) {
                    postProcess.resolveToBackbuffer(cmd, previewCaptureTex, pp, runEffects);
                    if (hasFade && fadeRgba[3] > 0.001f) {
                        spineRenderer.drawFullscreenOverlay(cmd, previewCaptureTex, stageRect.w, stageRect.h, fadeRgba, nullptr);
                    }
                    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
                    if (copyPass) {
                        SDL_GPUTextureRegion srcRegion{};
                        srcRegion.texture = previewCaptureTex;
                        srcRegion.x = static_cast<Uint32>(capCropX);
                        srcRegion.y = static_cast<Uint32>(capCropY);
                        srcRegion.w = static_cast<Uint32>(capCropS);
                        srcRegion.h = static_cast<Uint32>(capCropS);
                        srcRegion.d = 1;
                        SDL_GPUTextureTransferInfo dstInfo{};
                        dstInfo.transfer_buffer = previewReadbackBuf;
                        dstInfo.offset = 0;
                        dstInfo.pixels_per_row = static_cast<Uint32>(capCropS);
                        dstInfo.rows_per_layer = static_cast<Uint32>(capCropS);
                        SDL_DownloadFromGPUTexture(copyPass, &srcRegion, &dstInfo);
                        SDL_EndGPUCopyPass(copyPass);
                        didCaptureFrame = true;
                    }
                }
            }
        }

        clickFx.draw(cmd, swapTex);
        logErrStep("clickFx.draw");

        const bool wantVfxOverlay = !previewCropActive && !vfxEditMode.empty() &&
                                    (vfxMaskVisible || vfxBrushActive || vfxManualMode || vfxShowClearance);
        const bool wantHitboxOverlay = !previewCropActive && (showHitboxOverlay || hitboxEditMode);
        const bool wantBonesOrHover = !previewCropActive && (showBonesOverlay || !hoveredSlot.empty());
        if (loaded && (wantBonesOrHover || wantHitboxOverlay || wantVfxOverlay) && character.skeleton()) {
            const float fsw = static_cast<float>(sw);
            const float fsh = static_cast<float>(sh);
            devOverlay.begin(fsw, fsh);
            auto* skel = character.skeleton();

            // 0. VFX Mask Overlay, Clearance Circles & Brush/Manual Cursor
            if (wantVfxOverlay) {
                const bool isBokeh = (vfxEditMode == "bokeh");
                const int lock = isBokeh ? vfxLayers.bokehPhaseLock : vfxLayers.glitterPhaseLock;
                if (lock < 0) {
                    const int liveP = vfxLayers.livePhase(isBokeh);
                    if (liveP != vfxEditPhase) {
                        vfxEditPhase = liveP;
                        vfxMaskDirty = true;
                        ++vfxRev;
                    }
                }
                const float stageW = std::max(1.0f, static_cast<float>(stageRect.w));
                const float stageH = std::max(1.0f, static_cast<float>(stageRect.h));
                const float vs = std::clamp(character.devCanvasZoom(), 0.25f, 2.0f);
                const MaskLagOffset lag = character.maskLagOffset();
                const float camScale = std::max(0.05f, lag.scale);

                if (vfxMaskVisible) {
                    if (vfxMaskDirty || !devOverlay.maskTexReady ||
                        vfxMaskUploadedIsBokeh != isBokeh || vfxMaskUploadedPhase != vfxEditPhase) {
                        if (devOverlay.uploadMaskGrid(cmd, vfxLayers.maskGrid(isBokeh, vfxEditPhase))) {
                            vfxMaskDirty = false;
                            vfxMaskUploadedIsBokeh = isBokeh;
                            vfxMaskUploadedPhase = vfxEditPhase;
                        }
                    }
                    const float drawW = stageW * camScale * vs;
                    const float drawH = stageH * camScale * vs;
                    const float cx = static_cast<float>(stageRect.x) + stageW * 0.5f + lag.x * stageW * vs;
                    const float cy = static_cast<float>(stageRect.y) + stageH * 0.5f + lag.y * stageH * vs;
                    if (isBokeh) {
                        devOverlay.setMaskOverlay(cx - drawW * 0.5f, cy - drawH * 0.5f, drawW, drawH, 0.22f, 0.74f, 0.97f, 0.36f);
                    } else {
                        devOverlay.setMaskOverlay(cx - drawW * 0.5f, cy - drawH * 0.5f, drawW, drawH, 0.98f, 0.75f, 0.14f, 0.36f);
                    }
                }

                if (isBokeh && vfxShowClearance) {
                    std::vector<VfxLayersCore::DebugBokehCircle> circles;
                    vfxLayers.getBokehClearanceCircles(vfxEditPhase, stageW, stageH, lag,
                                                       character.cameraConfig().l2dScale, circles);
                    for (const auto& c : circles) {
                        const float wx = static_cast<float>(stageRect.x) + c.screenX;
                        const float wy = static_cast<float>(stageRect.y) + c.screenY;
                        const float cr = (c.layerIdx == 0) ? 0.22f : 0.98f;
                        const float cg = (c.layerIdx == 0) ? 0.74f : 0.80f;
                        const float cb = (c.layerIdx == 0) ? 0.97f : 0.08f;
                        devOverlay.addRing(wx, wy, c.radiusPx, 1.5f, cr, cg, cb, 0.80f);
                        devOverlay.addRing(wx, wy, c.radiusPx * c.spacingRatio, 1.0f, cr, cg, cb, 0.42f);
                        devOverlay.addCircle(wx, wy, c.isManual ? 3.5f : 2.2f, 1.0f, 1.0f, 1.0f, 0.95f);
                    }
                }

                if (vfxCursorStageX >= 0.0f && vfxCursorStageY >= 0.0f) {
                    const float wx = static_cast<float>(stageRect.x) + vfxCursorStageX;
                    const float wy = static_cast<float>(stageRect.y) + vfxCursorStageY;
                    if (isBokeh && vfxManualMode) {
                        devOverlay.addRing(wx, wy, 10.0f, 1.6f, 0.18f, 0.85f, 0.42f, 0.95f);
                        devOverlay.addLine(wx - 7.0f, wy, wx + 7.0f, wy, 1.4f, 0.18f, 0.85f, 0.42f, 0.95f);
                        devOverlay.addLine(wx, wy - 7.0f, wx, wy + 7.0f, 1.4f, 0.18f, 0.85f, 0.42f, 0.95f);
                    } else if (vfxBrushActive) {
                        const float brushPx = (vfxBrushRadius / static_cast<float>(VfxLayersCore::kMaskW)) * stageW * camScale * vs;
                        const bool er = vfxPainting ? vfxPaintErase : vfxBrushErase;
                        if (er) devOverlay.addRing(wx, wy, std::max(3.0f, brushPx), 2.0f, 0.22f, 0.74f, 0.97f, 0.95f);
                        else devOverlay.addRing(wx, wy, std::max(3.0f, brushPx), 2.0f, 1.0f, 0.30f, 0.30f, 0.95f);
                    }
                }
            }

            // 1. Hovered slot mesh highlight (matches DevBonePicker.vue drawHoveredSlotMesh)
            if (!hoveredSlot.empty()) {
                if (spine::Slot* sl = skel->findSlot(hoveredSlot.c_str())) {
                    if (spine::Attachment* att = sl->getAttachment()) {
                        spine::Vector<float> wv;
                        size_t hullPts = 0;
                        spine::Vector<unsigned short>* tris = nullptr;
                        if (att->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
                            auto* reg = static_cast<spine::RegionAttachment*>(att);
                            wv.setSize(8, 0.0f);
                            reg->computeWorldVertices(*sl, wv, 0, 2);
                            hullPts = 4;
                        } else if (att->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
                            auto* mesh = static_cast<spine::MeshAttachment*>(att);
                            const size_t wlen = mesh->getWorldVerticesLength();
                            if (wlen >= 6) {
                                wv.setSize(wlen, 0.0f);
                                mesh->computeWorldVertices(*sl, 0, wlen, wv, 0, 2);
                                hullPts = mesh->getHullLength() / 2;
                                tris = &mesh->getTriangles();
                            }
                        }
                        const size_t nPts = wv.size() / 2;
                        if (nPts >= 3) {
                            std::vector<std::pair<float, float>> pts(nPts);
                            for (size_t i = 0; i < nPts; ++i) {
                                stageWorldToScreen(wv[i * 2], wv[i * 2 + 1], pts[i].first, pts[i].second);
                            }
                            if (tris && tris->size() >= 3) {
                                for (size_t i = 0; i + 2 < tris->size(); i += 3) {
                                    const size_t i0 = (*tris)[i], i1 = (*tris)[i + 1], i2 = (*tris)[i + 2];
                                    if (i0 < nPts && i1 < nPts && i2 < nPts) {
                                        devOverlay.addTri(pts[i0].first, pts[i0].second,
                                                          pts[i1].first, pts[i1].second,
                                                          pts[i2].first, pts[i2].second,
                                                          0.0f, 0.898f, 1.0f, 0.18f);
                                    }
                                }
                            } else if (nPts == 4) {
                                devOverlay.addTri(pts[0].first, pts[0].second, pts[1].first, pts[1].second, pts[2].first, pts[2].second, 0.0f, 0.898f, 1.0f, 0.18f);
                                devOverlay.addTri(pts[0].first, pts[0].second, pts[2].first, pts[2].second, pts[3].first, pts[3].second, 0.0f, 0.898f, 1.0f, 0.18f);
                            }
                            if (tris && tris->size() >= 3) {
                                // Draw exact outer silhouette: edges belonging to exactly 1 triangle
                                std::unordered_map<uint64_t, uint32_t> edgeCount;
                                edgeCount.reserve(tris->size());
                                auto addEdge = [&](size_t a, size_t b) {
                                    if (a == b || a >= nPts || b >= nPts) return;
                                    const uint32_t u = static_cast<uint32_t>(std::min(a, b));
                                    const uint32_t v = static_cast<uint32_t>(std::max(a, b));
                                    const uint64_t key = (static_cast<uint64_t>(u) << 32) | static_cast<uint64_t>(v);
                                    ++edgeCount[key];
                                };
                                for (size_t i = 0; i + 2 < tris->size(); i += 3) {
                                    const size_t i0 = (*tris)[i], i1 = (*tris)[i + 1], i2 = (*tris)[i + 2];
                                    if (i0 < nPts && i1 < nPts && i2 < nPts) {
                                        addEdge(i0, i1);
                                        addEdge(i1, i2);
                                        addEdge(i2, i0);
                                    }
                                }
                                for (const auto& kv : edgeCount) {
                                    if (kv.second == 1u) {
                                        const size_t u = static_cast<size_t>(kv.first >> 32);
                                        const size_t v = static_cast<size_t>(kv.first & 0xFFFFFFFFu);
                                        devOverlay.addLine(pts[u].first, pts[u].second, pts[v].first, pts[v].second,
                                                           1.5f, 0.0f, 0.898f, 1.0f, 1.0f);
                                    }
                                }
                            } else if (hullPts >= 3 && hullPts <= nPts) {
                                for (size_t i = 0; i < hullPts; ++i) {
                                    const size_t j = (i + 1) % hullPts;
                                    devOverlay.addLine(pts[i].first, pts[i].second, pts[j].first, pts[j].second,
                                                       1.5f, 0.0f, 0.898f, 1.0f, 1.0f);
                                }
                            }
                        }
                    }
                }
            }

            // 2. Bone length segments + zero-length dots + crosshairs (exact DevBonePicker.vue L680-768)
            std::string selLbl, hovLbl;
            float selX = 0.0f, selY = 0.0f, hovX = 0.0f, hovY = 0.0f;
            if (showBonesOverlay) {
                const auto& cfg = character.config();
                auto& bones = skel->getBones();
                auto roleRgb = [](const std::string& role, float out[4]) -> bool {
                    if (role == "look") { out[0]=0.392f; out[1]=0.710f; out[2]=0.965f; out[3]=0.95f; return true; }
                    if (role == "pat")  { out[0]=0.506f; out[1]=0.780f; out[2]=0.518f; out[3]=0.95f; return true; }
                    if (role == "pat2") { out[0]=0.302f; out[1]=0.714f; out[2]=0.675f; out[3]=0.95f; return true; }
                    if (role == "talk" || role == "talk2") { out[0]=0.898f; out[1]=0.451f; out[2]=0.451f; out[3]=0.95f; return true; }
                    if (role == "cheek"){ out[0]=1.000f; out[1]=0.718f; out[2]=0.302f; out[3]=0.95f; return true; }
                    return false;
                };
                for (size_t i = 0; i < bones.size(); ++i) {
                    spine::Bone* b = bones[i];
                    if (!b) continue;
                    float sx = 0.0f, sy = 0.0f;
                    stageWorldToScreen(b->getWorldX(), b->getWorldY(), sx, sy);
                    const std::string nm = b->getData().getName().buffer();
                    const std::string role = roleForBone(cfg, nm);
                    const bool isSel = (nm == selectedBone);
                    const bool isHov = (nm == hoveredBone);
                    const float boneLen = b->getData().getLength();
                    const bool hasLength = (boneLen > 0.001f);

                    float col[4] = {
                        hasLength ? 0.937f : 0.133f,
                        hasLength ? 0.267f : 0.773f,
                        hasLength ? 0.267f : 0.369f,
                        hasLength ? 0.90f : 0.95f
                    };
                    if (isSel) {
                        col[0] = 1.0f; col[1] = 0.835f; col[2] = 0.310f; col[3] = 1.0f;
                    } else if (isHov) {
                        col[0] = 0.0f; col[1] = 0.898f; col[2] = 1.0f; col[3] = 1.0f;
                    } else {
                        roleRgb(role, col);
                    }

                    if (hasLength) {
                        float tx = 0.0f, ty = 0.0f;
                        stageWorldToScreen(b->getWorldX() + boneLen * b->getA(),
                                           b->getWorldY() + boneLen * b->getC(), tx, ty);
                        devOverlay.addLine(sx, sy, tx, ty, (isSel || isHov) ? 2.4f : 1.6f,
                                           col[0], col[1], col[2], col[3]);
                    } else {
                        devOverlay.addCircle(sx, sy, (isSel || isHov) ? 3.6f : 2.6f,
                                             col[0], col[1], col[2], col[3]);
                    }
                    if (isHov && !isSel) {
                        hovX = sx; hovY = sy;
                        hovLbl = role.empty() ? nm : (nm + " [" + role + "]");
                    }
                    if (isSel) {
                        selX = sx; selY = sy;
                        selLbl = role.empty() ? nm : (nm + " [" + role + "]");
                    }
                }
                if (!hovLbl.empty()) {
                    devOverlay.addCrosshair(hovX, hovY, 0.0f, 0.898f, 1.0f);
                    devOverlay.addLabel(hovLbl, hovX, hovY, 0.0f, 0.898f, 1.0f, false);
                }
                if (!selLbl.empty()) {
                    devOverlay.addCrosshair(selX, selY, 1.0f, 0.835f, 0.310f);
                    devOverlay.addLabel(selLbl, selX, selY, 1.0f, 0.835f, 0.310f, false);
                }
            }

            // 3. Interactive Hitboxes overlay (pat1/pat2/talk/talk2/look/cheek)
            if (wantHitboxOverlay) {
                const auto items = collectHitboxes();
                for (const auto& item : items) {
                    const float c = std::cos(item.angle);
                    const float s = std::sin(item.angle);
                    auto toWin = [&](float lx, float ly) -> std::pair<float, float> {
                        return {
                            static_cast<float>(stageRect.x) + item.cx + lx * c - ly * s,
                            static_cast<float>(stageRect.y) + item.cy + lx * s + ly * c
                        };
                    };
                    const auto c0 = toWin(-item.hw, -item.hh);
                    const auto c1 = toWin(item.hw, -item.hh);
                    const auto c2 = toWin(item.hw, item.hh);
                    const auto c3 = toWin(-item.hw, item.hh);

                    const char* roleLbl = item.key.c_str();
                    float rgb[3] = {1.0f, 1.0f, 1.0f};
                    hitboxStyle(item.key, roleLbl, rgb);
                    const bool isSel = (item.key == selectedHitbox) || (hitboxDrag.active && hitboxDrag.key == item.key);
                    const float fillA = isSel ? 0.28f : 0.16f;
                    const float lineW = isSel ? 2.4f : 1.8f;
                    const float lr = isSel ? 1.0f : rgb[0];
                    const float lg = isSel ? 0.84f : rgb[1];
                    const float lb = isSel ? 0.31f : rgb[2];

                    devOverlay.addQuadFilled(c0.first, c0.second, c1.first, c1.second,
                                             c2.first, c2.second, c3.first, c3.second,
                                             rgb[0], rgb[1], rgb[2], fillA);
                    devOverlay.addLine(c0.first, c0.second, c1.first, c1.second, lineW, lr, lg, lb, 0.95f);
                    devOverlay.addLine(c1.first, c1.second, c2.first, c2.second, lineW, lr, lg, lb, 0.95f);
                    devOverlay.addLine(c2.first, c2.second, c3.first, c3.second, lineW, lr, lg, lb, 0.95f);
                    devOverlay.addLine(c3.first, c3.second, c0.first, c0.second, lineW, lr, lg, lb, 0.95f);

                    if (hitboxEditMode) {
                        const auto rotBase = toWin(0.0f, -item.hh);
                        const auto rotKnob = toWin(0.0f, -item.hh - 22.0f);
                        devOverlay.addLine(rotBase.first, rotBase.second, rotKnob.first, rotKnob.second,
                                           1.5f, 1.0f, 1.0f, 1.0f, 0.85f);
                        const bool rotActive = (hitboxDrag.active && hitboxDrag.key == item.key && hitboxDrag.mode == 1);
                        devOverlay.addCircle(rotKnob.first, rotKnob.second, 5.2f,
                                             rotActive ? 1.0f : 0.13f, rotActive ? 0.84f : 0.83f, rotActive ? 0.31f : 0.93f, 0.95f);
                        const float hOff[8][2] = {
                            {-item.hw, -item.hh}, {0.0f, -item.hh}, {item.hw, -item.hh},
                            {item.hw, 0.0f}, {item.hw, item.hh}, {0.0f, item.hh},
                            {-item.hw, item.hh}, {-item.hw, 0.0f}
                        };
                        for (int h = 0; h < 8; ++h) {
                            const auto hp = toWin(hOff[h][0], hOff[h][1]);
                            devOverlay.addRectFilled(hp.first - 4.0f, hp.second - 4.0f, 8.0f, 8.0f, 0.06f, 0.09f, 0.13f, 0.94f);
                            devOverlay.addRectOutline(hp.first - 4.0f, hp.second - 4.0f, 8.0f, 8.0f, 1.3f, 1.0f, 1.0f, 1.0f, 0.92f);
                        }
                    }

                    const std::string pill = std::string(roleLbl) + " (" + item.boneName + ")";
                    devOverlay.addLabel(pill,
                                        static_cast<float>(stageRect.x) + item.cx,
                                        static_cast<float>(stageRect.y) + item.cy,
                                        rgb[0], rgb[1], rgb[2], true);
                }
            }
            devOverlay.draw(cmd, swapTex, fsw, fsh);
        }
        if (opt.studioViewport && loaded && previewCropActive) {
            const float fsw = static_cast<float>(sw);
            const float fsh = static_cast<float>(sh);
            int rx = 0, ry = 0, rs = 0;
            computePreviewCropStageRect(rx, ry, rs);
            const float x0 = static_cast<float>(stageRect.x + rx);
            const float y0 = static_cast<float>(stageRect.y + ry);
            const float s = static_cast<float>(rs);
            const float x1 = x0 + s;
            const float y1 = y0 + s;
            devOverlay.begin(fsw, fsh);
            // Darken outside the 1:1 capture square
            constexpr float kScrimA = 0.56f;
            if (y0 > 0.0f) devOverlay.addRectFilled(0.0f, 0.0f, fsw, y0, 0.02f, 0.04f, 0.07f, kScrimA);
            if (y1 < fsh) devOverlay.addRectFilled(0.0f, y1, fsw, fsh - y1, 0.02f, 0.04f, 0.07f, kScrimA);
            if (x0 > 0.0f) devOverlay.addRectFilled(0.0f, y0, x0, s, 0.02f, 0.04f, 0.07f, kScrimA);
            if (x1 < fsw) devOverlay.addRectFilled(x1, y0, fsw - x1, s, 0.02f, 0.04f, 0.07f, kScrimA);
            // Rule-of-thirds guides inside crop box
            const float t1x = x0 + s / 3.0f;
            const float t2x = x0 + (2.0f * s) / 3.0f;
            const float t1y = y0 + s / 3.0f;
            const float t2y = y0 + (2.0f * s) / 3.0f;
            devOverlay.addLine(t1x, y0, t1x, y1, 1.0f, 1.0f, 1.0f, 1.0f, 0.22f);
            devOverlay.addLine(t2x, y0, t2x, y1, 1.0f, 1.0f, 1.0f, 1.0f, 0.22f);
            devOverlay.addLine(x0, t1y, x1, t1y, 1.0f, 1.0f, 1.0f, 1.0f, 0.22f);
            devOverlay.addLine(x0, t2y, x1, t2y, 1.0f, 1.0f, 1.0f, 1.0f, 0.22f);
            // Outer 1:1 frame border (coral-red while recording, cyan otherwise)
            const bool isRec = (previewCapState == PreviewCapState::Recording);
            const float br = isRec ? 0.96f : 0.22f;
            const float bg = isRec ? 0.25f : 0.74f;
            const float bb = isRec ? 0.37f : 0.97f;
            devOverlay.addRectOutline(x0, y0, s, s, 2.2f, br, bg, bb, 0.96f);
            // 4 corner resize handles
            const float corners[4][2] = {{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
            for (int c = 0; c < 4; ++c) {
                devOverlay.addRectFilled(corners[c][0] - 5.0f, corners[c][1] - 5.0f, 10.0f, 10.0f, 0.05f, 0.08f, 0.13f, 0.96f);
                devOverlay.addRectOutline(corners[c][0] - 5.0f, corners[c][1] - 5.0f, 10.0f, 10.0f, 1.6f, br, bg, bb, 1.0f);
            }
            devOverlay.draw(cmd, swapTex, fsw, fsh);
        }
        if (loaded && !previewCropActive) {
            const float rawAlpha = std::clamp(touchPhysics.subtitleAlpha(), 0.0f, 1.0f);
            const auto& fullSubLines = touchPhysics.displayedSubtitles();
            const bool hasRealSub = !fullSubLines.empty() && rawAlpha > 0.001f;
            const bool hasPreviewBubble = !hasRealSub && subtitleDisplayMode == "bubble" &&
                                          character.config().defaultSubtitleStyle.show &&
                                          bubblePreviewFade > 0.001f;
            if (hasRealSub || hasPreviewBubble) {
                const float fsw = static_cast<float>(sw);
                const float fsh = static_cast<float>(sh);
                if (subtitleDisplayMode == "bubble" && character.config().defaultSubtitleStyle.show) {
                    const std::string bubbleText = hasRealSub
                                                       ? fullSubLines.back().full
                                                       : (lastBubbleText.empty() ? std::string("Bubble position preview") : lastBubbleText);
                    const float alphaSrc = hasRealSub ? rawAlpha : bubblePreviewFade;
                    if (!bubbleText.empty() && alphaSrc > 0.001f) {
                        const float easedAlpha = alphaSrc * alphaSrc * (3.0f - 2.0f * alphaSrc);
                        const float dpiScale = std::clamp(fsh / 1080.0f, 0.75f, 2.0f);
                        const auto anchor = character.computeSpeechBubbleAnchor(
                            dpiScale, bubbleTailMode, bubbleOffsetX, bubbleOffsetY);
                        if (anchor.valid) {
                            SpeechBubbleStyle bStyle;
                            bStyle.speaker = !character.config().displayName.empty()
                                                 ? character.config().displayName
                                                 : character.config().sid;
                            bStyle.style = "comic";
                            bStyle.tailSide = anchor.tailSide;
                            bStyle.isPlana = false;
                            bStyle.themeIsPlana = false;
                            bStyle.isCloseUp = false;
                            bStyle.dpiScale = dpiScale;
                            bStyle.viewportW = fsw;
                            subtitleRenderer.drawSpeechBubble(cmd, swapTex, fsw, fsh,
                                                              bubbleText, anchor.x, anchor.y,
                                                              easedAlpha, bStyle);
                            logErrStep("subtitleRenderer.drawSpeechBubble");
                        }
                    }
                } else if (hasRealSub) {
                    const auto lines = touchPhysics.displayedSubtitleStrings();
                    if (!lines.empty()) {
                        subtitleRenderer.draw(cmd, swapTex, fsw, fsh,
                                              lines, rawAlpha,
                                              character.config().defaultSubtitleStyle);
                        logErrStep("subtitleRenderer.draw");
                    }
                }
            }
        }
        if (showFps && !hudText.empty() && !previewCropActive) {
            subtitleRenderer.drawCornerHud(cmd, swapTex, static_cast<float>(sw), static_cast<float>(sh), hudText);
            logErrStep("subtitleRenderer.drawCornerHud");
        }

        bool subOk = false;
        if (didCaptureFrame) {
            SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
            subOk = (fence != nullptr);
            if (fence) {
                SDL_WaitForGPUFences(gpu.device(), true, &fence, 1);
                SDL_ReleaseGPUFence(gpu.device(), fence);
                void* mapped = SDL_MapGPUTransferBuffer(gpu.device(), previewReadbackBuf, false);
                if (mapped) {
                    const SDL_GPUTextureFormat fmt = gpu.swapchainFormat();
                    const bool isBgra = (fmt == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ||
                                         fmt == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB);
                    const size_t totalPx = static_cast<size_t>(capCropS) * static_cast<size_t>(capCropS);
                    std::vector<uint8_t> rgbaTmp;
                    const uint8_t* srcPtr = static_cast<const uint8_t*>(mapped);
                    if (isBgra) {
                        rgbaTmp.resize(totalPx * 4u);
                        for (size_t i = 0; i < totalPx; ++i) {
                            rgbaTmp[i * 4u + 0u] = srcPtr[i * 4u + 2u];
                            rgbaTmp[i * 4u + 1u] = srcPtr[i * 4u + 1u];
                            rgbaTmp[i * 4u + 2u] = srcPtr[i * 4u + 0u];
                            rgbaTmp[i * 4u + 3u] = 255u;
                        }
                        srcPtr = rgbaTmp.data();
                    }
                    const int targetDim = previewCapAnimated ? ((previewCapTargetFps <= 18) ? 448 : 320) : 512;
                    ba::preview::RgbaFrame frame = ba::preview::downscaleSquareRgba(
                        srcPtr, capCropS, capCropS, capCropS * 4, targetDim);
                    SDL_UnmapGPUTransferBuffer(gpu.device(), previewReadbackBuf);
                    previewCapFrames.push_back(std::move(frame));
                    previewCapCapturedFrames = static_cast<int>(previewCapFrames.size());
                    if (previewCapCapturedFrames >= previewCapTargetFrames) {
                        startPreviewEncodeAsync();
                    }
                }
            }
        } else {
            subOk = gpu.submit(cmd);
        }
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
                activeIpc ? activeIpc->pipeNameUtf8().c_str() : "",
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

        const auto now = std::chrono::steady_clock::now();
        const float dt = std::chrono::duration<float>(now - prevTime).count();
        prevTime = now;

        if (state.paused) {
            if (state.needsRedraw) {
                state.needsRedraw = false;
                state.stepAndRender(0.0f, "");
            }
            HANDLE wake = ownedPipe.wakeEvent();
            if (wake) {
                MsgWaitForMultipleObjectsEx(1, &wake, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            } else {
                MsgWaitForMultipleObjectsEx(0, nullptr, 100, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
            }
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
                const auto remNs = std::chrono::duration_cast<std::chrono::nanoseconds>(targetDur - frameDur).count();
                if (remNs > 0) SDL_DelayPrecise(static_cast<Uint64>(remNs));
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
    if (opt.wallpaperMode && !opt.studioViewport) {
        return runGpuWallpaperMode(opt);
    }
#endif

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "[GpuRunner] SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_ClearError();

    if (opt.studioViewport) {
        SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
    }

    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
    if ((opt.wallpaperMode && !opt.studioViewport && !opt.smokeTest) ||
        (opt.studioViewport && opt.parentHwnd != 0)) {
        flags |= SDL_WINDOW_BORDERLESS;
    }
    if (opt.studioViewport && opt.parentHwnd != 0) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    const char* winTitle = opt.smokeTest
        ? "BA-L2D — SDL3 GPU Vulkan Smoke Test"
        : (opt.studioViewport ? "BA-L2D Studio — Native GPU Viewport" : "BA-L2D — SDL3 GPU Player (Vulkan)");
    SDL_Window* window = nullptr;
#if !defined(_WIN32) && defined(BA_HAVE_WLR_LAYER_SHELL)
    const char* videoDriver = SDL_GetCurrentVideoDriver();
    const bool useWaylandLayerShell =
        opt.wallpaperMode && !opt.studioViewport && !opt.smokeTest &&
        videoDriver && std::strcmp(videoDriver, "wayland") == 0;
    if (useWaylandLayerShell) {
        SDL_PropertiesID winProps = SDL_CreateProperties();
        SDL_SetStringProperty(winProps, SDL_PROP_WINDOW_CREATE_TITLE_STRING, winTitle);
        SDL_SetNumberProperty(winProps, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, opt.width);
        SDL_SetNumberProperty(winProps, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, opt.height);
        SDL_SetBooleanProperty(winProps, SDL_PROP_WINDOW_CREATE_BORDERLESS_BOOLEAN, true);
        SDL_SetBooleanProperty(winProps, SDL_PROP_WINDOW_CREATE_HIGH_PIXEL_DENSITY_BOOLEAN, true);
        SDL_SetBooleanProperty(winProps, SDL_PROP_WINDOW_CREATE_WAYLAND_SURFACE_ROLE_CUSTOM_BOOLEAN, true);
        window = SDL_CreateWindowWithProperties(winProps);
        SDL_DestroyProperties(winProps);
    }
#endif
    if (!window) {
        window = SDL_CreateWindow(winTitle, opt.width, opt.height, flags);
    }
    if (!window) {
        std::fprintf(stderr, "[GpuRunner] SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    uint64_t embeddedHwnd = 0;
#ifdef _WIN32
    static WNDPROC s_origStudioViewportProc = nullptr;
    auto studioWheelSubclassProc = [](HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) -> LRESULT {
        if (msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) {
            const short delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (delta != 0) {
                SDL_Event wev{};
                wev.type = SDL_EVENT_MOUSE_WHEEL;
                const float steps = static_cast<float>(delta) / static_cast<float>(WHEEL_DELTA);
                wev.wheel.x = (msg == WM_MOUSEHWHEEL) ? steps : 0.0f;
                wev.wheel.y = (msg == WM_MOUSEWHEEL) ? steps : 0.0f;
                wev.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
                SDL_PushEvent(&wev);
            }
            return 0;
        }
        return s_origStudioViewportProc ? CallWindowProcW(s_origStudioViewportProc, hwnd, msg, wp, lp)
                                        : DefWindowProcW(hwnd, msg, wp, lp);
    };
    HWND subclassedChildHwnd = nullptr;
    if (opt.studioViewport && opt.parentHwnd != 0) {
        HWND childHwnd = static_cast<HWND>(SDL_GetPointerProperty(
            SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
        HWND parent = reinterpret_cast<HWND>(static_cast<uintptr_t>(opt.parentHwnd));
        if (childHwnd && parent && IsWindow(parent)) {
            LONG_PTR style = GetWindowLongPtrW(childHwnd, GWL_STYLE);
            style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_VISIBLE);
            style |= (WS_CHILD | WS_CLIPSIBLINGS);
            SetWindowLongPtrW(childHwnd, GWL_STYLE, style);
            SetParent(childHwnd, parent);
            SetWindowPos(childHwnd, HWND_TOP, opt.viewportX, opt.viewportY, opt.width, opt.height,
                         SWP_NOACTIVATE | SWP_FRAMECHANGED | SWP_HIDEWINDOW);
            WNDPROC thunk = static_cast<WNDPROC>(studioWheelSubclassProc);
            s_origStudioViewportProc = reinterpret_cast<WNDPROC>(
                SetWindowLongPtrW(childHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(thunk)));
            subclassedChildHwnd = childHwnd;
            embeddedHwnd = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(childHwnd));
        }
    }
#endif

#ifndef _WIN32
    LinuxWallpaperHost linuxHost;
    if (opt.wallpaperMode && !opt.studioViewport && !opt.smokeTest) {
        linuxHost.attach(window);
    }
#endif

    int pixelW = opt.width;
    int pixelH = opt.height;
    SDL_GetWindowSizeInPixels(window, &pixelW, &pixelH);

    GpuRuntimeState state;
    state.sdlWindow = window;
    state.embeddedHwnd = embeddedHwnd;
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

    if (activeIpc) {
        std::printf("{\"event\":\"ready\",\"pipe\":\"%s\",\"loaded\":%s,\"backend\":\"%s\"}\n",
                    activeIpc->pipeNameUtf8().c_str(),
                    state.loaded ? "true" : "false",
                    state.gpu.backendName());
        std::fflush(stdout);
    }

    // Windowed / Linux wallpaper interactive loop
    PerfMonitor perf;
    auto prevTime = std::chrono::steady_clock::now();
    bool running = true;
    bool leftDown = false;
    bool windowOccluded = false;

    while (running) {
        SDL_Event ev{};
        while (SDL_PollEvent(&ev)) {
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_WINDOW_MINIMIZED:
            case SDL_EVENT_WINDOW_HIDDEN:
            case SDL_EVENT_WINDOW_OCCLUDED:
                if (!opt.wallpaperMode) windowOccluded = true;
                break;
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_SHOWN:
            case SDL_EVENT_WINDOW_EXPOSED:
                windowOccluded = false;
                state.needsRedraw = true;
                break;
            case SDL_EVENT_KEY_DOWN:
                if (ev.key.key == SDLK_ESCAPE && !opt.wallpaperMode && !opt.studioViewport) running = false;
                if (opt.studioViewport && state.loaded && state.vfxBrushActive && !state.vfxEditMode.empty()) {
                    if (ev.key.key == SDLK_LEFTBRACKET || ev.key.key == SDLK_RIGHTBRACKET) {
                        const float step = (ev.key.key == SDLK_RIGHTBRACKET) ? 2.0f : -2.0f;
                        state.vfxBrushRadius = std::clamp(state.vfxBrushRadius + step, 1.0f, 45.0f);
                        ++state.vfxRev;
                        state.needsRedraw = true;
                    }
                }
                break;
            case SDL_EVENT_MOUSE_WHEEL: {
                if (opt.studioViewport && state.loaded && std::abs(ev.wheel.y) > 0.0f) {
                    const SDL_Keymod mods = SDL_GetModState();
                    bool ctrl = (mods & SDL_KMOD_CTRL) != 0;
#ifdef _WIN32
                    if (!ctrl && (GetKeyState(VK_CONTROL) & 0x8000) != 0) ctrl = true;
#endif
                    if (ctrl) {
                        const float curZ = state.character.devCanvasZoom();
                        const float nextZ = std::clamp(curZ + (ev.wheel.y > 0.0f ? 0.05f : -0.05f), 0.25f, 2.0f);
                        state.character.setDevCanvasZoom(nextZ);
                        state.vfxLayers.debugViewScale = nextZ;
                        state.needsRedraw = true;
                    } else if (state.previewCropActive) {
                        state.handlePreviewCropWheel(ev.wheel.y);
                    } else if (state.vfxBrushActive && !state.vfxEditMode.empty()) {
                        const float step = (ev.wheel.y > 0.0f) ? 2.0f : -2.0f;
                        state.vfxBrushRadius = std::clamp(state.vfxBrushRadius + step, 1.0f, 45.0f);
                        state.needsRedraw = true;
                    }
                }
                break;
            }
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_RESIZED: {
                int pw = 0, ph = 0;
                SDL_GetWindowSizeInPixels(window, &pw, &ph);
                if (pw > 0 && ph > 0) {
                    state.handleResize(static_cast<uint32_t>(pw), static_cast<uint32_t>(ph));
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                int winW = 1, winH = 1;
                SDL_GetWindowSize(window, &winW, &winH);
                const float px = ev.button.x * (static_cast<float>(state.width) / static_cast<float>(std::max(1, winW)));
                const float py = ev.button.y * (static_cast<float>(state.height) / static_cast<float>(std::max(1, winH)));
                const float sx = px - static_cast<float>(state.stageRect.x);
                const float sy = py - static_cast<float>(state.stageRect.y);
                const bool inStage = (sx >= 0.0f && sy >= 0.0f &&
                                      sx <= static_cast<float>(state.stageRect.w) &&
                                      sy <= static_cast<float>(state.stageRect.h));

                if (opt.studioViewport && state.loaded &&
                    (ev.button.button == SDL_BUTTON_LEFT || ev.button.button == SDL_BUTTON_RIGHT)) {
                    // 0. 1:1 Preview Capture Crop Box
                    if (state.previewCropActive) {
                        if (ev.button.button == SDL_BUTTON_LEFT) {
                            state.handlePreviewCropPointerDown(px, py);
                        }
                        break;
                    }
                    // 1. VFX Mask Brush
                    if (state.vfxBrushActive && !state.vfxEditMode.empty() && inStage) {
                        state.vfxCursorStageX = sx;
                        state.vfxCursorStageY = sy;
                        state.vfxPainting = true;
                        state.vfxPaintErase = (ev.button.button == SDL_BUTTON_RIGHT) ? true : state.vfxBrushErase;
                        state.paintVfxMaskAtStage(sx, sy, state.vfxPaintErase);
                        break;
                    }
                    // 2. Bokeh Manual Point placement
                    if (state.vfxManualMode && state.vfxEditMode == "bokeh" && inStage) {
                        state.vfxCursorStageX = sx;
                        state.vfxCursorStageY = sy;
                        const float stageW = std::max(1.0f, static_cast<float>(state.stageRect.w));
                        const float stageH = std::max(1.0f, static_cast<float>(state.stageRect.h));
                        const MaskLagOffset lag = state.character.maskLagOffset();
                        const float l2dScale = state.character.cameraConfig().l2dScale;
                        if (ev.button.button == SDL_BUTTON_LEFT) {
                            float nx = 0.5f, ny = 0.5f;
                            state.vfxLayers.screenToBokehManualNorm(state.vfxManualLayer, state.vfxEditPhase,
                                                                    sx, sy, stageW, stageH, lag, l2dScale, nx, ny);
                            state.vfxLayers.addBokehManualPoint(state.vfxManualLayer, state.vfxEditPhase, nx, ny);
                        } else {
                            state.vfxLayers.deleteNearestBokehManualPoint(state.vfxManualLayer, state.vfxEditPhase,
                                                                          sx, sy, stageW, stageH, lag, l2dScale);
                        }
                        ++state.vfxRev;
                        state.needsRedraw = true;
                        break;
                    }
                    // 3. Interactive Hitbox Edit Mode
                    if (ev.button.button == SDL_BUTTON_LEFT && state.hitboxEditMode) {
                        if (state.handleHitboxPointerDown(px, py)) break;
                    }
                }

                if (ev.button.button == SDL_BUTTON_LEFT) {
                    if (opt.studioViewport && state.loaded && state.showBonesOverlay) {
                        std::string bestBone = state.findNearestBoneAt(px, py);
                        if (!bestBone.empty()) {
                            state.selectedBone = std::move(bestBone);
                            state.needsRedraw = true;
                        }
                    }
                    if (!state.paused && !state.character.isPureMode()) {
                        leftDown = true;
                        state.clickFx.onPointerDown(px, py, 1);
                        if (state.loaded) state.touchPhysics.onPointerDown(sx, sy, state.character, state.audio);
                    }
                }
                break;
            }
            case SDL_EVENT_MOUSE_MOTION: {
                int winW = 1, winH = 1;
                SDL_GetWindowSize(window, &winW, &winH);
                const float px = ev.motion.x * (static_cast<float>(state.width) / static_cast<float>(std::max(1, winW)));
                const float py = ev.motion.y * (static_cast<float>(state.height) / static_cast<float>(std::max(1, winH)));
                const float sx = px - static_cast<float>(state.stageRect.x);
                const float sy = py - static_cast<float>(state.stageRect.y);

                if (opt.studioViewport && state.loaded) {
                    if (state.previewCropDrag.active) {
                        state.handlePreviewCropPointerMove(px, py);
                        break;
                    }
                    if (!state.vfxEditMode.empty() && (state.vfxBrushActive || state.vfxManualMode)) {
                        state.vfxCursorStageX = sx;
                        state.vfxCursorStageY = sy;
                        state.needsRedraw = true;
                        if (state.vfxPainting) {
                            state.paintVfxMaskAtStage(sx, sy, state.vfxPaintErase);
                            break;
                        }
                    }
                    if (state.hitboxDrag.active) {
                        state.handleHitboxPointerMove(px, py);
                        break;
                    }
                    if (state.showBonesOverlay) {
                        std::string bestBone = state.findNearestBoneAt(px, py);
                        if (bestBone != state.hoveredBone) {
                            state.hoveredBone = std::move(bestBone);
                            state.needsRedraw = true;
                        }
                    }
                }
                if (state.paused || state.character.isPureMode()) break;
                if (leftDown) state.clickFx.onPointerMove(px, py, 1);
                if (state.loaded && state.stageRect.w > 0 && state.stageRect.h > 0) {
                    state.character.setParallaxPointer(
                        std::clamp((sx / static_cast<float>(state.stageRect.w)) * 2.0f - 1.0f, -1.0f, 1.0f),
                        std::clamp((sy / static_cast<float>(state.stageRect.h)) * 2.0f - 1.0f, -1.0f, 1.0f));
                    state.touchPhysics.onPointerMove(sx, sy, state.character, state.audio);
                }
                break;
            }
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (ev.button.button == SDL_BUTTON_LEFT && state.handlePreviewCropPointerUp()) {
                    break;
                }
                if (state.vfxPainting && (ev.button.button == SDL_BUTTON_LEFT || ev.button.button == SDL_BUTTON_RIGHT)) {
                    state.vfxPainting = false;
                    if (state.vfxEditMode == "bokeh") state.vfxLayers.rebuildBokehPools();
                    else if (state.vfxEditMode == "glitter") state.vfxLayers.rebuildGlitterPools();
                    ++state.vfxRev;
                    state.needsRedraw = true;
                    break;
                }
                if (ev.button.button == SDL_BUTTON_LEFT && state.handleHitboxPointerUp()) {
                    break;
                }
                if (ev.button.button == SDL_BUTTON_LEFT) {
                    leftDown = false;
                    state.clickFx.onPointerUp(1);
                    if (state.loaded) state.touchPhysics.onPointerUp(state.character);
                }
                break;
            case SDL_EVENT_WINDOW_MOUSE_LEAVE:
                if (state.vfxCursorStageX >= 0.0f || state.vfxCursorStageY >= 0.0f) {
                    state.vfxCursorStageX = -1.0f;
                    state.vfxCursorStageY = -1.0f;
                    state.needsRedraw = true;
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

        if (state.paused || windowOccluded) {
            if (!windowOccluded && state.needsRedraw) {
                state.needsRedraw = false;
                state.stepAndRender(0.0f, "");
            } else {
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            continue;
        }
        state.needsRedraw = false;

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
                const auto remNs = std::chrono::duration_cast<std::chrono::nanoseconds>(targetDur - frameDur).count();
                if (remNs > 0) SDL_DelayPrecise(static_cast<Uint64>(remNs));
            }
        }
    }

    ownedIpc.stop();
    state.shutdownAll();
#ifdef _WIN32
    if (subclassedChildHwnd && s_origStudioViewportProc) {
        SetWindowLongPtrW(subclassedChildHwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(s_origStudioViewportProc));
        s_origStudioViewportProc = nullptr;
    }
#else
    linuxHost.shutdown();
#endif
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

} // namespace ba
