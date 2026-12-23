#pragma once

#include <SDL3/SDL_gpu.h>

#include <spine/SkeletonClipping.h>
#include <spine/Vector.h>

#include <cstdint>
#include <vector>

namespace spine {
class Skeleton;
}

namespace ba {

class SpineCharacter;
struct GpuTexture;

struct SpineGpuVertex {
    float x, y;
    float u, v;
    float r, g, b, a;
    float dr, dg, db, da;
};
static_assert(sizeof(SpineGpuVertex) == 48, "SpineGpuVertex must be 48 bytes");

struct SpineGpuRenderStats {
    uint32_t drawCalls = 0;
    uint32_t triangleCount = 0;
    uint32_t softMaskPasses = 0;
};

class SpineRendererGpu {
public:
    SpineRendererGpu() = default;
    ~SpineRendererGpu();

    SpineRendererGpu(const SpineRendererGpu&) = delete;
    SpineRendererGpu& operator=(const SpineRendererGpu&) = delete;

    bool init(SDL_GPUDevice* device,
              SDL_GPUTextureFormat targetFormat,
              SDL_GPUSampleCount sampleCount = SDL_GPU_SAMPLECOUNT_1,
              SDL_GPUTextureFormat fadeFormat = SDL_GPU_TEXTUREFORMAT_INVALID);
    void shutdown();

    SDL_GPUTextureFormat targetFormat() const { return m_targetFormat; }
    SDL_GPUSampleCount sampleCount() const { return m_sampleCount; }

    void drawCharacter(SDL_GPUCommandBuffer* cmd,
                       SDL_GPUTexture* target,
                       uint32_t canvasW,
                       uint32_t canvasH,
                       const SpineCharacter& character,
                       bool clearTarget = true,
                       const float clearRgba[4] = nullptr);

    void draw(SDL_GPUCommandBuffer* cmd,
              SDL_GPUTexture* target,
              uint32_t canvasW,
              uint32_t canvasH,
              spine::Skeleton& skeleton,
              const float viewProj[16],
              bool premultipliedAlpha,
              bool clearTarget = false,
              const float clearRgba[4] = nullptr);

    void drawFullscreenOverlay(SDL_GPUCommandBuffer* cmd,
                               SDL_GPUTexture* target,
                               uint32_t w,
                               uint32_t h,
                               const float rgba[4],
                               const SDL_GPUViewport* viewport = nullptr);

    const SpineGpuRenderStats& lastStats() const { return m_stats; }

private:
    struct MvpMatrix {
        float m[16];
    };

    struct DrawBatch {
        GpuTexture* tex = nullptr;
        uint32_t firstIndex = 0;
        uint32_t indexCount = 0;
        uint32_t mvpIndex = 0;
        int blendMode = 0;
        bool pma = false;
    };

    enum class RenderOpKind : uint8_t {
        MainBatches,
        SoftMaskPass
    };

    struct RenderOp {
        RenderOpKind kind = RenderOpKind::MainBatches;
        uint32_t batchStart = 0;
        uint32_t batchCount = 0;
        uint32_t lightBatchStart = 0;
        uint32_t lightBatchCount = 0;
        float softness = 0.35f;
    };

    bool createPipelines(SDL_GPUTextureFormat targetFormat,
                         SDL_GPUSampleCount sampleCount,
                         SDL_GPUTextureFormat fadeFormat);
    bool ensureBuffers(uint32_t vbBytes, uint32_t ibBytes);
    bool uploadGeometry(SDL_GPUCommandBuffer* cmd);
    bool ensureSoftMaskTargets(uint32_t canvasW, uint32_t canvasH);
    void releaseSoftMaskTargets();

    void collectSlotRange(spine::Skeleton& skeleton,
                          uint32_t mvpIndex,
                          bool pma,
                          int startIdx,
                          int endIdx);

    void collectMainRange(spine::Skeleton& skeleton,
                          uint32_t mvpIndex,
                          bool pma,
                          int startIdx,
                          int endIdx);

    void collectMaskedRange(spine::Skeleton& skeleton,
                            uint32_t mvpIndex,
                            bool pma,
                            int maskSlotIdx,
                            int startIdx,
                            int endIdx,
                            float softness,
                            uint32_t canvasW,
                            uint32_t canvasH);

    void executeBatches(SDL_GPUCommandBuffer* cmd,
                        SDL_GPURenderPass* pass,
                        uint32_t startBatch,
                        uint32_t count,
                        bool use1xPipeline = false);

    void renderOps(SDL_GPUCommandBuffer* cmd,
                   SDL_GPUTexture* target,
                   uint32_t canvasW,
                   uint32_t canvasH,
                   bool clearTarget,
                   const float clearRgba[4]);

    SDL_GPUDevice* m_device = nullptr;
    SDL_GPUTextureFormat m_targetFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount m_sampleCount = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUGraphicsPipeline* m_pipelines[2][4]{};   // [pma][Normal, Additive, Multiply, Screen] at m_sampleCount
    SDL_GPUGraphicsPipeline* m_pipelines1x[2][4]{}; // non-null only when m_sampleCount != 1x (for 1x soft-mask RTs)
    SDL_GPUGraphicsPipeline* m_softMaskCompositePipeline = nullptr;
    SDL_GPUGraphicsPipeline* m_fadeOverlayPipeline = nullptr;
    SDL_GPUSampler* m_linearSampler = nullptr;

    SDL_GPUBuffer* m_vb = nullptr;
    SDL_GPUBuffer* m_ib = nullptr;
    SDL_GPUTransferBuffer* m_transferBuffer = nullptr;
    uint32_t m_vbCapacityBytes = 0;
    uint32_t m_ibCapacityBytes = 0;
    uint32_t m_transferCapacityBytes = 0;

    SDL_GPUTexture* m_maskTex = nullptr;
    SDL_GPUTexture* m_lightTex = nullptr;
    uint32_t m_smWidth = 0;
    uint32_t m_smHeight = 0;
    uint32_t m_maskWidth = 0;
    uint32_t m_maskHeight = 0;

    std::vector<SpineGpuVertex> m_vertices;
    std::vector<uint32_t> m_indices;
    std::vector<MvpMatrix> m_mvps;
    std::vector<DrawBatch> m_batches;
    std::vector<RenderOp> m_ops;
    spine::Vector<float> m_worldVertices;
    spine::SkeletonClipping m_clipper;
    SpineGpuRenderStats m_stats;
};

} // namespace ba
