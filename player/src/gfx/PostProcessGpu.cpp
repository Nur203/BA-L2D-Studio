#include "EmbeddedSpirvShaders.h"
#include "gfx/GpuContext.h"
#include "gfx/PostProcessGpu.h"

#include <SDL3/SDL_error.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <span>

namespace ba {

namespace {

struct alignas(16) PostProcessCBData {
    float texelSize[2];
    int   useLinear;
    int   useColorAdj;

    float postExposure;
    float contrast;
    float saturation;
    int   useLGG;

    float colorFilter[4];
    float lift[4];
    float gamma[4];
    float gain[4];

    int   useCA;
    float caIntensity;
    int   useDOF;
    float dofRadius;

    int   usePanini;
    float paniniDistance;
    float paniniCrop;
    float pad0;
};

} // namespace

PostProcessGpu::~PostProcessGpu() {
    shutdown();
}

bool PostProcessGpu::init(SDL_GPUDevice* device,
                          SDL_GPUTextureFormat backbufferFormat,
                          uint32_t width,
                          uint32_t height) {
    shutdown();
    if (!device || backbufferFormat == SDL_GPU_TEXTUREFORMAT_INVALID) return false;
    m_device = device;
    m_backbufferFormat = backbufferFormat;

    if (!createPipeline(backbufferFormat)) {
        shutdown();
        return false;
    }

    SDL_GPUSamplerCreateInfo samp{};
    samp.min_filter = SDL_GPU_FILTER_LINEAR;
    samp.mag_filter = SDL_GPU_FILTER_LINEAR;
    samp.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    samp.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    samp.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    samp.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    m_sampler = SDL_CreateGPUSampler(m_device, &samp);
    if (!m_sampler) {
        std::fprintf(stderr, "[PostProcessGpu] SDL_CreateGPUSampler failed: %s\n", SDL_GetError());
        shutdown();
        return false;
    }

    if (!ensureTargets(width > 0 ? width : 1280u, height > 0 ? height : 720u, true, true)) {
        shutdown();
        return false;
    }

    return true;
}

void PostProcessGpu::shutdown() {
    releaseTargets();
    if (m_device) {
        if (m_sampler) SDL_ReleaseGPUSampler(m_device, m_sampler);
        if (m_pipeline) SDL_ReleaseGPUGraphicsPipeline(m_device, m_pipeline);
    }
    m_sampler = nullptr;
    m_pipeline = nullptr;
    m_width = 0;
    m_height = 0;
    m_format = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_backbufferFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_msaaSampleCount = 1u;
    m_msaaSampleCountEnum = SDL_GPU_SAMPLECOUNT_1;
    m_msaaAllocated = false;
    m_renderedToMsaa = false;
    m_introActive = false;
    m_currentExposure = 0.0f;
    m_currentDofRadius = 0.0f;
    m_currentColorFilterWeight = 1.0f;
    m_device = nullptr;
}

void PostProcessGpu::resize(uint32_t width, uint32_t height) {
    if (!m_device || width == 0 || height == 0) return;
    if (width == m_width && height == m_height) return;
    const bool keepHdr = (m_format == SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT);
    ensureTargets(width, height, keepHdr, m_msaaAllocated);
}

void PostProcessGpu::releaseTargets() {
    if (m_device) {
        if (m_sceneTex) SDL_ReleaseGPUTexture(m_device, m_sceneTex);
        if (m_msaaTex) SDL_ReleaseGPUTexture(m_device, m_msaaTex);
    }
    m_sceneTex = nullptr;
    m_msaaTex = nullptr;
    m_msaaAllocated = false;
    m_msaaSampleCount = 1u;
    m_msaaSampleCountEnum = SDL_GPU_SAMPLECOUNT_1;
    m_renderedToMsaa = false;
}

bool PostProcessGpu::ensureTargets(uint32_t width, uint32_t height, bool wantHdr, bool wantMsaa) {
    if (!m_device || width == 0 || height == 0) return false;
    const SDL_GPUTextureFormat desiredFmt =
        wantHdr ? SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    if (m_sceneTex && width == m_width && height == m_height &&
        desiredFmt == m_format && wantMsaa == m_msaaAllocated) {
        return true;
    }

    releaseTargets();
    m_width = width;
    m_height = height;

    const SDL_GPUTextureUsageFlags sceneUsage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    auto allocateSingle = [&](SDL_GPUTextureFormat fmt) -> bool {
        if (!SDL_GPUTextureSupportsFormat(m_device, fmt, SDL_GPU_TEXTURETYPE_2D, sceneUsage)) {
            return false;
        }
        SDL_GPUTextureCreateInfo desc{};
        desc.type = SDL_GPU_TEXTURETYPE_2D;
        desc.format = fmt;
        desc.usage = sceneUsage;
        desc.width = m_width;
        desc.height = m_height;
        desc.layer_count_or_depth = 1;
        desc.num_levels = 1;
        desc.sample_count = SDL_GPU_SAMPLECOUNT_1;
        m_sceneTex = SDL_CreateGPUTexture(m_device, &desc);
        if (!m_sceneTex) return false;
        m_format = fmt;
        return true;
    };

    if (!allocateSingle(desiredFmt)) {
        if (desiredFmt == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM ||
            !allocateSingle(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM)) {
            m_format = SDL_GPU_TEXTUREFORMAT_INVALID;
            return false;
        }
    }

    if (wantMsaa) {
        struct SampleOpt {
            SDL_GPUSampleCount sc;
            uint32_t count;
        };
        const SampleOpt opts[] = {
            {SDL_GPU_SAMPLECOUNT_4, 4u},
            {SDL_GPU_SAMPLECOUNT_2, 2u},
        };
        for (const auto& opt : opts) {
            if (!SDL_GPUTextureSupportsSampleCount(m_device, m_format, opt.sc)) continue;
            SDL_GPUTextureCreateInfo msaaDesc{};
            msaaDesc.type = SDL_GPU_TEXTURETYPE_2D;
            msaaDesc.format = m_format;
            msaaDesc.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
            msaaDesc.width = m_width;
            msaaDesc.height = m_height;
            msaaDesc.layer_count_or_depth = 1;
            msaaDesc.num_levels = 1;
            msaaDesc.sample_count = opt.sc;
            m_msaaTex = SDL_CreateGPUTexture(m_device, &msaaDesc);
            if (m_msaaTex) {
                m_msaaAllocated = true;
                m_msaaSampleCount = opt.count;
                m_msaaSampleCountEnum = opt.sc;
                break;
            }
        }
    }

    SDL_ClearError();
    return true;
}

bool PostProcessGpu::createPipeline(SDL_GPUTextureFormat backbufferFormat) {
    SDL_GPUShader* vs = createGpuShader(m_device, ba::spirv::kPostProcessVSMain, ba::dxil::kPostProcessVSMain,
                                        "VSMain", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0, "PostProcessGpu");
    SDL_GPUShader* ps = createGpuShader(m_device, ba::spirv::kPostProcessPSMain, ba::dxil::kPostProcessPSMain,
                                        "PSMain", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1, "PostProcessGpu");
    if (!vs || !ps) {
        if (ps) SDL_ReleaseGPUShader(m_device, ps);
        if (vs) SDL_ReleaseGPUShader(m_device, vs);
        return false;
    }

    SDL_GPUColorTargetDescription colorDesc{};
    colorDesc.format = backbufferFormat;
    colorDesc.blend_state.color_write_mask = SDL_GPU_COLORCOMPONENT_R | SDL_GPU_COLORCOMPONENT_G
                                           | SDL_GPU_COLORCOMPONENT_B | SDL_GPU_COLORCOMPONENT_A;
    colorDesc.blend_state.enable_blend = false;

    SDL_GPUGraphicsPipelineCreateInfo pi{};
    pi.vertex_shader = vs;
    pi.fragment_shader = ps;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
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
        std::fprintf(stderr, "[PostProcessGpu] SDL_CreateGPUGraphicsPipeline failed: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

bool PostProcessGpu::isBypassed(const PostProcessParams& params, bool enableEffects) const {
    if (!enableEffects) return true;
    const bool effCA = !params.ecoMode && params.toggleCA;
    const bool effDOF = !params.ecoMode && params.toggleDOF;
    return !(params.useCA && effCA) &&
           !(params.useColorAdj && params.toggleColorAdj) &&
           !(params.useDOF && effDOF) &&
           !(params.useLGG && params.toggleLGG) &&
           !(params.usePanini && params.togglePanini) &&
           !m_introActive;
}

void PostProcessGpu::playStartIntro(const PostProcessParams& params, float durationSec) {
    m_introElapsed = 0.0f;
    m_introDuration = std::max(0.001f, durationSec);
    m_introPeakExposure = std::min(params.initialExposure, 3.2f);
    m_introPeakBlur = params.baseDofRadius * 4.0f;
    m_introEase = 1.0f;
    m_currentExposure = m_introPeakExposure;
    m_currentDofRadius = m_introPeakBlur;
    m_currentColorFilterWeight = 1.0f;
    m_introActive = (std::abs(m_introPeakExposure) > 0.0001f ||
                     m_introPeakBlur > 0.0001f ||
                     params.isIntroFlashVolume);
    if (!m_introActive) {
        m_introEase = 0.0f;
        m_currentExposure = 0.0f;
        m_currentDofRadius = 0.0f;
        m_currentColorFilterWeight = params.isIntroFlashVolume ? 0.0f : 1.0f;
    }
}

void PostProcessGpu::stopIntro(const PostProcessParams& params) {
    m_introActive = false;
    m_introEase = 0.0f;
    m_introElapsed = 0.0f;
    m_currentExposure = 0.0f;
    m_currentDofRadius = 0.0f;
    m_currentColorFilterWeight = params.isIntroFlashVolume ? 0.0f : 1.0f;
}

void PostProcessGpu::updateIntro(float dt, bool paused, const PostProcessParams& params) {
    if (!m_introActive || paused) return;
    m_introElapsed += std::max(0.0f, dt);
    const float t = std::clamp(m_introElapsed / m_introDuration, 0.0f, 1.0f);
    const float ease = std::pow(1.0f - t, 2.5f);
    m_introEase = ease;
    m_currentExposure = m_introPeakExposure * ease;
    m_currentDofRadius = m_introPeakBlur * ease;
    if (params.isIntroFlashVolume) m_currentColorFilterWeight = ease;
    if (t >= 1.0f) {
        m_introActive = false;
        m_introEase = 0.0f;
        m_currentExposure = 0.0f;
        m_currentDofRadius = 0.0f;
        if (params.isIntroFlashVolume) m_currentColorFilterWeight = 0.0f;
    }
}

bool PostProcessGpu::prepareTargets(const PostProcessParams& params) {
    const bool wantHdr = !params.ecoMode && params.toggleHdr;
    const bool wantMsaa = !params.ecoMode && params.toggleMsaa;
    if (!ensureTargets(m_width, m_height, wantHdr, wantMsaa) || !m_sceneTex) {
        m_renderedToMsaa = false;
        return false;
    }
    m_renderedToMsaa = (m_msaaAllocated && m_msaaTex != nullptr);
    return true;
}

void PostProcessGpu::beginScenePass(SDL_GPUCommandBuffer* cmd,
                                    const float clearColor[4],
                                    const PostProcessParams& params) {
    if (!cmd || !prepareTargets(params)) return;

    SDL_GPUColorTargetInfo ct{};
    ct.texture = sceneTarget();
    if (clearColor) {
        ct.clear_color = SDL_FColor{clearColor[0], clearColor[1], clearColor[2], clearColor[3]};
    }
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;

    if (SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr)) {
        SDL_EndGPURenderPass(pass);
    }
}

void PostProcessGpu::resolveToBackbuffer(SDL_GPUCommandBuffer* cmd,
                                         SDL_GPUTexture* backbuffer,
                                         const PostProcessParams& params,
                                         bool enableEffects,
                                         const SDL_GPUViewport* destViewport,
                                         const float* clearColor) {
    if (!cmd || !backbuffer || !m_sceneTex || !m_pipeline) return;

    if (m_renderedToMsaa && m_msaaTex) {
        SDL_GPUColorTargetInfo resolveCt{};
        resolveCt.texture = m_msaaTex;
        resolveCt.load_op = SDL_GPU_LOADOP_LOAD;
        resolveCt.store_op = SDL_GPU_STOREOP_RESOLVE;
        resolveCt.resolve_texture = m_sceneTex;
        if (SDL_GPURenderPass* rp = SDL_BeginGPURenderPass(cmd, &resolveCt, 1, nullptr)) {
            SDL_EndGPURenderPass(rp);
        }
    }

    const bool effCA = !params.ecoMode && params.toggleCA;
    const bool effDOF = !params.ecoMode && params.toggleDOF;

    const float curExposure = m_introActive ? m_currentExposure : params.postExposure;
    const float curDof = m_introActive ? m_currentDofRadius : params.dofRadius;
    const float cfWeight = m_introActive
                               ? (params.isIntroFlashVolume ? m_introEase : 1.0f)
                               : ((params.isIntroFlashVolume && !params.colorFilterEdited) ? 0.0f : 1.0f);

    PostProcessCBData cb{};
    cb.texelSize[0] = 1.0f / static_cast<float>(m_width > 0 ? m_width : 1u);
    cb.texelSize[1] = 1.0f / static_cast<float>(m_height > 0 ? m_height : 1u);
    cb.useLinear = (enableEffects && params.useLinear && params.toggleLinear) ? 1 : 0;
    cb.useColorAdj = (enableEffects && params.toggleColorAdj && params.useColorAdj) ? 1 : 0;
    cb.postExposure = curExposure;
    cb.contrast = params.contrast;
    cb.saturation = params.saturation;
    cb.useLGG = (enableEffects && params.useLGG && params.toggleLGG) ? 1 : 0;
    for (int i = 0; i < 3; ++i) {
        cb.colorFilter[i] = 1.0f + (params.colorFilter[i] - 1.0f) * cfWeight;
    }
    cb.colorFilter[3] = 1.0f;
    for (int i = 0; i < 4; ++i) {
        cb.lift[i] = params.lift[i];
        cb.gamma[i] = params.gamma[i];
        cb.gain[i] = params.gain[i];
    }
    cb.useCA = (enableEffects && params.useCA && effCA) ? 1 : 0;
    cb.caIntensity = params.caIntensity;
    cb.useDOF = (enableEffects && params.useDOF && effDOF) ? 1 : 0;
    cb.dofRadius = curDof;
    cb.usePanini = (enableEffects && params.usePanini && params.togglePanini) ? 1 : 0;
    cb.paniniDistance = params.paniniDistance;
    cb.paniniCrop = params.paniniCrop;

    SDL_GPUColorTargetInfo ct{};
    ct.texture = backbuffer;
    if (clearColor) {
        ct.load_op = SDL_GPU_LOADOP_CLEAR;
        ct.clear_color = SDL_FColor{clearColor[0], clearColor[1], clearColor[2], clearColor[3]};
    } else {
        ct.load_op = SDL_GPU_LOADOP_DONT_CARE;
    }
    ct.store_op = SDL_GPU_STOREOP_STORE;

    SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(cmd, &ct, 1, nullptr);
    if (!pass) return;

    const SDL_GPUViewport vp = destViewport
        ? *destViewport
        : SDL_GPUViewport{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
    SDL_SetGPUViewport(pass, &vp);
    SDL_BindGPUGraphicsPipeline(pass, m_pipeline);
    SDL_PushGPUFragmentUniformData(cmd, 0, &cb, sizeof(cb));

    SDL_GPUTextureSamplerBinding binding{m_sceneTex, m_sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

} // namespace ba
