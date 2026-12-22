#include "gfx/D3D11TextureLoader.h"

#include <spine/Atlas.h>
#include <stb_image.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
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

} // namespace

D3D11TextureLoader::D3D11TextureLoader(ID3D11Device* device) : m_device(device) {}

void D3D11TextureLoader::load(spine::AtlasPage& page, const spine::String& path) {
    if (!m_device) return;

    int width = 0;
    int height = 0;
    int channels = 0;
    stbi_uc* pixels = loadImagePixels(path.buffer(), width, height, channels);
    if (!pixels) {
        std::fprintf(stderr, "[TextureLoader] Failed to load %s: %s\n", path.buffer(), stbi_failure_reason());
        return;
    }

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = static_cast<UINT>(width);
    desc.Height = static_cast<UINT>(height);
    desc.MipLevels = 0;
    desc.ArraySize = 1;
    desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    desc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

    auto* tex = new D3D11Texture();
    tex->width = width;
    tex->height = height;
    tex->premultipliedAlpha = page.pma;

    HRESULT hr = m_device->CreateTexture2D(&desc, nullptr, &tex->texture);
    if (FAILED(hr)) {
        stbi_image_free(pixels);
        std::fprintf(stderr, "[TextureLoader] CreateTexture2D failed for %s: 0x%08X\n",
                     path.buffer(), static_cast<unsigned>(hr));
        delete tex;
        return;
    }

    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
    m_device->GetImmediateContext(&ctx);
    ctx->UpdateSubresource(tex->texture.Get(), 0, nullptr, pixels, static_cast<UINT>(width * 4), 0);
    stbi_image_free(pixels);

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = desc.Format;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = static_cast<UINT>(-1);

    hr = m_device->CreateShaderResourceView(tex->texture.Get(), &srvDesc, &tex->srv);
    if (FAILED(hr)) {
        std::fprintf(stderr, "[TextureLoader] CreateSRV failed for %s: 0x%08X\n",
                     path.buffer(), static_cast<unsigned>(hr));
        delete tex;
        return;
    }

    ctx->GenerateMips(tex->srv.Get());

    page.width = width;
    page.height = height;
    page.texture = tex;
}

void D3D11TextureLoader::unload(void* texture) {
    delete static_cast<D3D11Texture*>(texture);
}

} // namespace ba
