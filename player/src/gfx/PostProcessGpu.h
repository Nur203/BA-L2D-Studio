#pragma once

#include "core/CharacterConfig.h"

#include <SDL3/SDL_gpu.h>

#include <cstdint>

namespace ba {

class PostProcessGpu {
public:
    PostProcessGpu() = default;
    ~PostProcessGpu();

    PostProcessGpu(const PostProcessGpu&) = delete;
    PostProcessGpu& operator=(const PostProcessGpu&) = delete;

    bool init(SDL_GPUDevice* device,
              SDL_GPUTextureFormat backbufferFormat,
              uint32_t width,
              uint32_t height);
    void shutdown();

    void resize(uint32_t width, uint32_t height);

    bool isBypassed(const PostProcessParams& params, bool enableEffects) const;

    bool prepareTargets(const PostProcessParams& params);
    void beginScenePass(SDL_GPUCommandBuffer* cmd,
                        const float clearColor[4],
                        const PostProcessParams& params);

    void playStartIntro(const PostProcessParams& params, float durationSec = 1.4f);
    void updateIntro(float dt, bool paused, const PostProcessParams& params);
    void stopIntro(const PostProcessParams& params);

    void resolveToBackbuffer(SDL_GPUCommandBuffer* cmd,
                             SDL_GPUTexture* backbuffer,
                             const PostProcessParams& params,
                             bool enableEffects,
                             const SDL_GPUViewport* destViewport = nullptr,
                             const float* clearColor = nullptr);

    bool isReady() const { return m_sceneTex != nullptr && m_pipeline != nullptr; }
    bool isHdr() const { return m_format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT; }
    bool isMsaaActive() const { return m_msaaAllocated; }
    uint32_t msaaSampleCount() const { return m_msaaAllocated ? m_msaaSampleCount : 1u; }
    SDL_GPUSampleCount msaaSampleCountEnum() const { return m_msaaAllocated ? m_msaaSampleCountEnum : SDL_GPU_SAMPLECOUNT_1; }
    SDL_GPUTextureFormat sceneFormat() const { return m_format; }
    const char* bufferLabel() const { return isHdr() ? "HDR 16F" : "8-bit"; }

    bool isIntroActive() const { return m_introActive; }
    float currentExposure() const { return m_currentExposure; }
    float currentDofRadius() const { return m_currentDofRadius; }
    float currentColorFilterWeight() const { return m_currentColorFilterWeight; }

    SDL_GPUTexture* sceneTarget() const { return (m_renderedToMsaa && m_msaaTex) ? m_msaaTex : m_sceneTex; }
    SDL_GPUTexture* resolvedSceneTexture() const { return m_sceneTex; }

private:
    bool ensureTargets(uint32_t width, uint32_t height, bool wantHdr, bool wantMsaa);
    void releaseTargets();
    bool createPipeline(SDL_GPUTextureFormat backbufferFormat);

    SDL_GPUDevice* m_device = nullptr;
    SDL_GPUTextureFormat m_backbufferFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    SDL_GPUTextureFormat m_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    uint32_t m_msaaSampleCount = 1u;
    SDL_GPUSampleCount m_msaaSampleCountEnum = SDL_GPU_SAMPLECOUNT_1;
    bool m_msaaAllocated = false;
    bool m_renderedToMsaa = false;

    bool m_introActive = false;
    float m_introElapsed = 0.0f;
    float m_introDuration = 1.4f;
    float m_introPeakExposure = 0.0f;
    float m_introPeakBlur = 0.0f;
    float m_introEase = 0.0f;
    float m_currentExposure = 0.0f;
    float m_currentDofRadius = 0.0f;
    float m_currentColorFilterWeight = 1.0f;

    SDL_GPUTexture* m_msaaTex = nullptr;
    SDL_GPUTexture* m_sceneTex = nullptr;

    SDL_GPUGraphicsPipeline* m_pipeline = nullptr;
    SDL_GPUSampler* m_sampler = nullptr;
};

} // namespace ba
