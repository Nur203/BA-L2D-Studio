#pragma once

#include <SDL3/SDL_gpu.h>
#include <spine/TextureLoader.h>

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace ba {

struct GpuTexture {
    SDL_GPUTexture* tex = nullptr;
    SDL_GPUSampler* sampler = nullptr;
    int w = 0;
    int h = 0;
    bool premultipliedAlpha = false;
};

class GpuTextureLoader : public spine::TextureLoader {
public:
    explicit GpuTextureLoader(SDL_GPUDevice* device);
    ~GpuTextureLoader() override;

    // Pre-decode all PNG/image pages referenced by the given .atlas files in parallel across CPU cores.
    void prefetchAtlasFiles(const std::vector<std::filesystem::path>& atlasPaths);

    // Optional batched GPU upload: merges all texture uploads + mipmap generation into one command buffer.
    void beginUploadBatch();
    void flushUploadBatch();

    void load(spine::AtlasPage& page, const spine::String& path) override;
    void unload(void* texture) override;

private:
    struct DecodedImage {
        unsigned char* pixels = nullptr;
        int width = 0;
        int height = 0;
    };

    void clearPrefetched();

    SDL_GPUDevice* m_device = nullptr;
    std::unordered_map<std::string, DecodedImage> m_prefetched;
    bool m_batchActive = false;
    SDL_GPUCommandBuffer* m_batchCmd = nullptr;
    std::vector<SDL_GPUTransferBuffer*> m_batchTransfers;
};

} // namespace ba
