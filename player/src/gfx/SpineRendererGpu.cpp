#include "EmbeddedSpirvShaders.h"
#include "gfx/SpineRendererGpu.h"
#include "gfx/GpuContext.h"
#include "gfx/GpuTextureLoader.h"
#include "spine/SpineCharacter.h"

#include <SDL3/SDL_error.h>
#include <spine/spine.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>

namespace ba {

namespace {

struct alignas(16) SoftMaskCBData {
    float texelSize[2];
    float softness;
    float pad;
};

struct alignas(16) FadeCBData {
    float color[4];
};

SDL_GPUColorTargetBlendState makeBlendState(SDL_GPUBlendFactor srcRgb,
                                            SDL_GPUBlendFactor dstRgb,
                                            SDL_GPUBlendFactor srcA,
                                            SDL_GPUBlendFactor dstA) {
    SDL_GPUColorTargetBlendState bs{};
    bs.src_color_blendfactor = srcRgb;
    bs.dst_color_blendfactor = dstRgb;
    bs.color_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.src_alpha_blendfactor = srcA;
    bs.dst_alpha_blendfactor = dstA;
    bs.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    bs.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                        | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    bs.enable_blend = true;
    bs.enable_color_write_mask = false;
    return bs;
}

SDL_FColor toFColor(const float rgba[4]) {
    if (!rgba) return SDL_FColor{0.0f, 0.0f, 0.0f, 0.0f};
    return SDL_FColor{rgba[0], rgba[1], rgba[2], rgba[3]};
}

} // namespace

SpineRendererGpu::~SpineRendererGpu() {
    shutdown();
}

bool SpineRendererGpu::init(SDL_GPUDevice* device,
                            SDL_GPUTextureFormat targetFormat,
                            SDL_GPUSampleCount sampleCount,
                            SDL_GPUTextureFormat fadeFormat) {
    shutdown();
    if (!device || targetFormat == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
    m_device = device;
    m_targetFormat = targetFormat;
    m_sampleCount = sampleCount;

    SDL_GPUSamplerCreateInfo sampInfo{};
    sampInfo.min_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sampInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.min_lod = 0.0f;
    sampInfo.max_lod = 1000.0f;
    m_linearSampler = SDL_CreateGPUSampler(m_device, &sampInfo);
    if (!m_linearSampler) {
        std::fprintf(stderr, "[SpineRendererGpu] SDL_CreateGPUSampler failed: %s\n", SDL_GetError());
        shutdown();
        return false;
    }

    if (!createPipelines(targetFormat, sampleCount, fadeFormat)) {
        shutdown();
        return false;
    }

    m_vertices.reserve(4096);
    m_indices.reserve(8192);
    m_batches.reserve(128);
    m_ops.reserve(16);
    return true;
}

void SpineRendererGpu::shutdown() {
    if (m_device) {
        releaseSoftMaskTargets();
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        if (m_ib) SDL_ReleaseGPUBuffer(m_device, m_ib);
        if (m_vb) SDL_ReleaseGPUBuffer(m_device, m_vb);
        if (m_fadeOverlayPipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_fadeOverlayPipeline);
        if (m_softMaskCompositePipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_softMaskCompositePipeline);
        for (auto& row : m_pipelines1x) {
            for (auto*& p : row) {
                if (p) SDL_ReleaseGPUGraphicsPipeline(m_device, p);
                p = nullptr;
            }
        }
        for (auto& row : m_pipelines) {
            for (auto*& p : row) {
                if (p) SDL_ReleaseGPUGraphicsPipeline(m_device, p);
                p = nullptr;
            }
        }
        if (m_linearSampler) SDL_ReleaseGPUSampler(m_device, m_linearSampler);
    }

    m_transferBuffer = nullptr;
    m_ib = nullptr;
    m_vb = nullptr;
    m_vbCapacityBytes = 0;
    m_ibCapacityBytes = 0;
    m_transferCapacityBytes = 0;
    m_fadeOverlayPipeline = nullptr;
    m_softMaskCompositePipeline = nullptr;
    m_linearSampler = nullptr;
    m_targetFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_sampleCount = SDL_GPU_SAMPLECOUNT_1;
    m_device = nullptr;
}

bool SpineRendererGpu::createPipelines(SDL_GPUTextureFormat targetFormat,
                                       SDL_GPUSampleCount sampleCount,
                                       SDL_GPUTextureFormat fadeFormat) {
    SDL_GPUShader* vs = createGpuShader(m_device, ba::spirv::kSpineVSMain, ba::dxil::kSpineVSMain,
                                        "VSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, "SpineRendererGpu");
    SDL_GPUShader* ps = createGpuShader(m_device, ba::spirv::kSpinePSMain, ba::dxil::kSpinePSMain,
                                        "PSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0, "SpineRendererGpu");
    SDL_GPUShader* smVs = createGpuShader(m_device, ba::spirv::kSpineSoftMaskVSMain, ba::dxil::kSpineSoftMaskVSMain,
                                          "SoftMaskVSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, "SpineRendererGpu");
    SDL_GPUShader* smPs = createGpuShader(m_device, ba::spirv::kSpineSoftMaskPSMain, ba::dxil::kSpineSoftMaskPSMain,
                                          "SoftMaskPSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1, "SpineRendererGpu");
    SDL_GPUShader* fadeVs = createGpuShader(m_device, ba::spirv::kSpineFadeVSMain, ba::dxil::kSpineFadeVSMain,
                                            "FadeVSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, "SpineRendererGpu");
    SDL_GPUShader* fadePs = createGpuShader(m_device, ba::spirv::kSpineFadePSMain, ba::dxil::kSpineFadePSMain,
                                            "FadePSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1, "SpineRendererGpu");

    auto releaseShaders = [&]() {
        if (fadePs) SDL_ReleaseGPUShader(m_device, fadePs);
        if (fadeVs) SDL_ReleaseGPUShader(m_device, fadeVs);
        if (smPs) SDL_ReleaseGPUShader(m_device, smPs);
        if (smVs) SDL_ReleaseGPUShader(m_device, smVs);
        if (ps) SDL_ReleaseGPUShader(m_device, ps);
        if (vs) SDL_ReleaseGPUShader(m_device, vs);
    };

    if (!vs || !ps || !smVs || !smPs || !fadeVs || !fadePs) {
        releaseShaders();
        return false;
    }

    const SDL_GPUVertexBufferDescription vbDesc{
        0,
        static_cast<Uint32>(sizeof(SpineGpuVertex)),
        SDL_GPU_VERTEXINPUTRATE_VERTEX,
        0
    };
    const SDL_GPUVertexAttribute attrs[4] = {
        {0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(SpineGpuVertex, x))},
        {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, static_cast<Uint32>(offsetof(SpineGpuVertex, u))},
        {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(SpineGpuVertex, r))},
        {3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, static_cast<Uint32>(offsetof(SpineGpuVertex, dr))},
    };

    auto buildPipeline = [&](SDL_GPUShader* vsh,
                             SDL_GPUShader* fsh,
                             bool hasVertexInput,
                             SDL_GPUSampleCount sc,
                             const SDL_GPUColorTargetBlendState& blend,
                             SDL_GPUTextureFormat fmtOverride = SDL_GPU_TEXTUREFORMAT_INVALID) -> SDL_GPUGraphicsPipeline* {
        SDL_GPUColorTargetDescription colorDesc{};
        colorDesc.format = (fmtOverride != SDL_GPU_TEXTUREFORMAT_INVALID) ? fmtOverride : targetFormat;
        colorDesc.blend_state = blend;

        SDL_GPUGraphicsPipelineCreateInfo pi{};
        pi.vertex_shader = vsh;
        pi.fragment_shader = fsh;
        if (hasVertexInput) {
            pi.vertex_input_state.vertex_buffer_descriptions = &vbDesc;
            pi.vertex_input_state.num_vertex_buffers = 1;
            pi.vertex_input_state.vertex_attributes = attrs;
            pi.vertex_input_state.num_vertex_attributes = 4;
        }
        pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
        pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
        pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
        pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
        pi.rasterizer_state.enable_depth_clip = true;
        pi.multisample_state.sample_count = sc;
        pi.target_info.color_target_descriptions = &colorDesc;
        pi.target_info.num_color_targets = 1;

        SDL_GPUGraphicsPipeline* pipe = SDL_CreateGPUGraphicsPipeline(m_device, &pi);
        if (!pipe) {
            std::fprintf(stderr, "[SpineRendererGpu] SDL_CreateGPUGraphicsPipeline failed: %s\n", SDL_GetError());
        }
        return pipe;
    };

    // Exact match to SpineRendererD3D11 / spine-webgl PolygonBatcher blend states
    const SDL_GPUColorTargetBlendState blends[2][4] = {
        {
            makeBlendState(SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
            makeBlendState(SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE),
            makeBlendState(SDL_GPU_BLENDFACTOR_DST_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
            makeBlendState(SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
        },
        {
            makeBlendState(SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
            makeBlendState(SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE),
            makeBlendState(SDL_GPU_BLENDFACTOR_DST_COLOR, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
            makeBlendState(SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR,
                           SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA),
        }
    };

    bool ok = true;
    for (int pma = 0; pma < 2 && ok; ++pma) {
        for (int bm = 0; bm < 4 && ok; ++bm) {
            m_pipelines[pma][bm] = buildPipeline(vs, ps, true, sampleCount, blends[pma][bm]);
            ok = (m_pipelines[pma][bm] != nullptr);
            if (ok && sampleCount != SDL_GPU_SAMPLECOUNT_1) {
                m_pipelines1x[pma][bm] = buildPipeline(vs, ps, true, SDL_GPU_SAMPLECOUNT_1, blends[pma][bm]);
                ok = (m_pipelines1x[pma][bm] != nullptr);
            }
        }
    }

    if (ok) {
        const auto smBlend = makeBlendState(SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                            SDL_GPU_BLENDFACTOR_ONE, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
        m_softMaskCompositePipeline = buildPipeline(smVs, smPs, false, sampleCount, smBlend);
        ok = (m_softMaskCompositePipeline != nullptr);
    }

    if (ok) {
        const auto fadeBlend = makeBlendState(SDL_GPU_BLENDFACTOR_SRC_ALPHA, SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
                                              SDL_GPU_BLENDFACTOR_ONE,       SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA);
        const bool useBackbuffer = (fadeFormat != SDL_GPU_TEXTUREFORMAT_INVALID);
        m_fadeOverlayPipeline = buildPipeline(
            fadeVs, fadePs, false,
            useBackbuffer ? SDL_GPU_SAMPLECOUNT_1 : sampleCount,
            fadeBlend,
            useBackbuffer ? fadeFormat : targetFormat);
        ok = (m_fadeOverlayPipeline != nullptr);
    }

    releaseShaders();
    return ok;
}

bool SpineRendererGpu::ensureBuffers(uint32_t vbBytes, uint32_t ibBytes) {
    if (vbBytes > m_vbCapacityBytes) {
        if (m_vb) SDL_ReleaseGPUBuffer(m_device, m_vb);
        m_vb = nullptr;
        m_vbCapacityBytes = 0;
        const uint32_t newCap = std::max(vbBytes * 2u, static_cast<uint32_t>(4096u * sizeof(SpineGpuVertex)));
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
        info.size = newCap;
        m_vb = SDL_CreateGPUBuffer(m_device, &info);
        if (!m_vb) return false;
        m_vbCapacityBytes = newCap;
    }

    if (ibBytes > m_ibCapacityBytes) {
        if (m_ib) SDL_ReleaseGPUBuffer(m_device, m_ib);
        m_ib = nullptr;
        m_ibCapacityBytes = 0;
        const uint32_t newCap = std::max(ibBytes * 2u, static_cast<uint32_t>(8192u * sizeof(uint32_t)));
        SDL_GPUBufferCreateInfo info{};
        info.usage = SDL_GPU_BUFFERUSAGE_INDEX;
        info.size = newCap;
        m_ib = SDL_CreateGPUBuffer(m_device, &info);
        if (!m_ib) return false;
        m_ibCapacityBytes = newCap;
    }

    const uint64_t total64 = static_cast<uint64_t>(vbBytes) + static_cast<uint64_t>(ibBytes);
    if (total64 > std::numeric_limits<uint32_t>::max()) return false;
    const uint32_t totalBytes = static_cast<uint32_t>(total64);

    if (totalBytes > m_transferCapacityBytes) {
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        m_transferBuffer = nullptr;
        m_transferCapacityBytes = 0;
        const uint32_t newCap = std::max(totalBytes * 2u, 256u * 1024u);
        SDL_GPUTransferBufferCreateInfo tbInfo{};
        tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbInfo.size = newCap;
        m_transferBuffer = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
        if (!m_transferBuffer) return false;
        m_transferCapacityBytes = newCap;
    }

    return true;
}

bool SpineRendererGpu::uploadGeometry(SDL_GPUCommandBuffer* cmd) {
    if (m_vertices.empty() || m_indices.empty()) return true;

    const size_t vbBytesSz = m_vertices.size() * sizeof(SpineGpuVertex);
    const size_t ibBytesSz = m_indices.size() * sizeof(uint32_t);
    if (vbBytesSz > std::numeric_limits<uint32_t>::max() ||
        ibBytesSz > std::numeric_limits<uint32_t>::max()) {
        return false;
    }
    const uint32_t vbBytes = static_cast<uint32_t>(vbBytesSz);
    const uint32_t ibBytes = static_cast<uint32_t>(ibBytesSz);

    if (!ensureBuffers(vbBytes, ibBytes)) return false;

    auto* mapped = static_cast<uint8_t*>(SDL_MapGPUTransferBuffer(m_device, m_transferBuffer, true));
    if (!mapped) return false;
    std::memcpy(mapped, m_vertices.data(), vbBytes);
    std::memcpy(mapped + vbBytes, m_indices.data(), ibBytes);
    SDL_UnmapGPUTransferBuffer(m_device, m_transferBuffer);

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) return false;

    SDL_GPUTransferBufferLocation vbSrc{m_transferBuffer, 0};
    SDL_GPUBufferRegion vbDst{m_vb, 0, vbBytes};
    SDL_UploadToGPUBuffer(copyPass, &vbSrc, &vbDst, true);

    SDL_GPUTransferBufferLocation ibSrc{m_transferBuffer, vbBytes};
    SDL_GPUBufferRegion ibDst{m_ib, 0, ibBytes};
    SDL_UploadToGPUBuffer(copyPass, &ibSrc, &ibDst, true);

    SDL_EndGPUCopyPass(copyPass);
    return true;
}

void SpineRendererGpu::releaseSoftMaskTargets() {
    if (m_device) {
        if (m_lightTex) SDL_ReleaseGPUTexture(m_device, m_lightTex);
        if (m_maskTex) SDL_ReleaseGPUTexture(m_device, m_maskTex);
    }
    m_lightTex = nullptr;
    m_maskTex = nullptr;
    m_smWidth = 0;
    m_smHeight = 0;
    m_maskWidth = 0;
    m_maskHeight = 0;
}

bool SpineRendererGpu::ensureSoftMaskTargets(uint32_t canvasW, uint32_t canvasH) {
    const uint32_t w = std::clamp(canvasW, 1u, 8192u);
    const uint32_t h = std::clamp(canvasH, 1u, 8192u);
    if (m_maskTex && m_lightTex && m_smWidth == w && m_smHeight == h) return true;

    releaseSoftMaskTargets();
    const uint32_t maskW = std::max(1u, static_cast<uint32_t>(std::lround(w * 0.5f)));
    const uint32_t maskH = std::max(1u, static_cast<uint32_t>(std::lround(h * 0.5f)));

    auto makeTarget = [&](uint32_t tw, uint32_t th) -> SDL_GPUTexture* {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        // Must match m_targetFormat so m_pipelines[2][4] can render directly into it.
        info.format = m_targetFormat;
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = tw;
        info.height = th;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        info.sample_count = SDL_GPU_SAMPLECOUNT_1;
        return SDL_CreateGPUTexture(m_device, &info);
    };

    m_maskTex = makeTarget(maskW, maskH);
    m_lightTex = makeTarget(w, h);
    if (!m_maskTex || !m_lightTex) {
        releaseSoftMaskTargets();
        return false;
    }
    // SDL 3.2.8 calls SDL_CopyProperties(0, dst) inside CreateTexture when props==0, leaving a benign error.
    SDL_ClearError();

    m_smWidth = w;
    m_smHeight = h;
    m_maskWidth = maskW;
    m_maskHeight = maskH;
    return true;
}

void SpineRendererGpu::collectSlotRange(spine::Skeleton& skeleton,
                                        uint32_t mvpIndex,
                                        bool pma,
                                        int startIdx,
                                        int endIdx) {
    if (endIdx < startIdx) return;

    auto& drawOrder = skeleton.getDrawOrder();
    const int maxIdx = static_cast<int>(drawOrder.size()) - 1;
    if (maxIdx < 0) return;
    startIdx = std::max(0, startIdx);
    endIdx = std::min(maxIdx, endIdx);
    if (endIdx < startIdx) return;

    GpuTexture* currentTex = nullptr;
    int currentBlend = -1;
    uint32_t batchFirstIndex = static_cast<uint32_t>(m_indices.size());
    static const unsigned short kQuadIndices[6] = {0, 1, 2, 2, 3, 0};

    auto flushPending = [&]() {
        const uint32_t curIdx = static_cast<uint32_t>(m_indices.size());
        if (currentTex && curIdx > batchFirstIndex) {
            m_batches.push_back(DrawBatch{
                currentTex,
                batchFirstIndex,
                curIdx - batchFirstIndex,
                mvpIndex,
                currentBlend,
                pma
            });
        }
        batchFirstIndex = curIdx;
    };

    for (int i = startIdx; i <= endIdx; ++i) {
        spine::Slot* slot = drawOrder[static_cast<size_t>(i)];
        if (!slot->getBone().isActive()) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        spine::Attachment* attachment = slot->getAttachment();
        if (!attachment) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        if (attachment->getRTTI().isExactly(spine::ClippingAttachment::rtti)) {
            m_clipper.clipStart(*slot, static_cast<spine::ClippingAttachment*>(attachment));
            continue;
        }

        GpuTexture* tex = nullptr;
        const float* uvs = nullptr;
        const unsigned short* indices = nullptr;
        size_t numVertices = 0;
        size_t numIndices = 0;
        spine::Color attColor(1, 1, 1, 1);

        if (attachment->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
            auto* region = static_cast<spine::RegionAttachment*>(attachment);
            auto* atlasRegion = static_cast<spine::AtlasRegion*>(region->getRegion());
            if (!atlasRegion || !atlasRegion->page || !atlasRegion->page->texture) {
                m_clipper.clipEnd(*slot);
                continue;
            }
            tex = static_cast<GpuTexture*>(atlasRegion->page->texture);
            m_worldVertices.setSize(8, 0.0f);
            region->computeWorldVertices(*slot, m_worldVertices, 0, 2);
            uvs = region->getUVs().buffer();
            indices = kQuadIndices;
            numVertices = 4;
            numIndices = 6;
            attColor = region->getColor();
        } else if (attachment->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
            auto* mesh = static_cast<spine::MeshAttachment*>(attachment);
            auto* atlasRegion = static_cast<spine::AtlasRegion*>(mesh->getRegion());
            if (!atlasRegion || !atlasRegion->page || !atlasRegion->page->texture) {
                m_clipper.clipEnd(*slot);
                continue;
            }
            tex = static_cast<GpuTexture*>(atlasRegion->page->texture);
            const size_t worldLen = mesh->getWorldVerticesLength();
            m_worldVertices.setSize(worldLen, 0.0f);
            mesh->computeWorldVertices(*slot, 0, worldLen, m_worldVertices, 0, 2);
            uvs = mesh->getUVs().buffer();
            indices = mesh->getTriangles().buffer();
            numVertices = worldLen / 2;
            numIndices = mesh->getTriangles().size();
            attColor = mesh->getColor();
        } else {
            m_clipper.clipEnd(*slot);
            continue;
        }

        if (!tex || !tex->tex) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        const int blendMode = static_cast<int>(slot->getData().getBlendMode());
        if (!currentTex || currentTex->tex != tex->tex || currentTex->sampler != tex->sampler || currentBlend != blendMode) {
            flushPending();
            currentTex = tex;
            currentBlend = blendMode;
        }

        const spine::Color& skelColor = skeleton.getColor();
        const spine::Color& slotColor = slot->getColor();
        const float alpha = skelColor.a * slotColor.a * attColor.a;
        float r = skelColor.r * slotColor.r * attColor.r;
        float g = skelColor.g * slotColor.g * attColor.g;
        float b = skelColor.b * slotColor.b * attColor.b;
        if (pma) {
            r *= alpha;
            g *= alpha;
            b *= alpha;
        }

        float dr = 0.0f, dg = 0.0f, db = 0.0f, da = 1.0f;
        if (slot->hasDarkColor()) {
            const spine::Color& dark = slot->getDarkColor();
            if (pma) {
                dr = dark.r * alpha;
                dg = dark.g * alpha;
                db = dark.b * alpha;
                da = 1.0f;
            } else {
                dr = dark.r;
                dg = dark.g;
                db = dark.b;
                da = 0.0f;
            }
        }

        const float* vertsPtr = m_worldVertices.buffer();
        const float* uvsPtr = uvs;
        const unsigned short* idxPtr = indices;
        size_t vertCountOut = numVertices;
        size_t idxCountOut = numIndices;

        if (m_clipper.isClipping()) {
            m_clipper.clipTriangles(m_worldVertices.buffer(), const_cast<unsigned short*>(indices), numIndices,
                                    const_cast<float*>(uvs), 2);
            vertsPtr = m_clipper.getClippedVertices().buffer();
            uvsPtr = m_clipper.getClippedUVs().buffer();
            idxPtr = m_clipper.getClippedTriangles().buffer();
            vertCountOut = m_clipper.getClippedVertices().size() / 2;
            idxCountOut = m_clipper.getClippedTriangles().size();
        }
        if (vertCountOut == 0 || idxCountOut == 0 || !vertsPtr || !uvsPtr || !idxPtr) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        const uint32_t baseVertex = static_cast<uint32_t>(m_vertices.size());
        for (size_t v = 0; v < vertCountOut; ++v) {
            m_vertices.push_back(SpineGpuVertex{
                vertsPtr[v * 2], vertsPtr[v * 2 + 1],
                uvsPtr[v * 2], uvsPtr[v * 2 + 1],
                r, g, b, alpha,
                dr, dg, db, da
            });
        }
        for (size_t idx = 0; idx < idxCountOut; ++idx) {
            m_indices.push_back(baseVertex + idxPtr[idx]);
        }

        m_clipper.clipEnd(*slot);
    }

    flushPending();
    m_clipper.clipEnd();
}

void SpineRendererGpu::collectMainRange(spine::Skeleton& skeleton,
                                        uint32_t mvpIndex,
                                        bool pma,
                                        int startIdx,
                                        int endIdx) {
    const uint32_t startBatch = static_cast<uint32_t>(m_batches.size());
    collectSlotRange(skeleton, mvpIndex, pma, startIdx, endIdx);
    const uint32_t count = static_cast<uint32_t>(m_batches.size()) - startBatch;
    if (count == 0) return;

    if (!m_ops.empty() && m_ops.back().kind == RenderOpKind::MainBatches &&
        m_ops.back().batchStart + m_ops.back().batchCount == startBatch) {
        m_ops.back().batchCount += count;
    } else {
        m_ops.push_back(RenderOp{RenderOpKind::MainBatches, startBatch, count, 0, 0, 0.0f});
    }
}

void SpineRendererGpu::collectMaskedRange(spine::Skeleton& skeleton,
                                          uint32_t mvpIndex,
                                          bool pma,
                                          int maskSlotIdx,
                                          int startIdx,
                                          int endIdx,
                                          float softness,
                                          uint32_t canvasW,
                                          uint32_t canvasH) {
    if (endIdx < startIdx) return;
    auto& drawOrder = skeleton.getDrawOrder();
    if (maskSlotIdx < 0 || maskSlotIdx >= static_cast<int>(drawOrder.size())) return;

    spine::Slot* maskSlot = drawOrder[static_cast<size_t>(maskSlotIdx)];
    if (!maskSlot || !maskSlot->getAttachment()) return;

    bool hasVisibleSlot = false;
    for (int j = startIdx; j <= endIdx && j < static_cast<int>(drawOrder.size()); ++j) {
        spine::Slot* s = drawOrder[static_cast<size_t>(j)];
        if (s && s->getAttachment() && s->getColor().a > 0.001f) {
            hasVisibleSlot = true;
            break;
        }
    }
    if (!hasVisibleSlot) return;
    if (!ensureSoftMaskTargets(canvasW, canvasH)) return;

    const uint32_t maskStart = static_cast<uint32_t>(m_batches.size());
    const float prevAlpha = maskSlot->getColor().a;
    maskSlot->getColor().a = 1.0f;
    collectSlotRange(skeleton, mvpIndex, pma, maskSlotIdx, maskSlotIdx);
    maskSlot->getColor().a = prevAlpha;
    const uint32_t maskCount = static_cast<uint32_t>(m_batches.size()) - maskStart;

    const uint32_t lightStart = static_cast<uint32_t>(m_batches.size());
    collectSlotRange(skeleton, mvpIndex, pma, startIdx, endIdx);
    const uint32_t lightCount = static_cast<uint32_t>(m_batches.size()) - lightStart;

    if (maskCount > 0 && lightCount > 0) {
        m_ops.push_back(RenderOp{RenderOpKind::SoftMaskPass, maskStart, maskCount, lightStart, lightCount, softness});
    }
}

void SpineRendererGpu::executeBatches(SDL_GPUCommandBuffer* cmd,
                                      SDL_GPURenderPass* pass,
                                      uint32_t startBatch,
                                      uint32_t count,
                                      bool use1xPipeline) {
    if (!pass || count == 0) return;

    SDL_GPUGraphicsPipeline* boundPipe = nullptr;
    uint32_t boundMvp = std::numeric_limits<uint32_t>::max();
    bool buffersBound = false;

    for (uint32_t i = startBatch; i < startBatch + count; ++i) {
        const DrawBatch& b = m_batches[i];
        if (!b.tex || !b.tex->tex || b.indexCount == 0) continue;

        const int pmaIdx = b.pma ? 1 : 0;
        const int blendIdx = (b.blendMode >= 0 && b.blendMode < 4) ? b.blendMode : 0;
        SDL_GPUGraphicsPipeline* pipe = (use1xPipeline && m_pipelines1x[pmaIdx][blendIdx])
            ? m_pipelines1x[pmaIdx][blendIdx]
            : m_pipelines[pmaIdx][blendIdx];
        if (!pipe) continue;

        if (pipe != boundPipe) {
            SDL_BindGPUGraphicsPipeline(pass, pipe);
            boundPipe = pipe;
        }
        if (!buffersBound) {
            SDL_GPUBufferBinding vbBind{m_vb, 0};
            SDL_BindGPUVertexBuffers(pass, 0, &vbBind, 1);
            SDL_GPUBufferBinding ibBind{m_ib, 0};
            SDL_BindGPUIndexBuffer(pass, &ibBind, SDL_GPU_INDEXELEMENTSIZE_32BIT);
            buffersBound = true;
        }
        if (b.mvpIndex != boundMvp) {
            SDL_PushGPUVertexUniformData(cmd, 0, m_mvps[b.mvpIndex].m, sizeof(float) * 16);
            boundMvp = b.mvpIndex;
        }

        SDL_GPUTextureSamplerBinding sampBind{b.tex->tex, b.tex->sampler ? b.tex->sampler : m_linearSampler};
        SDL_BindGPUFragmentSamplers(pass, 0, &sampBind, 1);
        SDL_DrawGPUIndexedPrimitives(pass, b.indexCount, 1, b.firstIndex, 0, 0);

        m_stats.drawCalls += 1;
        m_stats.triangleCount += b.indexCount / 3u;
    }
}

void SpineRendererGpu::renderOps(SDL_GPUCommandBuffer* cmd,
                                 SDL_GPUTexture* target,
                                 uint32_t canvasW,
                                 uint32_t canvasH,
                                 bool clearTarget,
                                 const float clearRgba[4]) {
    const SDL_FColor clearColor = toFColor(clearRgba);
    bool targetCleared = !clearTarget;

    if (m_ops.empty()) {
        if (clearTarget) {
            SDL_GPUColorTargetInfo ct{};
            ct.texture = target;
            ct.clear_color = clearColor;
            ct.load_op = SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
                SDL_EndGPURenderPass(pass);
            }
        }
        return;
    }

    // All buffer uploads occur in a copy pass strictly BEFORE any render pass begins.
    if (!uploadGeometry(cmd)) return;

    const SDL_GPUViewport mainVp{0.0f, 0.0f, static_cast<float>(canvasW), static_cast<float>(canvasH), 0.0f, 1.0f};
    const SDL_FColor clearZero{0.0f, 0.0f, 0.0f, 0.0f};

    for (const RenderOp& op : m_ops) {
        if (op.kind == RenderOpKind::MainBatches) {
            SDL_GPUColorTargetInfo ct{};
            ct.texture = target;
            ct.clear_color = clearColor;
            ct.load_op = targetCleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            targetCleared = true;

            if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
                SDL_SetGPUViewport(pass, &mainVp);
                executeBatches(cmd, pass, op.batchStart, op.batchCount);
                SDL_EndGPURenderPass(pass);
            }
            continue;
        }

        // SoftMaskPass: 1) half-res mask, 2) full-res light, 3) feathered composite onto target
        {
            SDL_GPUColorTargetInfo ct{};
            ct.texture = m_maskTex;
            ct.clear_color = clearZero;
            ct.load_op = SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
                const SDL_GPUViewport maskVp{
                    0.0f, 0.0f, static_cast<float>(m_maskWidth), static_cast<float>(m_maskHeight), 0.0f, 1.0f
                };
                SDL_SetGPUViewport(pass, &maskVp);
                executeBatches(cmd, pass, op.batchStart, op.batchCount, true);
                SDL_EndGPURenderPass(pass);
            }
        }
        {
            SDL_GPUColorTargetInfo ct{};
            ct.texture = m_lightTex;
            ct.clear_color = clearZero;
            ct.load_op = SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
                const SDL_GPUViewport lightVp{
                    0.0f, 0.0f, static_cast<float>(m_smWidth), static_cast<float>(m_smHeight), 0.0f, 1.0f
                };
                SDL_SetGPUViewport(pass, &lightVp);
                executeBatches(cmd, pass, op.lightBatchStart, op.lightBatchCount, true);
                SDL_EndGPURenderPass(pass);
            }
        }
        {
            SDL_GPUColorTargetInfo ct{};
            ct.texture = target;
            ct.clear_color = clearColor;
            ct.load_op = targetCleared ? SDL_GPU_LOADOP_LOAD : SDL_GPU_LOADOP_CLEAR;
            ct.store_op = SDL_GPU_STOREOP_STORE;
            targetCleared = true;

            if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
                SDL_SetGPUViewport(pass, &mainVp);
                SDL_BindGPUGraphicsPipeline(pass, m_softMaskCompositePipeline);

                SoftMaskCBData cb{};
                cb.texelSize[0] = 1.0f / static_cast<float>(m_maskWidth);
                cb.texelSize[1] = 1.0f / static_cast<float>(m_maskHeight);
                cb.softness = op.softness;
                SDL_PushGPUFragmentUniformData(cmd, 0, &cb, sizeof(cb));

                SDL_GPUTextureSamplerBinding bindings[2] = {
                    {m_lightTex, m_linearSampler},
                    {m_maskTex, m_linearSampler},
                };
                SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
                SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
                SDL_EndGPURenderPass(pass);

                m_stats.softMaskPasses += 1;
                m_stats.drawCalls += 1;
                m_stats.triangleCount += 1;
            }
        }
    }
}

void SpineRendererGpu::drawCharacter(SDL_GPUCommandBuffer* cmd,
                                     SDL_GPUTexture* target,
                                     uint32_t canvasW,
                                     uint32_t canvasH,
                                     const SpineCharacter& character,
                                     bool clearTarget,
                                     const float clearRgba[4]) {
    m_stats = {};
    if (!m_device || !cmd || !target || canvasW == 0 || canvasH == 0) return;

    m_vertices.clear();
    m_indices.clear();
    m_mvps.clear();
    m_batches.clear();
    m_ops.clear();

    for (const SpineLayer* layer : character.sortedLayers()) {
        if (!layer || !layer->visible || !layer->skeleton) continue;
        spine::Skeleton& skel = *layer->skeleton;
        const int totalSlots = static_cast<int>(skel.getDrawOrder().size());
        if (totalSlots <= 0) continue;

        const uint32_t mvpIdx = static_cast<uint32_t>(m_mvps.size());
        MvpMatrix mat{};
        std::memcpy(mat.m, layer->mvp, sizeof(mat.m));
        m_mvps.push_back(mat);

        if (!layer->softMask.valid) {
            collectMainRange(skel, mvpIdx, layer->isPma, 0, totalSlots - 1);
        } else {
            const auto& sm = layer->softMask;
            collectMainRange(skel, mvpIdx, layer->isPma, 0, sm.bgLightStart - 1);
            collectMaskedRange(skel, mvpIdx, layer->isPma, sm.bgMaskIdx,
                               sm.bgLightStart, sm.bgLightEnd, sm.softness, canvasW, canvasH);
            collectMaskedRange(skel, mvpIdx, layer->isPma, sm.chaMaskIdx,
                               sm.chaLightStart, sm.chaLightEnd, sm.softness, canvasW, canvasH);
            collectMainRange(skel, mvpIdx, layer->isPma, sm.chaMaskIdx + 1, totalSlots - 1);
        }
    }

    renderOps(cmd, target, canvasW, canvasH, clearTarget, clearRgba);
}

void SpineRendererGpu::draw(SDL_GPUCommandBuffer* cmd,
                            SDL_GPUTexture* target,
                            uint32_t canvasW,
                            uint32_t canvasH,
                            spine::Skeleton& skeleton,
                            const float viewProj[16],
                            bool premultipliedAlpha,
                            bool clearTarget,
                            const float clearRgba[4]) {
    m_stats = {};
    if (!m_device || !cmd || !target || !viewProj || canvasW == 0 || canvasH == 0) return;

    m_vertices.clear();
    m_indices.clear();
    m_mvps.clear();
    m_batches.clear();
    m_ops.clear();

    MvpMatrix mat{};
    std::memcpy(mat.m, viewProj, sizeof(mat.m));
    m_mvps.push_back(mat);

    const int totalSlots = static_cast<int>(skeleton.getDrawOrder().size());
    if (totalSlots > 0) {
        collectMainRange(skeleton, 0, premultipliedAlpha, 0, totalSlots - 1);
    }

    renderOps(cmd, target, canvasW, canvasH, clearTarget, clearRgba);
}

void SpineRendererGpu::drawFullscreenOverlay(SDL_GPUCommandBuffer* cmd,
                                             SDL_GPUTexture* target,
                                             uint32_t w,
                                             uint32_t h,
                                             const float rgba[4],
                                             const SDL_GPUViewport* viewport) {
    if (!m_device || !cmd || !target || !m_fadeOverlayPipeline ||
        w == 0 || h == 0 || !rgba || rgba[3] <= 0.001f) {
        return;
    }

    SDL_GPUColorTargetInfo ct{};
    ct.texture = target;
    ct.load_op = SDL_GPU_LOADOP_LOAD;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!pass) return;

    const SDL_GPUViewport vp = viewport
        ? *viewport
        : SDL_GPUViewport{0.0f, 0.0f, static_cast<float>(w), static_cast<float>(h), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &vp);
    SDL_BindGPUGraphicsPipeline(pass, m_fadeOverlayPipeline);

    FadeCBData cb{{rgba[0], rgba[1], rgba[2], rgba[3]}};
    SDL_PushGPUFragmentUniformData(cmd, 0, &cb, sizeof(cb));
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

} // namespace ba
