#include "gfx/GpuTextureLoader.h"

#include <SDL3/SDL_error.h>
#include <spine/Atlas.h>
#include <stb_image.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <limits>
#include <vector>

namespace ba {

namespace {

stbi_uc* loadImagePixels(const char* utf8Path, int& width, int& height, int& channels) {
    if (!utf8Path || !*utf8Path) return nullptr;
    const std::filesystem::path fsPath(reinterpret_cast<const char8_t*>(utf8Path));
    std::ifstream ifs(fsPath, std::ios::binary | std::ios::ate);
    if (ifs) {
        const std::streamsize size = ifs.tellg();
        if (size > 0) {
            std::vector<stbi_uc> bytes(static_cast<size_t>(size));
            ifs.seekg(0, std::ios::beg);
            if (ifs.read(reinterpret_cast<char*>(bytes.data()), size)) {
                return stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()),
                                             &width, &height, &channels, STBI_rgb_alpha);
            }
        }
    }
    return stbi_load(utf8Path, &width, &height, &channels, STBI_rgb_alpha);
}

uint32_t calcMipLevels(uint32_t width, uint32_t height) {
    uint32_t levels = 1;
    for (uint32_t s = std::max(width, height); s > 1u; s >>= 1u) {
        ++levels;
    }
    return levels;
}

} // namespace

GpuTextureLoader::GpuTextureLoader(SDL_GPUDevice* device) : m_device(device) {}

void GpuTextureLoader::load(spine::AtlasPage& page, const spine::String& path) {
    if (!m_device) return;

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels = loadImagePixels(path.buffer(), width, height, channels);
    if (!pixels) {
        std::fprintf(stderr, "[GpuTextureLoader] Failed to load %s: %s\n",
                     path.buffer(), stbi_failure_reason());
        return;
    }

    const size_t byteSize = static_cast<size_t>(width) * static_cast<size_t>(height) * 4u;
    if (width <= 0 || height <= 0 || byteSize > static_cast<size_t>(std::numeric_limits<Uint32>::max())) {
        stbi_image_free(pixels);
        std::fprintf(stderr, "[GpuTextureLoader] Invalid image dimensions %dx%d for %s\n",
                     width, height, path.buffer());
        return;
    }

    const uint32_t uWidth = static_cast<uint32_t>(width);
    const uint32_t uHeight = static_cast<uint32_t>(height);
    const uint32_t mipLevels = calcMipLevels(uWidth, uHeight);

    SDL_GPUTextureCreateInfo texInfo{};
    texInfo.type = SDL_GPU_TEXTURETYPE_2D;
    texInfo.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    // COLOR_TARGET is required by SDL_GenerateMipmapsForGPUTexture.
    texInfo.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER
                  | (mipLevels > 1u ? SDL_GPU_TEXTUREUSAGE_COLOR_TARGET : 0u);
    texInfo.width = uWidth;
    texInfo.height = uHeight;
    texInfo.layer_count_or_depth = 1;
    texInfo.num_levels = mipLevels;
    texInfo.sample_count = SDL_GPU_SAMPLECOUNT_1;

    SDL_GPUTexture* gpuTex = SDL_CreateGPUTexture(m_device, &texInfo);
    if (!gpuTex) {
        stbi_image_free(pixels);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_CreateGPUTexture failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    SDL_GPUTransferBufferCreateInfo tbInfo{};
    tbInfo.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tbInfo.size = static_cast<Uint32>(byteSize);
    SDL_GPUTransferBuffer* transferBuf = SDL_CreateGPUTransferBuffer(m_device, &tbInfo);
    if (!transferBuf) {
        stbi_image_free(pixels);
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_CreateGPUTransferBuffer failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    void* mapped = SDL_MapGPUTransferBuffer(m_device, transferBuf, false);
    if (!mapped) {
        stbi_image_free(pixels);
        SDL_ReleaseGPUTransferBuffer(m_device, transferBuf);
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_MapGPUTransferBuffer failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    std::memcpy(mapped, pixels, byteSize);
    SDL_UnmapGPUTransferBuffer(m_device, transferBuf);
    stbi_image_free(pixels);

    SDL_GPUCommandBuffer* cmd = SDL_AcquireGPUCommandBuffer(m_device);
    if (!cmd) {
        SDL_ReleaseGPUTransferBuffer(m_device, transferBuf);
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_AcquireGPUCommandBuffer failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    SDL_GPUCopyPass* copyPass = SDL_BeginGPUCopyPass(cmd);
    if (!copyPass) {
        SDL_CancelGPUCommandBuffer(cmd);
        SDL_ReleaseGPUTransferBuffer(m_device, transferBuf);
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_BeginGPUCopyPass failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }
    SDL_GPUTextureTransferInfo src{};
    src.transfer_buffer = transferBuf;
    src.offset = 0;
    src.pixels_per_row = uWidth;
    src.rows_per_layer = uHeight;

    SDL_GPUTextureRegion dst{};
    dst.texture = gpuTex;
    dst.mip_level = 0;
    dst.layer = 0;
    dst.w = uWidth;
    dst.h = uHeight;
    dst.d = 1;

    SDL_UploadToGPUTexture(copyPass, &src, &dst, false);
    SDL_EndGPUCopyPass(copyPass);

    if (mipLevels > 1u) {
        SDL_GenerateMipmapsForGPUTexture(cmd, gpuTex);
    }

    const bool submitted = SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(m_device, transferBuf);
    if (!submitted) {
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_SubmitGPUCommandBuffer failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    SDL_GPUSamplerCreateInfo sampInfo{};
    sampInfo.min_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mag_filter = SDL_GPU_FILTER_LINEAR;
    sampInfo.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
    sampInfo.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    sampInfo.min_lod = 0.0f;
    sampInfo.max_lod = static_cast<float>(mipLevels);

    SDL_GPUSampler* sampler = SDL_CreateGPUSampler(m_device, &sampInfo);
    if (!sampler) {
        SDL_ReleaseGPUTexture(m_device, gpuTex);
        std::fprintf(stderr, "[GpuTextureLoader] SDL_CreateGPUSampler failed for %s: %s\n",
                     path.buffer(), SDL_GetError());
        return;
    }

    auto* out = new GpuTexture{gpuTex, sampler, width, height, page.pma};
    page.width = width;
    page.height = height;
    page.texture = out;
}

void GpuTextureLoader::unload(void* texture) {
    if (!texture) return;
    auto* gpuTex = static_cast<GpuTexture*>(texture);
    if (m_device) {
        if (gpuTex->sampler) SDL_ReleaseGPUSampler(m_device, gpuTex->sampler);
        if (gpuTex->tex) SDL_ReleaseGPUTexture(m_device, gpuTex->tex);
    }
    delete gpuTex;
}

} // namespace ba
