#pragma once

#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_video.h>

#include <cstdint>
#include <span>

namespace ba {

SDL_GPUShader* createGpuShader(SDL_GPUDevice* device,
                               std::span<const uint8_t> spirv,
                               std::span<const uint8_t> dxil,
                               const char* entrypoint,
                               SDL_GPUShaderStage stage,
                               uint32_t numSamplers = 0,
                               uint32_t numUniformBuffers = 0,
                               const char* logTag = "GpuShader");

class GpuContext {
public:
    GpuContext() = default;
    ~GpuContext();

    GpuContext(const GpuContext&) = delete;
    GpuContext& operator=(const GpuContext&) = delete;

    bool init(SDL_Window* window, uint32_t width, uint32_t height,
              bool preferDiscreteGpu = false, bool debugMode = false,
              const char* preferredDriver = nullptr,
              bool preferUncapped = false);
    void shutdown();

    bool setPresentMode(bool preferUncapped);
    void resize(uint32_t width, uint32_t height);

    SDL_GPUCommandBuffer* acquireCommandBuffer();
    bool acquireSwapchainTexture(SDL_GPUCommandBuffer* cmd,
                                 SDL_GPUTexture** outTexture,
                                 uint32_t* outWidth = nullptr,
                                 uint32_t* outHeight = nullptr);
    bool submit(SDL_GPUCommandBuffer* cmd);

    SDL_GPUDevice* device() const { return m_device; }
    SDL_Window* window() const { return m_window; }
    SDL_GPUTextureFormat swapchainFormat() const { return m_swapchainFormat; }
    const char* backendName() const;
    uint32_t width() const { return m_width; }
    uint32_t height() const { return m_height; }

private:
    SDL_GPUDevice* m_device = nullptr;
    SDL_Window* m_window = nullptr;
    SDL_GPUTextureFormat m_swapchainFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
};

} // namespace ba
