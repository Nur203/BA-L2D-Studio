#pragma once

#include "gfx/VfxLayersCore.h"

#include <SDL3/SDL_gpu.h>

#include <vector>

namespace ba {

class VfxLayersGpu : public VfxLayersCore {
public:
    VfxLayersGpu() = default;
    ~VfxLayersGpu();

    VfxLayersGpu(const VfxLayersGpu&) = delete;
    VfxLayersGpu& operator=(const VfxLayersGpu&) = delete;

    bool init(SDL_GPUDevice* device,
              SDL_GPUTextureFormat targetFormat,
              SDL_GPUSampleCount sampleCount = SDL_GPU_SAMPLECOUNT_1);
    void shutdown();

    SDL_GPUTextureFormat targetFormat() const { return m_targetFormat; }
    SDL_GPUSampleCount sampleCount() const { return m_sampleCount; }

    void draw(SDL_GPUCommandBuffer* cmd,
              SDL_GPUTexture* target,
              float vpW,
              float vpH,
              float fadeOutAmount,
              const MaskLagOffset& maskLag,
              float l2dScale = 0.8f);

private:
    void releaseGpuResources();
    bool createPipelines(SDL_GPUTextureFormat targetFormat, SDL_GPUSampleCount sampleCount);

    SDL_GPUDevice* m_device = nullptr;
    SDL_GPUTextureFormat m_targetFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUSampleCount m_sampleCount = SDL_GPU_SAMPLECOUNT_1;
    SDL_GPUGraphicsPipeline* m_bokehPipeline = nullptr;
    SDL_GPUGraphicsPipeline* m_glitterPipeline = nullptr;
    SDL_GPUBuffer* m_vb = nullptr;
    SDL_GPUTransferBuffer* m_transferBuffer = nullptr;

    std::vector<VfxVertex> m_bokehVerts;
    std::vector<VfxVertex> m_glitterVerts;
};

} // namespace ba
