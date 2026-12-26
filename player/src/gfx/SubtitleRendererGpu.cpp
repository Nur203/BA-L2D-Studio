#include "EmbeddedSpirvShaders.h"
#include "gfx/GpuContext.h"
#include "gfx/SubtitleRendererGpu.h"
#include "spine/TouchPhysics.h"

#include <SDL3/SDL_error.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <span>

namespace ba {

namespace {

struct alignas(16) SubConstantBuffer {
    float rect[4];
    float opacity;
    float pad[3];
};

} // namespace

SubtitleRendererGpu::SubtitleRendererGpu() = default;

SubtitleRendererGpu::~SubtitleRendererGpu() {
    shutdown();
}

bool SubtitleRendererGpu::init(SDL_GPUDevice* device, SDL_GPUTextureFormat targetFormat) {
    shutdown();
    if (!device || targetFormat == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
    m_device = device;

    if (!m_rasterizer.init()) {
        std::fprintf(stderr, "[SubtitleRendererGpu] Warning: failed to load subtitle font (NotoSans-Medium.ttf / fallback).\n");
    }

    if (!createGpuResources(targetFormat)) {
        shutdown();
        return false;
    }

    m_initialized = true;
    return true;
}

void SubtitleRendererGpu::shutdown() {
    m_rasterizer.shutdown();
    releaseDebugHitboxResources();
    if (m_device) {
        if (m_outTex) SDL_ReleaseGPUTexture(m_device, m_outTex);
        if (m_hudTex) SDL_ReleaseGPUTexture(m_device, m_hudTex);
        if (m_bubbleTex) SDL_ReleaseGPUTexture(m_device, m_bubbleTex);
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        if (m_sampler) SDL_ReleaseGPUSampler(m_device, m_sampler);
        if (m_pipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeline);
    }
    m_outTex = nullptr;
    m_hudTex = nullptr;
    m_bubbleTex = nullptr;
    m_transferBuffer = nullptr;
    m_transferCapacityBytes = 0;
    m_sampler = nullptr;
    m_pipeline = nullptr;
    m_hudW = m_hudH = 0;
    m_cachedHudText.clear();
    m_bubbleW = m_bubbleH = 0;
    m_bubbleTipX = m_bubbleTipY = 0.0f;
    m_cachedBubbleText.clear();
    m_cachedBubbleSpeaker.clear();
    m_cachedBubbleStyle.clear();
    m_cachedBubbleTail = -99;
    m_cachedBubbleDpiBucket = 0;
    m_cachedBubbleVpWBucket = 0;
    m_device = nullptr;
    m_initialized = false;
    m_texW = m_texH = 0;
    m_cachedLines.clear();
}

bool SubtitleRendererGpu::createGpuResources(SDL_GPUTextureFormat targetFormat) {
    SDL_GPUShader* vs = createGpuShader(m_device, ba::spirv::kSubtitleVSMain, ba::dxil::kSubtitleVSMain,
                                        "VSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, "SubtitleRendererGpu");
    SDL_GPUShader* ps = createGpuShader(m_device, ba::spirv::kSubtitlePSMain, ba::dxil::kSubtitlePSMain,
                                        "PSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, "SubtitleRendererGpu");
    if (!vs || !ps) {
        if (ps) SDL_ReleaseGPUShader(m_device, ps);
        if (vs) SDL_ReleaseGPUShader(m_device, vs);
        return false;
    }

    SDL_GPUColorTargetDescription colorDesc{};
    colorDesc.format = targetFormat;
    colorDesc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorDesc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorDesc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    colorDesc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    colorDesc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    colorDesc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    colorDesc.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                                           | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    colorDesc.blend_state.enable_blend = true;

    SDL_GPUGraphicsPipelineCreateInfo pi{};
    pi.vertex_shader = vs;
    pi.fragment_shader = ps;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    pi.rasterizer_state.enable_depth_clip = true;
    pi.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
    pi.target_info.color_target_descriptions = &colorDesc;
    pi.target_info.num_color_targets = 1;

    m_pipeline = SDL_CreateGPUGraphicsPipeline(m_device, &pi);
    SDL_ReleaseGPUShader(m_device, ps);
    SDL_ReleaseGPUShader(m_device, vs);
    if (!m_pipeline) {
        std::fprintf(stderr, "[SubtitleRendererGpu] SDL_CreateGPUGraphicsPipeline failed: %s\n", SDL_GetError());
        return false;
    }

    SDL_GPUSamplerCreateInfo sd{};
    sd.min_filter = SDL_GPU_FILTER_LINEAR;
    sd.mag_filter = SDL_GPU_FILTER_LINEAR;
    sd.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sd.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sd.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sd.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    m_sampler = SDL_CreateGPUSampler(m_device, &sd);
    if (!m_sampler) {
        std::fprintf(stderr, "[SubtitleRendererGpu] SDL_CreateGPUSampler failed: %s\n", SDL_GetError());
        return false;
    }

    return true;
}

bool SubtitleRendererGpu::uploadImage(SDL_GPUCommandBuffer* cmd,
                                      const RasterImage& img,
                                      SDL_GPUTexture*& tex,
                                      uint32_t& curW,
                                      uint32_t& curH) {
    if (!m_device || !cmd || img.width == 0 || img.height == 0) return false;
    const size_t byteSizeSz = static_cast<size_t>(img.width) * static_cast<size_t>(img.height) * 4u;
    if (img.rgba.size() < byteSizeSz || byteSizeSz > std::numeric_limits<uint32_t>::max()) return false;
    const uint32_t byteSize = static_cast<uint32_t>(byteSizeSz);

    if (!tex || curW != img.width || curH != img.height) {
        if (tex) SDL_ReleaseGPUTexture(m_device, tex);
        tex = nullptr;
        curW = 0;
        curH = 0;

        SDL_GPUTextureCreateInfo td{};
        td.type = SDL_GPU_TEXTURETYPE_2D;
        td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        td.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
        td.width = img.width;
        td.height = img.height;
        td.layer_count_or_depth = 1;
        td.num_levels = 1;
        td.sample_count = SDL_GPU_SAMPLECOUNT_1;

        tex = SDL_CreateGPUTexture(m_device, &td);
        if (!tex) return false;
        curW = img.width;
        curH = img.height;
    }

    if (byteSize > m_transferCapacityBytes) {
        if (m_transferBuffer) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        m_transferBuffer = nullptr;
        m_transferCapacityBytes = 0;

        const uint32_t newCap = std::max(byteSize, 64u * 1024u);
        SDL_GPUTransferBufferCreateInfo tbInfo{};
        tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
        tbInfo.size = newCap;
        m_transferBuffer = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
        if (!m_transferBuffer) return false;
        m_transferCapacityBytes = newCap;
    }

    void* mapped = SDL_MapGPUTransferBuffer(m_device, m_transferBuffer, true);
    if (!mapped) return false;
    std::memcpy(mapped, img.rgba.data(), byteSize);
    SDL_UnmapGPUTransferBuffer(m_device, m_transferBuffer);

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) return false;

    SDL_GPUTextureTransferInfo src{};
    src.transfer_buffer = m_transferBuffer;
    src.offset = 0;
    src.pixels_per_row = img.width;
    src.rows_per_layer = img.height;

    SDL_GPUTextureRegion dst{};
    dst.texture = tex;
    dst.w = img.width;
    dst.h = img.height;
    dst.d = 1;

    SDL_UploadToGPUTexture(copyPass, &src, &dst, true);
    SDL_EndGPUCopyPass(copyPass);
    return true;
}

void SubtitleRendererGpu::drawQuad(SDL_GPUCommandBuffer* cmd,
                                   SDL_GPUTexture* target,
                                   float vpW,
                                   float vpH,
                                   SDL_GPUTexture* tex,
                                   float leftPx,
                                   float topPx,
                                   float drawW,
                                   float drawH,
                                   float opacity) {
    if (!cmd || !target || !tex || !m_pipeline) return;

    SubConstantBuffer cb{};
    cb.rect[0] = (leftPx / vpW) * 2.0f - 1.0f;
    cb.rect[1] = 1.0f - (topPx / vpH) * 2.0f;
    cb.rect[2] = ((leftPx + drawW) / vpW) * 2.0f - 1.0f;
    cb.rect[3] = 1.0f - ((topPx + drawH) / vpH) * 2.0f;
    cb.opacity = std::clamp(opacity, 0.0f, 1.0f);

    SDL_GPUColorTargetInfo ct{};
    ct.texture = target;
    ct.load_op = SDL_GPU_LOADOP_LOAD;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!pass) return;

    const SDL_GPUViewport vp{0.0f, 0.0f, vpW, vpH, 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &vp);
    SDL_BindGPUGraphicsPipeline(pass, m_pipeline);
    SDL_PushGPUVertexUniformData(cmd, 0, &cb, sizeof(cb));
    SDL_PushGPUFragmentUniformData(cmd, 0, &cb, sizeof(cb));

    SDL_GPUTextureSamplerBinding binding{tex, m_sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 4, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

void SubtitleRendererGpu::draw(SDL_GPUCommandBuffer* cmd,
                               SDL_GPUTexture* target,
                               float vpW,
                               float vpH,
                               const std::vector<std::string>& lines,
                               float alpha,
                               const SubtitleStyleConfig& style) {
    if (!m_initialized || !cmd || !target || !style.show || lines.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || !std::isfinite(alpha) ||
        alpha <= 0.001f || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    const bool dirty = (m_cachedLines != lines) ||
                       (m_cachedVpW != vpW) ||
                       (m_cachedVpH != vpH) ||
                       (m_cachedSize != style.size) ||
                       (m_cachedPosX != style.posX) ||
                       (m_cachedPosY != style.posY) ||
                       (m_cachedColor != style.color);
    if (dirty) {
        RasterImage img;
        float leftPx = 0.0f, topPx = 0.0f, drawW = 0.0f, drawH = 0.0f;
        if (!m_rasterizer.rasterizeSubtitle(vpW, vpH, lines, style, img, leftPx, topPx, drawW, drawH) ||
            !uploadImage(cmd, img, m_outTex, m_texW, m_texH)) {
            m_cachedLines.clear();
            return;
        }
        m_drawLeftPx = leftPx;
        m_drawTopPx = topPx;
        m_drawW = drawW;
        m_drawH = drawH;
        m_cachedLines = lines;
        m_cachedVpW = vpW;
        m_cachedVpH = vpH;
        m_cachedSize = style.size;
        m_cachedPosX = style.posX;
        m_cachedPosY = style.posY;
        m_cachedColor = style.color;
        ++m_rasterizeCount;
    }

    drawQuad(cmd, target, vpW, vpH, m_outTex, m_drawLeftPx, m_drawTopPx, m_drawW, m_drawH, alpha);
}

void SubtitleRendererGpu::drawCornerHud(SDL_GPUCommandBuffer* cmd,
                                        SDL_GPUTexture* target,
                                        float vpW,
                                        float vpH,
                                        const std::string& text) {
    if (!m_initialized || !cmd || !target || text.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    if (text != m_cachedHudText || !m_hudTex) {
        RasterImage img;
        if (!m_rasterizer.rasterizeCornerHud(text, img) ||
            !uploadImage(cmd, img, m_hudTex, m_hudW, m_hudH)) {
            m_cachedHudText.clear();
            return;
        }
        m_cachedHudText = text;
    }

    const float left = vpW - static_cast<float>(m_hudW) - 14.0f;
    const float top = 14.0f;
    drawQuad(cmd, target, vpW, vpH, m_hudTex,
             left, top, static_cast<float>(m_hudW), static_cast<float>(m_hudH), 1.0f);
}

void SubtitleRendererGpu::drawSpeechBubble(SDL_GPUCommandBuffer* cmd,
                                           SDL_GPUTexture* target,
                                           float vpW,
                                           float vpH,
                                           const std::string& text,
                                           float anchorX,
                                           float anchorY,
                                           float alpha,
                                           const SpeechBubbleStyle& style) {
    if (!m_initialized || !cmd || !target || text.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || !std::isfinite(alpha) ||
        alpha <= 0.001f || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    const int dpiBucket = static_cast<int>(std::lround(std::clamp(style.dpiScale, 0.75f, 2.0f) * 20.0f));
    const int vpWBucket = static_cast<int>(std::lround(vpW / 16.0f));
    const bool dirty = !m_bubbleTex ||
                       (m_cachedBubbleText != text) ||
                       (m_cachedBubbleSpeaker != style.speaker) ||
                       (m_cachedBubbleStyle != style.style) ||
                       (m_cachedBubbleTail != style.tailSide) ||
                       (m_cachedBubblePlana != style.isPlana) ||
                       (m_cachedBubbleThemePlana != style.themeIsPlana) ||
                       (m_cachedBubbleCloseUp != style.isCloseUp) ||
                       (m_cachedBubbleDpiBucket != dpiBucket) ||
                       (style.isCloseUp && m_cachedBubbleVpWBucket != vpWBucket);
    if (dirty) {
        SpeechBubbleStyle effStyle = style;
        effStyle.viewportW = vpW;
        RasterImage img;
        float tipX = 0.0f, tipY = 0.0f;
        if (!m_rasterizer.rasterizeSpeechBubble(text, effStyle, img, tipX, tipY) ||
            !uploadImage(cmd, img, m_bubbleTex, m_bubbleW, m_bubbleH)) {
            m_cachedBubbleText.clear();
            return;
        }
        m_bubbleTipX = tipX;
        m_bubbleTipY = tipY;
        m_cachedBubbleText = text;
        m_cachedBubbleSpeaker = style.speaker;
        m_cachedBubbleStyle = style.style;
        m_cachedBubbleTail = style.tailSide;
        m_cachedBubblePlana = style.isPlana;
        m_cachedBubbleThemePlana = style.themeIsPlana;
        m_cachedBubbleCloseUp = style.isCloseUp;
        m_cachedBubbleDpiBucket = dpiBucket;
        m_cachedBubbleVpWBucket = vpWBucket;
        ++m_rasterizeCount;
    }
    if (!m_bubbleTex || m_bubbleW == 0 || m_bubbleH == 0) return;

    const float drawW = static_cast<float>(m_bubbleW);
    const float drawH = static_cast<float>(m_bubbleH);
    float left = anchorX - m_bubbleTipX;
    float top = anchorY - m_bubbleTipY;
    left = std::clamp(left, 8.0f, std::max(8.0f, vpW - drawW - 8.0f));
    top = std::clamp(top, 8.0f, std::max(8.0f, vpH - drawH - 8.0f));
    drawQuad(cmd, target, vpW, vpH, m_bubbleTex, left, top, drawW, drawH, alpha);
}

void SubtitleRendererGpu::releaseDebugHitboxResources() {
    if (m_debugTex) {
        if (m_device) SDL_ReleaseGPUTexture(m_device, m_debugTex);
        m_debugTex = nullptr;
    }
    m_debugW = 0;
    m_debugH = 0;
    if (m_transferBuffer && m_transferCapacityBytes > 1024u * 1024u) {
        if (m_device) SDL_ReleaseGPUTransferBuffer(m_device, m_transferBuffer);
        m_transferBuffer = nullptr;
        m_transferCapacityBytes = 0;
    }
}

void SubtitleRendererGpu::computeSubtitlePreviewRect(float vpW,
                                                     float vpH,
                                                     const SubtitleStyleConfig& style,
                                                     float& outX,
                                                     float& outY,
                                                     float& outW,
                                                     float& outH) {
    OverlayRasterizer::computeSubtitlePreviewRect(vpW, vpH, style, outX, outY, outW, outH);
}

void SubtitleRendererGpu::drawDebugHitboxes(SDL_GPUCommandBuffer* cmd,
                                            SDL_GPUTexture* target,
                                            float vpW,
                                            float vpH,
                                            const std::vector<DebugHitboxRect>& boxes,
                                            bool editMode,
                                            const std::string& activeKey,
                                            int activeHandle,
                                            const SubtitleStyleConfig* subStyle,
                                            bool subActive) {
    if (!m_initialized || !cmd || !target || vpW <= 1.0f || vpH <= 1.0f || (boxes.empty() && !editMode)) return;

    RasterImage img;
    if (!m_rasterizer.rasterizeDebugHitboxes(vpW, vpH, boxes, editMode, activeKey, activeHandle,
                                             subStyle, subActive, img) ||
        !uploadImage(cmd, img, m_debugTex, m_debugW, m_debugH)) {
        return;
    }

    drawQuad(cmd, target, vpW, vpH, m_debugTex, 0.0f, 0.0f, vpW, vpH, 1.0f);
}

} // namespace ba
