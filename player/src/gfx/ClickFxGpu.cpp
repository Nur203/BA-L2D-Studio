// Adapted from CialloKing/ba-click-fx-desktop (GPL-2.0).
// Embeds authentic native C++20 simulation, ring/trail meshes, LZ4-packed
// textures, and Unity Bloom SPIR-V pipeline onto our SDL3 GPU backbuffer.

#include "EmbeddedSpirvShaders.h"
#include "gfx/ClickFxGpu.h"
#include "gfx/GpuContext.h"

#include "bafx/core/color_space.hpp"
#include "bafx/packed_fx_textures.hpp"

#include <SDL3/SDL_error.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>

namespace ba {

namespace {

constexpr size_t kInitialVertexCap = 4096;
constexpr float kBloomIntensity = 2.1f;
constexpr float kBloomThreshold = 1.0f;
constexpr float kBloomSoftKnee = 0.0f;
constexpr float kBloomClamp = 65472.0f;

struct alignas(16) ViewportCB {
    float viewportSize[2];
    float pad[2];
};

struct alignas(16) BloomCB {
    float sourceTexelSize[2];
    float sampleScale;
    float exposureGain;
    float threshold;
    float knee;
    float clampValue;
    float bloomEnabled;
};
static_assert(sizeof(BloomCB) == 32);

SDL_GPUColorTargetBlendState sourceOverBlend() {
    SDL_GPUColorTargetBlendState bs{};
    bs.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    bs.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    bs.color_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    bs.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    bs.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                        | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    bs.enable_blend = true;
    return bs;
}

SDL_GPUColorTargetBlendState additiveBlend() {
    SDL_GPUColorTargetBlendState bs{};
    bs.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    bs.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    bs.color_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    bs.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    bs.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                        | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    bs.enable_blend = true;
    return bs;
}

SDL_GPUColorTargetBlendState overwriteBlend() {
    SDL_GPUColorTargetBlendState bs{};
    bs.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                        | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    bs.enable_blend = false;
    return bs;
}

} // namespace

ClickFxGpu::ClickFxGpu() : m_runtime(20260716u) {
    if (auto t = bafx::core::createRelativeOklchTheme("#4ca7ff")) {
        m_theme = *t;
    }
    syncLayerVisibility();
}

ClickFxGpu::~ClickFxGpu() {
    shutdown();
}

bool ClickFxGpu::init(SDL_GPUDevice* device,
                      SDL_GPUTextureFormat backbufferFormat,
                      uint32_t width,
                      uint32_t height) {
    shutdown();
    if (!device || backbufferFormat == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
    m_device = device;
    m_backbufferFormat = backbufferFormat;
    m_width = std::clamp(width > 0 ? width : 1280u, 1u, 8192u);
    m_height = std::clamp(height > 0 ? height : 720u, 1u, 8192u);

    const SDL_GPUTextureUsageFlags rtUsage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    if (SDL_GPUTextureSupportsFormat(m_device, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
                                     SDL_GPU_TEXTURETYPE_2D, rtUsage)) {
        m_rtFormat = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    } else {
        m_rtFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    }

    if (!createPipelines() || !createSamplers() || !loadPackedTextures()) {
        shutdown();
        return false;
    }
    updateBloomPlan();

    const uint32_t initialBytes = static_cast<uint32_t>(kInitialVertexCap * sizeof(bafx::fx::geometry::SpriteVertex));
    if (!ensureVertexBuffer(initialBytes)) {
        shutdown();
        return false;
    }

    m_frameVerts.reserve(kInitialVertexCap);
    m_batches.reserve(16);
    m_simTime = bafx::fx::SimulationTime{0};
    return true;
}

void ClickFxGpu::shutdown() {
    clear();
    releaseTargets();

    if (m_device) {
        if (m_texTrail) SDL_ReleaseGPUTexture(m_device, m_texTrail);
        if (m_texTriangle) SDL_ReleaseGPUTexture(m_device, m_texTriangle);
        if (m_texRing) SDL_ReleaseGPUTexture(m_device, m_texRing);
        if (m_texCircle) SDL_ReleaseGPUTexture(m_device, m_texCircle);
        if (m_samplerRepeat) SDL_ReleaseGPUSampler(m_device, m_samplerRepeat);
        if (m_samplerClamp) SDL_ReleaseGPUSampler(m_device, m_samplerClamp);
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        if (m_vb) SDL_ReleaseGPUBuffer(m_device, m_vb);
        if (m_pipeFinal) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeFinal);
        if (m_pipeUp) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeUp);
        if (m_pipeDown) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeDown);
        if (m_pipePrefilter) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipePrefilter);
        if (m_pipeTrail) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeTrail);
        if (m_pipeAdditive) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeAdditive);
        if (m_pipeDissolve) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeDissolve);
        if (m_pipeCross) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeCross);
    }

    m_texTrail = nullptr;
    m_texTriangle = nullptr;
    m_texRing = nullptr;
    m_texCircle = nullptr;
    m_samplerRepeat = nullptr;
    m_samplerClamp = nullptr;
    m_transferBuffer = nullptr;
    m_vb = nullptr;
    m_vbCapacityBytes = 0;
    m_transferCapacityBytes = 0;
    m_pipeFinal = nullptr;
    m_pipeUp = nullptr;
    m_pipeDown = nullptr;
    m_pipePrefilter = nullptr;
    m_pipeTrail = nullptr;
    m_pipeAdditive = nullptr;
    m_pipeDissolve = nullptr;
    m_pipeCross = nullptr;
    m_backbufferFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_rtFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_device = nullptr;
    m_width = 0;
    m_height = 0;
    m_frameVerts.clear();
    m_batches.clear();
}

void ClickFxGpu::resize(uint32_t width, uint32_t height) {
    if (!m_device || width == 0 || height == 0) return;
    width = std::clamp(width, 1u, 8192u);
    height = std::clamp(height, 1u, 8192u);
    if (width == m_width && height == m_height) return;
    m_width = width;
    m_height = height;
    if (m_targetsAllocated) {
        allocateTargets();
    } else {
        updateBloomPlan();
    }
}

void ClickFxGpu::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) {
        clear();
        releaseTargets();
    }
}

void ClickFxGpu::setClickEnabled(bool enabled) {
    if (m_clickEnabled == enabled) return;
    m_clickEnabled = enabled;
    syncLayerVisibility();
}

void ClickFxGpu::setTrailEnabled(bool enabled) {
    if (m_trailEnabled == enabled) return;
    m_trailEnabled = enabled;
    syncLayerVisibility();
}

void ClickFxGpu::setEcoMode(bool eco) {
    if (m_ecoMode == eco) return;
    m_ecoMode = eco;
    if (m_device && m_width > 0 && m_height > 0) {
        if (m_targetsAllocated) {
            allocateTargets();
        } else {
            updateBloomPlan();
        }
    }
}

void ClickFxGpu::setPaused(bool paused) {
    m_paused = paused;
}

void ClickFxGpu::syncLayerVisibility() {
    bafx::fx::EffectLayerVisibility vis{};
    vis.centerDisk = m_clickEnabled;
    vis.dissolveRings = m_clickEnabled;
    vis.clickShards = m_clickEnabled;
    vis.trailShards = m_trailEnabled;
    vis.trail = m_trailEnabled;
    m_runtime.setLayerVisibility(vis);
}

bool ClickFxGpu::createPipelines() {
    SDL_GPUShader* vsSprite = createGpuShader(m_device, ba::spirv::kClickFxSpriteVertex, ba::dxil::kClickFxSpriteVertex,
                                              "SpriteVertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, "ClickFxGpu");
    SDL_GPUShader* vsFull = createGpuShader(m_device, ba::spirv::kClickFxFullscreenVertex, ba::dxil::kClickFxFullscreenVertex,
                                            "FullscreenVertex", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, "ClickFxGpu");
    SDL_GPUShader* psCross = createGpuShader(m_device, ba::spirv::kClickFxCrossPixel, ba::dxil::kClickFxCrossPixel,
                                             "CrossPixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "ClickFxGpu");
    SDL_GPUShader* psDissolve = createGpuShader(m_device, ba::spirv::kClickFxDissolvePixel, ba::dxil::kClickFxDissolvePixel,
                                                "DissolvePixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "ClickFxGpu");
    SDL_GPUShader* psAdd = createGpuShader(m_device, ba::spirv::kClickFxAdditivePixel, ba::dxil::kClickFxAdditivePixel,
                                           "AdditivePixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "ClickFxGpu");
    SDL_GPUShader* psTrail = createGpuShader(m_device, ba::spirv::kClickFxTrailPixel, ba::dxil::kClickFxTrailPixel,
                                             "TrailPixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "ClickFxGpu");
    SDL_GPUShader* psPre = createGpuShader(m_device, ba::spirv::kClickFxPrefilterPixel, ba::dxil::kClickFxPrefilterPixel,
                                           "PrefilterPixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, "ClickFxGpu");
    SDL_GPUShader* psDown = createGpuShader(m_device, ba::spirv::kClickFxDownsamplePixel, ba::dxil::kClickFxDownsamplePixel,
                                            "DownsamplePixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, "ClickFxGpu");
    SDL_GPUShader* psUp = createGpuShader(m_device, ba::spirv::kClickFxUpsamplePixel, ba::dxil::kClickFxUpsamplePixel,
                                          "UpsamplePixel", SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1, "ClickFxGpu");
    SDL_GPUShader* psFinal = createGpuShader(m_device, ba::spirv::kClickFxFinalPremulCompositePixel,
                                             ba::dxil::kClickFxFinalPremulCompositePixel,
                                             "FinalPremulCompositePixel",
                                             SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1, "ClickFxGpu");

    auto releaseShaders = [&]() {
        SDL_GPUShader* all[] = {vsSprite, vsFull, psCross, psDissolve, psAdd, psTrail, psPre, psDown, psUp, psFinal};
        for (auto* s : all) {
            if (s) SDL_ReleaseGPUShader(m_device, s);
        }
    };

    if (!vsSprite || !vsFull || !psCross || !psDissolve || !psAdd ||
        !psTrail || !psPre || !psDown || !psUp || !psFinal) {
        releaseShaders();
        return false;
    }

    using V = bafx::fx::geometry::SpriteVertex;
    const SDL_GPUVertexBufferDescription vbDesc{
        0,
        static_cast<Uint32>(sizeof(V)),
        SDL_GPU_VERTEXINPUTRATE_VERTEX,
        0
    };
    const SDL_GPUVertexAttribute attrs[8] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(V, position))},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(V, uv))},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(V, color))},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,  static_cast<Uint32>(offsetof(V, intensity))},
        {4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,  static_cast<Uint32>(offsetof(V, dissolveThreshold))},
        {5, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,  static_cast<Uint32>(offsetof(V, bloomEnabled))},
        {6, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,  static_cast<Uint32>(offsetof(V, coverageFactor))},
        {7, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT,  static_cast<Uint32>(offsetof(V, globalOpacity))},
    };

    auto buildPipe = [&](SDL_GPUShader* vsh,
                         SDL_GPUShader* fsh,
                         bool hasVertexInput,
                         SDL_GPUTextureFormat fmt,
                         const SDL_GPUColorTargetBlendState& blend) -> SDL_GPUGraphicsPipeline* {
        SDL_GPUColorTargetDescription colorDesc{};
        colorDesc.format = fmt;
        colorDesc.blend_state = blend;

        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vsh;
        pi.fragment_shader = fsh;
        if (hasVertexInput) {
            pi.vertex_input_state.vertex_buffer_descriptions = &vbDesc;
            pi.vertex_input_state.num_vertex_buffers = 1;
            pi.vertex_input_state.vertex_attributes = attrs;
            pi.vertex_input_state.num_vertex_attributes = 8;
        }
        pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.enable_depth_clip = true;
        pi.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
        pi.target_info.color_target_descriptions = &colorDesc;
        pi.target_info.num_color_targets = 1;

        SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(m_device, &pi);
        if (!pipe) {
            std::fprintf(stderr, "[ClickFxGpu] SDL_CreateGPUGraphicsPipeline failed: %s\n", SDL_GetError());
        }
        return pipe;
    };

    const auto srcOver = sourceOverBlend();
    const auto add = additiveBlend();
    const auto overwrite = overwriteBlend();

    m_pipeCross = buildPipe(vsSprite, psCross, true, m_rtFormat, srcOver);
    m_pipeDissolve = buildPipe(vsSprite, psDissolve, true, m_rtFormat, add);
    m_pipeAdditive = buildPipe(vsSprite, psAdd, true, m_rtFormat, add);
    m_pipeTrail = buildPipe(vsSprite, psTrail, true, m_rtFormat, add);

    m_pipePrefilter = buildPipe(vsFull, psPre, false, m_rtFormat, overwrite);
    m_pipeDown = buildPipe(vsFull, psDown, false, m_rtFormat, overwrite);
    m_pipeUp = buildPipe(vsFull, psUp, false, m_rtFormat, overwrite);
    m_pipeFinal = buildPipe(vsFull, psFinal, false, m_backbufferFormat, srcOver);

    releaseShaders();
    return m_pipeCross && m_pipeDissolve && m_pipeAdditive && m_pipeTrail &&
           m_pipePrefilter && m_pipeDown && m_pipeUp && m_pipeFinal;
}

bool ClickFxGpu::createSamplers() {
    SDL_GPUSamplerCreateInfo sd{};
    sd.min_filter = SDL_GPU_FILTER_LINEAR;
    sd.mag_filter = SDL_GPU_FILTER_LINEAR;
    sd.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sd.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sd.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sd.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    m_samplerClamp = SDL_CreateGPUSampler(m_device, &sd);
    if (!m_samplerClamp) return false;

    sd.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sd.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    sd.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    m_samplerRepeat = SDL_CreateGPUSampler(m_device, &sd);
    return m_samplerRepeat != nullptr;
}

bool ClickFxGpu::loadPackedTextures() {
    using Id = bafx::windows::PackedFxTextureId;
    using DecodedImg = decltype(bafx::windows::decodePackedFxTexture(Id::CenterDisk));
    struct Entry {
        Id id;
        SDL_GPUTexture** outTex;
        DecodedImg img{};
        uint32_t offset = 0;
        uint32_t byteSize = 0;
    };

    std::array<Entry, 4> entries{{
        {Id::CenterDisk, &m_texCircle},
        {Id::DissolveRing, &m_texRing},
        {Id::TriangleAtlas, &m_texTriangle},
        {Id::Trail, &m_texTrail},
    }};

    uint32_t totalBytes = 0;
    for (auto& e : entries) {
        e.img = bafx::windows::decodePackedFxTexture(e.id);
        if (!e.img.pixels || e.img.width == 0 || e.img.height == 0 || e.img.rowPitch < e.img.width * 4u) {
            return false;
        }
        const uint64_t sz64 = static_cast<uint64_t>(e.img.rowPitch) * static_cast<uint64_t>(e.img.height);
        if (sz64 > std::numeric_limits<uint32_t>::max()) return false;
        e.offset = totalBytes;
        e.byteSize = static_cast<uint32_t>(sz64);
        if (totalBytes > std::numeric_limits<uint32_t>::max() - e.byteSize) return false;
        totalBytes += e.byteSize;
    }

    for (auto& e : entries) {
        SDL_GPUTextureCreateInfo td{};
        td.type = SDL_GPU_TEXTURETYPE_2D;
        td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
        td.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        td.width = e.img.width;
        td.height = e.img.height;
        td.layer_count_or_depth = 1;
        td.num_levels = 1;
        td.sample_count = SDL_GPU_SAMPLECOUNT_1;
        *e.outTex = SDL_CreateGPUTexture(m_device, &td);
        if (!*e.outTex) return false;
    }

    SDL_GPUTransferBufferCreateInfo tbInfo{};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = totalBytes;
    SDL_GPUTransferBuffer* staging = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
    if (!staging) return false;

    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(m_device, staging, false));
    if (!mapped) {
        SDL_ReleaseGPUTransferBuffer(m_device, staging);
        return false;
    }
    for (const auto& e : entries) {
        std::memcpy(mapped + e.offset, e.img.pixels.get(), e.byteSize);
    }
    SDL_UnmapGPUTransferBuffer(m_device, staging);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m_device);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(m_device, staging);
        return false;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) {
        SDL_CancelGPUCommandBuffer(cmd);
        SDL_ReleaseGPUTransferBuffer(m_device, staging);
        return false;
    }

    for (const auto& e : entries) {
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = staging;
        src.offset = e.offset;
        src.pixels_per_row = e.img.rowPitch / 4u;
        src.rows_per_layer = e.img.height;

        SDL_GPUTextureRegion dst{};
        dst.texture = *e.outTex;
        dst.w = e.img.width;
        dst.h = e.img.height;
        dst.d = 1;

        SDL_UploadToGPUTexture(copyPass, &src, &dst, false);
    }
    SDL_EndGPUCopyPass(copyPass);

    const bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(m_device, staging);
    return submitted;
}

bool ClickFxGpu::ensureVertexBuffer(uint32_t byteSize) {
    if (byteSize > m_vbCapacityBytes) {
        const uint32_t prevCap = m_vbCapacityBytes;
        if (m_vb) SDL_ReleaseGPUBuffer(m_device, m_vb);
        m_vb = nullptr;
        m_vbCapacityBytes = 0;

        const uint32_t doubled = (prevCap <= std::numeric_limits<uint32_t>::max() / 2u) ? (prevCap * 2u) : byteSize;
        const uint32_t newCap = std::max(byteSize, doubled);
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        info.size = newCap;
        m_vb = SDL_CreateGPUBuffer(m_device, &info);
        if (!m_vb) return false;
        m_vbCapacityBytes = newCap;
    }

    if (byteSize > m_transferCapacityBytes) {
        const uint32_t prevCap = m_transferCapacityBytes;
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        m_transferBuffer = nullptr;
        m_transferCapacityBytes = 0;

        const uint32_t doubled = (prevCap <= std::numeric_limits<uint32_t>::max() / 2u) ? (prevCap * 2u) : byteSize;
        const uint32_t newCap = std::max(byteSize, doubled);
        SDL_GPUTransferBufferCreateInfo tbInfo{};
        tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbInfo.size = newCap;
        m_transferBuffer = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
        if (!m_transferBuffer) return false;
        m_transferCapacityBytes = newCap;
    }

    return true;
}

bool ClickFxGpu::uploadFrameVertices(SDL_GPUCommandBuffer* cmd) {
    if (m_frameVerts.empty()) return true;
    const size_t bytesSz = m_frameVerts.size() * sizeof(bafx::fx::geometry::SpriteVertex);
    if (bytesSz > std::numeric_limits<uint32_t>::max()) return false;
    const uint32_t bytes = static_cast<uint32_t>(bytesSz);

    if (!ensureVertexBuffer(bytes)) return false;

    void* mapped = SDL_MapGPUTransferBuffer(m_device, m_transferBuffer, true);
    if (!mapped) return false;
    std::memcpy(mapped, m_frameVerts.data(), bytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_transferBuffer);

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) return false;

    SDL_GPUTransferBufferLocation src{m_transferBuffer, 0};
    SDL_GPUBufferRegion dst{m_vb, 0, bytes};
    SDL_UploadToGPUBuffer(copyPass, &src, &dst, true);
    SDL_EndGPUCopyPass(copyPass);
    return true;
}

bool ClickFxGpu::createRt(RenderTarget& rt, uint32_t w, uint32_t h) {
    rt.width = std::max(1u, w);
    rt.height = std::max(1u, h);
    SDL_GPUTextureCreateInfo td{};
    td.type = SDL_GPU_TEXTURETYPE_2D;
    td.format = m_rtFormat;
    td.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    td.width = rt.width;
    td.height = rt.height;
    td.layer_count_or_depth = 1;
    td.num_levels = 1;
    td.sample_count = SDL_GPU_SAMPLECOUNT_1;
    rt.tex = SDL_CreateGPUTexture(m_device, &td);
    return rt.tex != nullptr;
}

void ClickFxGpu::updateBloomPlan() {
    m_bloomPlan = {};
    if (m_width == 0 || m_height == 0) return;
    const bafx::core::BloomExtent bloomSrc{
        static_cast<int32_t>(m_ecoMode ? std::max(1u, m_width / 2u) : m_width),
        static_cast<int32_t>(m_ecoMode ? std::max(1u, m_height / 2u) : m_height)};
    const auto planned = bafx::core::planUnityBloom(bloomSrc, {bloomDiffusion(), 0.0f, kBloomIntensity});
    if (planned.status == bafx::core::UnityBloomStatus::Ok && planned.plan.mipCount > 0) {
        m_bloomPlan = planned.plan;
    }
}

void ClickFxGpu::releaseTargets() {
    if (m_device) {
        for (auto& rt : m_bloomDown) {
            if (rt.tex) SDL_ReleaseGPUTexture(m_device, rt.tex);
        }
        for (auto& rt : m_bloomUp) {
            if (rt.tex) SDL_ReleaseGPUTexture(m_device, rt.tex);
        }
        if (m_directRt.tex) SDL_ReleaseGPUTexture(m_device, m_directRt.tex);
    }
    m_bloomDown.clear();
    m_bloomUp.clear();
    m_msaaSampleCount = 1;
    m_directRt = {};
    m_targetsAllocated = false;
}

bool ClickFxGpu::allocateTargets() {
    releaseTargets();
    if (!m_device || m_width == 0 || m_height == 0) return false;
    if (!createRt(m_directRt, m_width, m_height)) {
        releaseTargets();
        return false;
    }

    updateBloomPlan();
    if (m_bloomPlan.mipCount == 0) {
        releaseTargets();
        return false;
    }

    m_bloomDown.resize(m_bloomPlan.mipCount);
    m_bloomUp.resize(m_bloomPlan.mipCount > 1 ? (m_bloomPlan.mipCount - 1) : 0);
    for (size_t i = 0; i < m_bloomPlan.mipCount; ++i) {
        const auto ext = m_bloomPlan.mipChain[i];
        if (!createRt(m_bloomDown[i], static_cast<uint32_t>(ext.width), static_cast<uint32_t>(ext.height))) {
            releaseTargets();
            return false;
        }
        if (i < m_bloomUp.size()) {
            if (!createRt(m_bloomUp[i], static_cast<uint32_t>(ext.width), static_cast<uint32_t>(ext.height))) {
                releaseTargets();
                return false;
            }
        }
    }
    m_targetsAllocated = true;
    m_idleSeconds = 0.0f;
    return true;
}

void ClickFxGpu::advanceEventClock(double eventTimeSec) {
    if (eventTimeSec >= 0.0 && std::isfinite(eventTimeSec)) {
        if (m_lastEventTimeSec >= 0.0) {
            const double delta = std::clamp(eventTimeSec - m_lastEventTimeSec, 0.0, 0.05);
            if (delta > 0.0) {
                const auto stepNs = std::max<int64_t>(1, static_cast<int64_t>(std::llround(delta * 1e9)));
                m_simTime += bafx::fx::SimulationTime{stepNs};
            }
        }
        m_lastEventTimeSec = eventTimeSec;
    }
}

void ClickFxGpu::onPointerDown(float x, float y, uint32_t pointerId, double eventTimeSec) {
    if (!m_enabled || m_paused || (!m_clickEnabled && !m_trailEnabled)) return;
    if (!std::isfinite(x) || !std::isfinite(y) || m_width == 0 || m_height == 0) return;
    advanceEventClock(eventTimeSec);
    if (m_pointerHeld) {
        m_runtime.pointerUp(m_simTime);
    }
    m_pointerHeld = true;
    m_activePointerId = pointerId;
    m_hasSpline = true;
    m_splineLastRawX = x;
    m_splineLastRawY = y;
    m_splineLastMidX = x;
    m_splineLastMidY = y;
    m_runtime.pointerDown({x, y}, viewport(), m_simTime);
}

void ClickFxGpu::onPointerMove(float x, float y, uint32_t pointerId, double eventTimeSec) {
    if (!m_enabled || m_paused || !m_pointerHeld || pointerId != m_activePointerId) return;
    if (!std::isfinite(x) || !std::isfinite(y) || m_width == 0 || m_height == 0) return;

    const auto startTime = m_simTime;
    advanceEventClock(eventTimeSec);
    const auto endTime = m_simTime;

    if (!m_hasSpline) {
        m_hasSpline = true;
        m_splineLastRawX = x;
        m_splineLastRawY = y;
        m_splineLastMidX = x;
        m_splineLastMidY = y;
        m_runtime.pointerMove({x, y}, viewport(), m_simTime);
        return;
    }

    // Exact WebGL parity: quadratic Bezier midpoint spline (useBaClickFx.js)
    const float dx = x - m_splineLastRawX;
    const float dy = y - m_splineLastRawY;
    const float dist = std::hypot(dx, dy);
    if (dist < 1.5f) return;

    const float nextMidX = (m_splineLastRawX + x) * 0.5f;
    const float nextMidY = (m_splineLastRawY + y) * 0.5f;
    const float ax = m_splineLastMidX;
    const float ay = m_splineLastMidY;
    const float cx = m_splineLastRawX;
    const float cy = m_splineLastRawY;
    const float bx = nextMidX;
    const float by = nextMidY;

    const float segLen = std::hypot(cx - ax, cy - ay) + std::hypot(bx - cx, by - cy);
    const int steps = std::min(12, std::max(1, static_cast<int>(std::ceil(segLen / 8.0f))));
    const int64_t spanNs = std::max<int64_t>(0, (endTime - startTime).count());

    const auto vp = viewport();
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float inv = 1.0f - t;
        const float qx = inv * inv * ax + 2.0f * inv * t * cx + t * t * bx;
        const float qy = inv * inv * ay + 2.0f * inv * t * cy + t * t * by;
        const auto sampleTime = (spanNs > 0)
            ? (startTime + bafx::fx::SimulationTime{(spanNs * i) / steps})
            : (endTime + bafx::fx::SimulationTime{static_cast<int64_t>(i) * 50000LL});
        if (sampleTime > m_simTime) m_simTime = sampleTime;
        m_runtime.pointerMove({qx, qy}, vp, sampleTime);
    }

    m_splineLastRawX = x;
    m_splineLastRawY = y;
    m_splineLastMidX = nextMidX;
    m_splineLastMidY = nextMidY;
}

void ClickFxGpu::onPointerUp(uint32_t pointerId, double eventTimeSec) {
    if (!m_pointerHeld || pointerId != m_activePointerId) return;
    advanceEventClock(eventTimeSec);
    if (m_hasSpline) {
        const float rem = std::hypot(m_splineLastRawX - m_splineLastMidX, m_splineLastRawY - m_splineLastMidY);
        if (rem >= 1.5f) {
            m_runtime.pointerMove({m_splineLastRawX, m_splineLastRawY}, viewport(), m_simTime);
        }
        m_hasSpline = false;
    }
    m_pointerHeld = false;
    m_lastEventTimeSec = -1.0;
    m_runtime.pointerUp(m_simTime);
}

void ClickFxGpu::clearPointers() {
    m_hasSpline = false;
    m_lastEventTimeSec = -1.0;
    if (!m_pointerHeld) return;
    m_pointerHeld = false;
    m_runtime.pointerCancel(m_simTime);
}

void ClickFxGpu::clear() {
    m_pointerHeld = false;
    m_hasSpline = false;
    m_lastEventTimeSec = -1.0;
    m_runtime.discardActiveEffects();
    m_snapshotWorkspace.reset();
    m_lastDrawCalls = 0;
}

void ClickFxGpu::boom(float x, float y) {
    onPointerDown(x, y, 0);
    onPointerUp(0);
}

void ClickFxGpu::update(float dtSec) {
    if (m_paused) return;
    const float dt = std::isfinite(dtSec) ? std::clamp(dtSec, 0.0f, 0.1f) : 0.0f;
    if (dt > 0.0f) {
        const auto stepNs = std::max<int64_t>(1, static_cast<int64_t>(std::llround(static_cast<double>(dt) * 1e9)));
        m_simTime += bafx::fx::SimulationTime{stepNs};
    }
    m_runtime.advance(m_simTime);
    m_runtime.onFrameRendered(m_simTime);
    if (m_width > 0 && m_height > 0) {
        m_runtime.snapshotInto(viewport(), m_simTime, m_snapshotWorkspace);
    }
    if (hasVisibleEffects() || m_pointerHeld) {
        m_idleSeconds = 0.0f;
    } else if (m_targetsAllocated) {
        m_idleSeconds += dt;
        if (m_idleSeconds >= 3.0f) {
            releaseTargets();
        }
    }
}

bool ClickFxGpu::hasVisibleEffects() const {
    return m_enabled && m_width > 0 && m_height > 0 && m_snapshotWorkspace.frame.hasDrawableContent();
}

size_t ClickFxGpu::activeShardCount() const {
    size_t count = 0;
    for (const auto& sp : m_snapshotWorkspace.frame.sprites) {
        if (sp.kind == bafx::fx::SpriteKind::Triangle) ++count;
    }
    return count;
}

size_t ClickFxGpu::activeTrailPoints() const {
    const auto& frame = m_snapshotWorkspace.frame;
    if (!frame.trailStrokes.empty()) {
        size_t total = 0;
        for (const auto& s : frame.trailStrokes) total += s.points.size();
        return total;
    }
    return frame.trail.size();
}

void ClickFxGpu::queueVertices(std::span<const bafx::fx::geometry::SpriteVertex> verts,
                               SDL_GPUGraphicsPipeline* pipe,
                               SDL_GPUTexture* tex,
                               SDL_GPUSampler* sampler) {
    if (verts.empty() || !pipe || !tex || !sampler) return;
    for (const auto& v : verts) {
        if (!m_hasBounds) {
            m_fxMinX = m_fxMaxX = v.position[0];
            m_fxMinY = m_fxMaxY = v.position[1];
            m_hasBounds = true;
        } else {
            m_fxMinX = std::min(m_fxMinX, v.position[0]);
            m_fxMinY = std::min(m_fxMinY, v.position[1]);
            m_fxMaxX = std::max(m_fxMaxX, v.position[0]);
            m_fxMaxY = std::max(m_fxMaxY, v.position[1]);
        }
    }

    const uint32_t firstVertex = static_cast<uint32_t>(m_frameVerts.size());
    const uint32_t count = static_cast<uint32_t>(verts.size());
    m_frameVerts.insert(m_frameVerts.end(), verts.begin(), verts.end());

    if (!m_batches.empty()) {
        auto& last = m_batches.back();
        if (last.pipe == pipe && last.tex == tex && last.sampler == sampler &&
            last.firstVertex + last.vertexCount == firstVertex) {
            last.vertexCount += count;
            return;
        }
    }
    m_batches.push_back(DrawBatch{pipe, tex, sampler, firstVertex, count});
}

void ClickFxGpu::drawFullscreenPass(SDL_GPUCommandBuffer* cmd,
                                    SDL_GPUTexture* targetTex,
                                    SDL_GPULoadOp loadOp,
                                    uint32_t vpW, uint32_t vpH,
                                    SDL_GPUGraphicsPipeline* pipe,
                                    SDL_GPUTexture* src0,
                                    SDL_GPUTexture* src1,
                                    uint32_t srcCount,
                                    uint32_t srcW, uint32_t srcH,
                                    float sampleScale,
                                    float exposureGain,
                                    bool bloomEnabled,
                                    const SDL_Rect* scissorRect) {
    if (!cmd || !targetTex || !pipe || !src0) return;

    BloomCB cb{};
    cb.sourceTexelSize[0] = 1.0f / static_cast<float>(std::max(1u, srcW));
    cb.sourceTexelSize[1] = 1.0f / static_cast<float>(std::max(1u, srcH));
    cb.sampleScale = sampleScale;
    cb.exposureGain = exposureGain;
    const float thresholdLinear = bafx::core::unityGammaToLinearChannel(kBloomThreshold);
    cb.threshold = thresholdLinear;
    cb.knee = thresholdLinear * kBloomSoftKnee + 0.00001f;
    cb.clampValue = bafx::core::unityGammaToLinearChannel(kBloomClamp);
    cb.bloomEnabled = bloomEnabled ? 1.0f : 0.0f;

    SDL_GPUColorTargetInfo ct{};
    ct.texture = targetTex;
    ct.load_op = loadOp;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!pass) return;

    const SDL_GPUViewport vp{0.0f, 0.0f, static_cast<float>(vpW), static_cast<float>(vpH), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &vp);
    if (scissorRect) {
        SDL_SetGPUScissor(pass, scissorRect);
    }

    SDL_BindGPUGraphicsPipeline(pass, pipe);
    SDL_PushGPUFragmentUniformData(cmd, 0, &cb, sizeof(cb));

    SDL_GPUTextureSamplerBinding bindings[2] = {
        {src0, m_samplerClamp},
        {src1 ? src1 : src0, m_samplerClamp},
    };
    SDL_BindGPUFragmentSamplers(pass, 0, bindings, srcCount);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    ++m_lastDrawCalls;
}

void ClickFxGpu::draw(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* backbuffer) {
    m_lastDrawCalls = 0;
    if (!m_enabled || !m_device || !cmd || !backbuffer ||
        m_width == 0 || m_height == 0 || !m_pipeCross) {
        return;
    }

    const auto& frame = m_runtime.snapshotInto(viewport(), m_simTime, m_snapshotWorkspace);
    if (!frame.hasDrawableContent()) return;

    // Lazy-allocate GPU targets on first active frame (0 MB when idle)
    if (!m_targetsAllocated || !m_directRt.tex) {
        if (!allocateTargets()) return;
    }
    m_idleSeconds = 0.0f;

    m_frameVerts.clear();
    m_batches.clear();
    m_hasBounds = false;

    auto emitSprite = [&](const bafx::fx::Sprite& sprite) {
        switch (sprite.kind) {
        case bafx::fx::SpriteKind::CenterDisk: {
            const auto verts = bafx::fx::geometry::makeSpriteVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_pipeCross, m_texCircle, m_samplerRepeat);
            break;
        }
        case bafx::fx::SpriteKind::DissolveRing: {
            const auto verts = bafx::fx::geometry::makeRingVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_pipeDissolve, m_texRing, m_samplerClamp);
            break;
        }
        case bafx::fx::SpriteKind::Triangle: {
            const auto verts = bafx::fx::geometry::makeSpriteVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_pipeAdditive, m_texTriangle, m_samplerClamp);
            break;
        }
        }
    };

    // Match ba-click-fx.js draw order: 1. CenterDisk, 2. Trail, 3. DissolveRing, 4. Triangle shards
    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::CenterDisk) emitSprite(sprite);
    }

    auto emitTrail = [&](std::span<const bafx::fx::TrailPoint> pts, float widthPx, float opacity) {
        const auto verts = bafx::fx::geometry::makeTrailVertices(
            pts, widthPx, opacity, frame.globalOpacity, m_theme, m_trailWorkspace);
        queueVertices(verts, m_pipeTrail, m_texTrail, m_samplerClamp);
    };
    if (frame.trailStrokes.empty()) {
        emitTrail(frame.trail, frame.trailWidthPixels, frame.trailOpacity);
    } else {
        for (const auto& stroke : frame.trailStrokes) {
            emitTrail(stroke.points, stroke.widthPixels, stroke.opacity);
        }
    }

    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::DissolveRing) emitSprite(sprite);
    }
    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::Triangle) emitSprite(sprite);
    }

    if (m_frameVerts.empty() || m_batches.empty()) return;

    // Single copy pass strictly BEFORE any render pass opens
    if (!uploadFrameVertices(cmd)) return;

    // 1-RT direct sprite pass onto m_directRt
    {
        SDL_GPUColorTargetInfo ct{};
        ct.texture = m_directRt.tex;
        ct.clear_color = SDL_FColor{0.0f, 0.0f, 0.0f, 0.0f};
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.store_op = SDL_GPU_STOREOP_STORE;

        if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
            const SDL_GPUViewport vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
            SDL_SetGPUViewport(pass, &vp);

            const ViewportCB vcb{{static_cast<float>(m_width), static_cast<float>(m_height)}, {0.0f, 0.0f}};
            SDL_PushGPUVertexUniformData(cmd, 0, &vcb, sizeof(vcb));

            SDL_GPUGraphicsPipeline* boundPipe = nullptr;
            bool vbBound = false;
            for (const DrawBatch& b : m_batches) {
                if (b.pipe != boundPipe) {
                    SDL_BindGPUGraphicsPipeline(pass, b.pipe);
                    boundPipe = b.pipe;
                }
                if (!vbBound) {
                    SDL_GPUBufferBinding vbBind{m_vb, 0};
                    SDL_BindGPUVertexBuffers(pass, 0, &vbBind, 1);
                    vbBound = true;
                }
                SDL_GPUTextureSamplerBinding sampBind{b.tex, b.sampler};
                SDL_BindGPUFragmentSamplers(pass, 0, &sampBind, 1);
                SDL_DrawGPUPrimitives(pass, b.vertexCount, 1, b.firstVertex, 0);
                ++m_lastDrawCalls;
            }
            SDL_EndGPURenderPass(pass);
        }
    }

    // Authentic Unity Bloom pyramid reading directly from single m_directRt
    SDL_GPUTexture* accumulated = nullptr;
    if (m_bloomPlan.mipCount > 0 && !m_bloomDown.empty()) {
        drawFullscreenPass(cmd, m_bloomDown[0].tex, SDL_GPU_LOADOP_DONT_CARE,
                           m_bloomDown[0].width, m_bloomDown[0].height,
                           m_pipePrefilter, m_directRt.tex, nullptr, 1,
                           m_width, m_height,
                           m_bloomPlan.sampleScale, 0.0f, true);

        for (size_t i = 1; i < m_bloomPlan.mipCount; ++i) {
            drawFullscreenPass(cmd, m_bloomDown[i].tex, SDL_GPU_LOADOP_DONT_CARE,
                               m_bloomDown[i].width, m_bloomDown[i].height,
                               m_pipeDown, m_bloomDown[i - 1].tex, nullptr, 1,
                               m_bloomDown[i - 1].width, m_bloomDown[i - 1].height,
                               m_bloomPlan.sampleScale, 0.0f, true);
        }

        accumulated = m_bloomDown[m_bloomPlan.mipCount - 1].tex;
        for (size_t coarse = m_bloomPlan.mipCount - 1; coarse > 0; --coarse) {
            const size_t fine = coarse - 1;
            drawFullscreenPass(cmd, m_bloomUp[fine].tex, SDL_GPU_LOADOP_DONT_CARE,
                               m_bloomUp[fine].width, m_bloomUp[fine].height,
                               m_pipeUp, accumulated, m_bloomDown[fine].tex, 2,
                               m_bloomDown[coarse].width, m_bloomDown[coarse].height,
                               m_bloomPlan.sampleScale, 0.0f, true);
            accumulated = m_bloomUp[fine].tex;
        }
    }

    // Dynamic scissor rect around active ClickFX + generous 220px Bloom halo margin
    SDL_Rect scissor{};
    const SDL_Rect* scissorPtr = nullptr;
    if (m_hasBounds) {
        constexpr float kHaloMargin = 220.0f;
        const int left = static_cast<int>(std::clamp(std::floor(m_fxMinX - kHaloMargin), 0.0f, static_cast<float>(m_width)));
        const int top = static_cast<int>(std::clamp(std::floor(m_fxMinY - kHaloMargin), 0.0f, static_cast<float>(m_height)));
        const int right = static_cast<int>(std::clamp(std::ceil(m_fxMaxX + kHaloMargin), 0.0f, static_cast<float>(m_width)));
        const int bottom = static_cast<int>(std::clamp(std::ceil(m_fxMaxY + kHaloMargin), 0.0f, static_cast<float>(m_height)));
        if (right > left && bottom > top) {
            scissor.x = left;
            scissor.y = top;
            scissor.w = right - left;
            scissor.h = bottom - top;
            scissorPtr = &scissor;
        }
    }

    // Final premultiplied-alpha composite onto opaque backbuffer
    drawFullscreenPass(cmd, backbuffer, SDL_GPU_LOADOP_LOAD,
                       m_width, m_height,
                       m_pipeFinal, m_directRt.tex, accumulated, 2,
                       accumulated ? m_bloomDown[0].width : m_width,
                       accumulated ? m_bloomDown[0].height : m_height,
                       m_bloomPlan.sampleScale, m_bloomPlan.exposureGain,
                       accumulated != nullptr, scissorPtr);
}

} // namespace ba
