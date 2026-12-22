#pragma once
// Adapted from CialloKing/ba-click-fx-desktop (GPL-2.0).
// Renders authentic Blue Archive click/ring/shard/trail + Unity Bloom onto the
// SDL3 GPU backbuffer with premultiplied-alpha composite (0 draws when idle).

#include "bafx/core/theme_color.hpp"
#include "bafx/core/unity_bloom.hpp"
#include "bafx/fx/simulation_runtime.hpp"
#include "bafx/fx_vertices.hpp"

#include <SDL3/SDL_gpu.h>

#include <cstdint>
#include <span>
#include <vector>

namespace ba {

class ClickFxGpu {
public:
    ClickFxGpu();
    ~ClickFxGpu();

    ClickFxGpu(const ClickFxGpu&) = delete;
    ClickFxGpu& operator=(const ClickFxGpu&) = delete;

    bool init(SDL_GPUDevice* device,
              SDL_GPUTextureFormat backbufferFormat,
              uint32_t width,
              uint32_t height);
    void shutdown();
    void resize(uint32_t width, uint32_t height);

    void setEnabled(bool enabled);
    void setClickEnabled(bool enabled);
    void setTrailEnabled(bool enabled);
    void setEcoMode(bool eco);
    void setPaused(bool paused);

    bool isEnabled() const { return m_enabled; }
    bool isClickEnabled() const { return m_clickEnabled; }
    bool isTrailEnabled() const { return m_trailEnabled; }
    bool isEcoMode() const { return m_ecoMode; }

    void onPointerDown(float x, float y, uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void onPointerMove(float x, float y, uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void onPointerUp(uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void clearPointers();
    void clear();
    void boom(float x, float y);

    void update(float dtSec);
    void draw(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* backbuffer);

    bool hasVisibleEffects() const;
    float bloomResolutionScale() const { return m_ecoMode ? 0.25f : 0.50f; }
    float bloomDiffusion() const { return m_ecoMode ? 5.0f : 7.0f; }
    size_t bloomLevelCount() const { return m_bloomPlan.mipCount; }
    uint32_t msaaSampleCount() const { return m_msaaSampleCount; }
    size_t activeWaveCount() const { return m_runtime.instanceCount(); }
    size_t activeShardCount() const;
    size_t activeTrailPoints() const;
    uint32_t lastDrawCalls() const { return m_lastDrawCalls; }

private:
    struct RenderTarget {
        uint32_t width = 0;
        uint32_t height = 0;
        SDL_GPUTexture* tex = nullptr;
    };

    struct DrawBatch {
        SDL_GPUGraphicsPipeline* pipe = nullptr;
        SDL_GPUTexture* tex = nullptr;
        SDL_GPUSampler* sampler = nullptr;
        uint32_t firstVertex = 0;
        uint32_t vertexCount = 0;
    };

    bool createPipelines();
    bool createSamplers();
    bool loadPackedTextures();
    bool ensureVertexBuffer(uint32_t byteSize);
    bool uploadFrameVertices(SDL_GPUCommandBuffer* cmd);
    void updateBloomPlan();
    bool allocateTargets();
    void releaseTargets();
    bool createRt(RenderTarget& rt, uint32_t w, uint32_t h);
    void syncLayerVisibility();
    void advanceEventClock(double eventTimeSec);

    bafx::fx::Viewport viewport() const { return {m_width, m_height}; }

    void queueVertices(std::span<const bafx::fx::geometry::SpriteVertex> verts,
                       SDL_GPUGraphicsPipeline* pipe,
                       SDL_GPUTexture* tex,
                       SDL_GPUSampler* sampler);

    void drawFullscreenPass(SDL_GPUCommandBuffer* cmd,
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
                            const SDL_Rect* scissorRect = nullptr);

    SDL_GPUDevice* m_device = nullptr;
    SDL_GPUTextureFormat m_backbufferFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureFormat m_rtFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    bool m_enabled = true;
    bool m_clickEnabled = true;
    bool m_trailEnabled = true;
    bool m_ecoMode = false;
    bool m_paused = false;
    bool m_pointerHeld = false;
    uint32_t m_activePointerId = 0;

    // Quadratic Bezier midpoint spline state matching WebGL useBaClickFx.js
    bool m_hasSpline = false;
    float m_splineLastRawX = 0.0f;
    float m_splineLastRawY = 0.0f;
    float m_splineLastMidX = 0.0f;
    float m_splineLastMidY = 0.0f;
    double m_lastEventTimeSec = -1.0;

    bafx::fx::SimulationRuntime m_runtime;
    bafx::fx::FrameSnapshotWorkspace m_snapshotWorkspace;
    bafx::fx::geometry::TrailVertexWorkspace m_trailWorkspace;
    bafx::core::RelativeOklchTheme m_theme;
    bafx::core::UnityBloomPlan m_bloomPlan{};
    bafx::fx::SimulationTime m_simTime{0};
    uint32_t m_lastDrawCalls = 0;

    // Lazy RT pool & per-frame active bounding box for dynamic scissor composite
    bool m_targetsAllocated = false;
    float m_idleSeconds = 0.0f;
    bool m_hasBounds = false;
    float m_fxMinX = 0.0f;
    float m_fxMinY = 0.0f;
    float m_fxMaxX = 0.0f;
    float m_fxMaxY = 0.0f;

    std::vector<bafx::fx::geometry::SpriteVertex> m_frameVerts;
    std::vector<DrawBatch> m_batches;

    RenderTarget m_directRt;
    uint32_t m_msaaSampleCount = 1;
    std::vector<RenderTarget> m_bloomDown;
    std::vector<RenderTarget> m_bloomUp;

    SDL_GPUTexture* m_texCircle = nullptr;
    SDL_GPUTexture* m_texRing = nullptr;
    SDL_GPUTexture* m_texTriangle = nullptr;
    SDL_GPUTexture* m_texTrail = nullptr;

    SDL_GPUGraphicsPipeline* m_pipeCross = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeDissolve = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeAdditive = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeTrail = nullptr;
    SDL_GPUGraphicsPipeline* m_pipePrefilter = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeDown = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeUp = nullptr;
    SDL_GPUGraphicsPipeline* m_pipeFinal = nullptr;

    SDL_GPUBuffer* m_vb = nullptr;
    SDL_GPUTransferBuffer* m_transferBuffer = nullptr;
    uint32_t m_vbCapacityBytes = 0;
    uint32_t m_transferCapacityBytes = 0;

    SDL_GPUSampler* m_samplerClamp = nullptr;
    SDL_GPUSampler* m_samplerRepeat = nullptr;
};

} // namespace ba
