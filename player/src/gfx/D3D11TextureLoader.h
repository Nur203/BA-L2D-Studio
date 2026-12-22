#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <spine/TextureLoader.h>

namespace ba {

struct D3D11Texture {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> texture;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    int width = 0;
    int height = 0;
    bool premultipliedAlpha = false;
};

class D3D11TextureLoader : public spine::TextureLoader {
public:
    explicit D3D11TextureLoader(ID3D11Device* device);

    void load(spine::AtlasPage& page, const spine::String& path) override;
    void unload(void* texture) override;

private:
    ID3D11Device* m_device = nullptr;
};

} // namespace ba
