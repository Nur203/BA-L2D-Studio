#pragma once

#include "core/CharacterConfig.h"
#include "gfx/OverlayRasterizer.h"

#include <SDL3/SDL_gpu.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ba {

struct DebugHitboxRect;

class SubtitleRendererGpu {
public:
    SubtitleRendererGpu();
    ~SubtitleRendererGpu();

    SubtitleRendererGpu(const SubtitleRendererGpu&) = delete;
    SubtitleRendererGpu& operator=(const SubtitleRendererGpu&) = delete;

    bool init(SDL_GPUDevice* device, SDL_GPUTextureFormat targetFormat);
    void shutdown();

    void draw(SDL_GPUCommandBuffer* cmd,
              SDL_GPUTexture* target,
              float vpW,
              float vpH,
              const std::vector<std::string>& lines,
              float alpha,
              const SubtitleStyleConfig& style);

    void drawCornerHud(SDL_GPUCommandBuffer* cmd,
                       SDL_GPUTexture* target,
                       float vpW,
                       float vpH,
                       const std::string& text);

    void drawSpeechBubble(SDL_GPUCommandBuffer* cmd,
                          SDL_GPUTexture* target,
                          float vpW,
                          float vpH,
                          const std::string& text,
                          float anchorX,
                          float anchorY,
                          float alpha,
                          const SpeechBubbleStyle& style);

    static void computeSubtitlePreviewRect(float vpW,
                                           float vpH,
                                           const SubtitleStyleConfig& style,
                                           float& outX,
                                           float& outY,
                                           float& outW,
                                           float& outH);

    void drawDebugHitboxes(SDL_GPUCommandBuffer* cmd,
                           SDL_GPUTexture* target,
                           float vpW,
                           float vpH,
                           const std::vector<DebugHitboxRect>& boxes,
                           bool editMode = false,
                           const std::string& activeKey = {},
                           int activeHandle = -1,
                           const SubtitleStyleConfig* subStyle = nullptr,
                           bool subActive = false);

    void releaseDebugHitboxResources();

    bool isReady() const { return m_initialized; }
    uint32_t cachedWidth() const { return m_texW; }
    uint32_t cachedHeight() const { return m_texH; }
    uint64_t rasterizeCount() const { return m_rasterizeCount; }

private:
    bool createGpuResources(SDL_GPUTextureFormat targetFormat);
    bool uploadImage(SDL_GPUCommandBuffer* cmd,
                     const RasterImage& img,
                     SDL_GPUTexture*& tex,
                     uint32_t& curW,
                     uint32_t& curH);
    void drawQuad(SDL_GPUCommandBuffer* cmd,
                  SDL_GPUTexture* target,
                  float vpW,
                  float vpH,
                  SDL_GPUTexture* tex,
                  float leftPx,
                  float topPx,
                  float drawW,
                  float drawH,
                  float opacity);

    SDL_GPUDevice* m_device = nullptr;
    OverlayRasterizer m_rasterizer;

    SDL_GPUGraphicsPipeline* m_pipeline = nullptr;
    SDL_GPUSampler* m_sampler = nullptr;
    SDL_GPUTransferBuffer* m_transferBuffer = nullptr;
    uint32_t m_transferCapacityBytes = 0;

    SDL_GPUTexture* m_outTex = nullptr;
    SDL_GPUTexture* m_hudTex = nullptr;
    uint32_t m_hudW = 0;
    uint32_t m_hudH = 0;
    std::string m_cachedHudText;

    SDL_GPUTexture* m_bubbleTex = nullptr;
    uint32_t m_bubbleW = 0;
    uint32_t m_bubbleH = 0;
    float m_bubbleTipX = 0.0f;
    float m_bubbleTipY = 0.0f;
    std::string m_cachedBubbleText;
    std::string m_cachedBubbleSpeaker;
    std::string m_cachedBubbleStyle;
    int m_cachedBubbleTail = -99;
    bool m_cachedBubblePlana = false;
    bool m_cachedBubbleThemePlana = false;
    bool m_cachedBubbleCloseUp = false;
    int m_cachedBubbleDpiBucket = 0;
    int m_cachedBubbleVpWBucket = 0;

    SDL_GPUTexture* m_debugTex = nullptr;
    uint32_t m_debugW = 0;
    uint32_t m_debugH = 0;

    bool m_initialized = false;

    uint32_t m_texW = 0;
    uint32_t m_texH = 0;
    float m_drawLeftPx = 0.0f;
    float m_drawTopPx = 0.0f;
    float m_drawW = 0.0f;
    float m_drawH = 0.0f;

    std::vector<std::string> m_cachedLines;
    float m_cachedVpW = 0.0f;
    float m_cachedVpH = 0.0f;
    float m_cachedSize = 0.0f;
    float m_cachedPosX = 0.0f;
    float m_cachedPosY = 0.0f;
    std::array<float, 3> m_cachedColor = {0.0f, 0.0f, 0.0f};
    uint64_t m_rasterizeCount = 0;
};

} // namespace ba
