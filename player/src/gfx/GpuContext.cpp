#include "gfx/GpuContext.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

namespace ba {

SDL_GPUShader* createGpuShader(SDL_GPUDevice* device,
                               std::span<const uint8_t> spirv,
                               std::span<const uint8_t> dxil,
                               const char* entrypoint,
                               SDL_GPUShaderStage stage,
                               uint32_t numSamplers,
                               uint32_t numUniformBuffers,
                               const char* logTag) {
    if (!device) return nullptr;
    const SDL_GPUShaderFormat supported = SDL_GetGPUShaderFormats(device);
    const bool useDxil = ((supported & SDL_GPU_SHADERFORMAT_DXIL) != 0) && !dxil.empty();
    const std::span<const uint8_t> bytecode = useDxil ? dxil : spirv;

    SDL_GPUShaderCreateInfo info{};
    info.code_size = bytecode.size();
    info.code = bytecode.data();
    info.entrypoint = entrypoint;
    info.format = useDxil ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = stage;
    info.num_samplers = numSamplers;
    info.num_uniform_buffers = numUniformBuffers;
    SDL_GPUShader* shader = SDL_CreateGPUShader(device, &info);
    if (!shader) {
        std::fprintf(stderr, "[%s] SDL_CreateGPUShader(%s, %s) failed: %s\n",
                     logTag ? logTag : "GpuShader", entrypoint,
                     useDxil ? "DXIL" : "SPIRV", SDL_GetError());
    }
    return shader;
}

GpuContext::~GpuContext() {
    shutdown();
}

bool GpuContext::init(SDL_Window* window, uint32_t width, uint32_t height,
                      bool preferDiscreteGpu, bool debugMode,
                      const char* preferredDriver,
                      bool preferUncapped) {
    shutdown();
    if (!window) {
        std::fprintf(stderr, "[GpuContext] init failed: null SDL_Window\n");
        return false;
    }

    auto tryCreateDevice = [&](const char* driverName, bool useDxil) -> SDL_GPUDevice* {
        SDL_GPUDevice* dev = nullptr;
        const SDL_PropertiesID props = SDL_CreateProperties();
        if (props != 0) {
            SDL_SetBooleanProperty(props,
                useDxil ? SDL_PROP_GPU_DEVICE_CREATE_SHADERS_DXIL_BOOLEAN
                        : SDL_PROP_GPU_DEVICE_CREATE_SHADERS_SPIRV_BOOLEAN, true);
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_DEBUGMODE_BOOLEAN, debugMode);
            SDL_SetBooleanProperty(props, SDL_PROP_GPU_DEVICE_CREATE_PREFERLOWPOWER_BOOLEAN, !preferDiscreteGpu);
            SDL_SetStringProperty(props, SDL_PROP_GPU_DEVICE_CREATE_NAME_STRING, driverName);
            dev = SDL_CreateGPUDeviceWithProperties(props);
            SDL_DestroyProperties(props);
        }
        if (!dev) {
            dev = SDL_CreateGPUDevice(
                useDxil ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV,
                debugMode, driverName);
        }
        return dev;
    };

    const bool wantD3D12 = preferredDriver && (std::strcmp(preferredDriver, "direct3d12") == 0);
    if (wantD3D12) {
        m_device = tryCreateDevice("direct3d12", true);
        if (!m_device) {
            std::fprintf(stderr, "[GpuContext] direct3d12 unavailable (%s), falling back to vulkan\n",
                         SDL_GetError());
        }
    }
    if (!m_device) {
        m_device = tryCreateDevice("vulkan", false);
    }
    if (!m_device) {
        std::fprintf(stderr, "[GpuContext] SDL_CreateGPUDevice failed: %s\n", SDL_GetError());
        return false;
    }

    if (!SDL_ClaimWindowForGPUDevice(m_device, window)) {
        std::fprintf(stderr, "[GpuContext] SDL_ClaimWindowForGPUDevice failed: %s\n", SDL_GetError());
        SDL_DestroyGPUDevice(m_device);
        m_device = nullptr;
        return false;
    }

    m_window = window;
    m_width = width;
    m_height = height;

    setPresentMode(preferUncapped);

    m_swapchainFormat = SDL_GetGPUSwapchainTextureFormat(m_device, m_window);
    return true;
}

bool GpuContext::setPresentMode(bool preferUncapped) {
    if (!m_device || !m_window) return false;
    const SDL_GPUPresentMode uncappedOrder[] = {
        SDL_GPU_PRESENTMODE_IMMEDIATE,
        SDL_GPU_PRESENTMODE_MAILBOX,
        SDL_GPU_PRESENTMODE_VSYNC,
    };
    const SDL_GPUPresentMode pacedOrder[] = {
        SDL_GPU_PRESENTMODE_MAILBOX,
        SDL_GPU_PRESENTMODE_IMMEDIATE,
        SDL_GPU_PRESENTMODE_VSYNC,
    };
    const SDL_GPUPresentMode* order = preferUncapped ? uncappedOrder : pacedOrder;
    SDL_GPUPresentMode chosenMode = SDL_GPU_PRESENTMODE_VSYNC;
    for (int i = 0; i < 3; ++i) {
        if (SDL_WindowSupportsGPUPresentMode(m_device, m_window, order[i])) {
            chosenMode = order[i];
            break;
        }
    }
    if (!SDL_SetGPUSwapchainParameters(m_device, m_window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, chosenMode)) {
        std::fprintf(stderr, "[GpuContext] SDL_SetGPUSwapchainParameters warning: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

void GpuContext::shutdown() {
    if (m_device) {
        SDL_WaitForGPUIdle(m_device);
        if (m_window) {
            SDL_ReleaseWindowFromGPUDevice(m_device, m_window);
        }
        SDL_DestroyGPUDevice(m_device);
        m_device = nullptr;
    }
    m_window = nullptr;
    m_swapchainFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    m_width = 0;
    m_height = 0;
}

void GpuContext::resize(uint32_t width, uint32_t height) {
    if (width == 0 || height == 0) return;
    m_width = width;
    m_height = height;
}

SDL_GPUCommandBuffer* GpuContext::acquireCommandBuffer() {
    if (!m_device) return nullptr;
    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m_device);
    if (!cmd) {
        std::fprintf(stderr, "[GpuContext] SDL_AcquireGPUCommandBuffer failed: %s\n", SDL_GetError());
    }
    return cmd;
}

bool GpuContext::acquireSwapchainTexture(SDL_GPUCommandBuffer* cmd,
                                         SDL_GPUTexture** outTexture,
                                         uint32_t* outWidth,
                                         uint32_t* outHeight) {
    if (!cmd || !m_window || !outTexture) return false;
    uint32_t w = 0;
    uint32_t h = 0;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(cmd, m_window, outTexture, &w, &h)) {
        std::fprintf(stderr, "[GpuContext] SDL_WaitAndAcquireGPUSwapchainTexture failed: %s\n", SDL_GetError());
        return false;
    }
    if (w > 0 && h > 0) {
        m_width = w;
        m_height = h;
    }
    if (outWidth) *outWidth = w;
    if (outHeight) *outHeight = h;
    return true;
}

bool GpuContext::submit(SDL_GPUCommandBuffer* cmd) {
    if (!cmd) return false;
    if (!SDL_SubmitGPUCommandBuffer(cmd)) {
        std::fprintf(stderr, "[GpuContext] SDL_SubmitGPUCommandBuffer failed: %s\n", SDL_GetError());
        return false;
    }
    return true;
}

const char* GpuContext::backendName() const {
    if (!m_device) return "none";
    const char* name = SDL_GetGPUDeviceDriver(m_device);
    return name ? name : "unknown";
}

} // namespace ba
