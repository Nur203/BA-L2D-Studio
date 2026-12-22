#pragma once

#include "gfx/VfxLayersCore.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <filesystem>
#include <vector>

namespace ba {

class VfxLayersD3D11 : public VfxLayersCore {
public:
    bool init(ID3D11Device* device, const std::filesystem::path& shaderPath);
    void shutdown();

    void draw(ID3D11DeviceContext* ctx, float vpW, float vpH, float fadeOutAmount,
              const MaskLagOffset& maskLag, float l2dScale = 0.8f);

private:
    void flushBatch(ID3D11DeviceContext* ctx, const std::vector<VfxVertex>& verts, ID3D11PixelShader* ps);

    ID3D11Device* m_device = nullptr;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psBokeh;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psGlitter;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterState;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendScreen;

    std::vector<VfxVertex> m_bokehVerts;
    std::vector<VfxVertex> m_glitterVerts;
};

} // namespace ba
