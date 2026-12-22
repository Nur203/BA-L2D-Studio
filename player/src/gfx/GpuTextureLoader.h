#pragma once

#include <SDL3/SDL_gpu.h>
#include <spine/TextureLoader.h>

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

    void load(spine::AtlasPage& page, const spine::String& path) override;
    void unload(void* texture) override;

private:
    SDL_GPUDevice* m_device = nullptr;
};

} // namespace ba
