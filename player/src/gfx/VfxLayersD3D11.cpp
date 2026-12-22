#include "EmbeddedShaders.h"
#include "gfx/VfxLayersD3D11.h"

#include <d3dcompiler.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace ba {

namespace fs = std::filesystem;

bool VfxLayersD3D11::init(ID3D11Device* device, const fs::path& shaderPath) {
    m_device = device;
    if (!m_device) return false;

    std::string source;
    std::error_code ec;
    if (!shaderPath.empty() && fs::exists(shaderPath, ec)) {
        std::ifstream ifs(shaderPath, std::ios::binary);
        std::stringstream ss;
        ss << ifs.rdbuf();
        source = ss.str();
    }
    if (source.empty()) source.assign(ba::shaders::kVfxLayersHlsl.data(), ba::shaders::kVfxLayersHlsl.size());

    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBokehBlob, psGlitterBlob, errBlob;

    if (FAILED(D3DCompile(source.data(), source.size(), "bokeh_glitter_d3d11.hlsl",
                          nullptr, nullptr, "VSMain", "vs_5_0", flags, 0, &vsBlob, &errBlob))) {
        if (errBlob) std::fprintf(stderr, "[Vfx VS] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }
    if (FAILED(D3DCompile(source.data(), source.size(), "bokeh_glitter_d3d11.hlsl",
                          nullptr, nullptr, "PSBokeh", "ps_5_0", flags, 0, &psBokehBlob, &errBlob))) {
        if (errBlob) std::fprintf(stderr, "[Vfx PSBokeh] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }
    if (FAILED(D3DCompile(source.data(), source.size(), "bokeh_glitter_d3d11.hlsl",
                          nullptr, nullptr, "PSGlitter", "ps_5_0", flags, 0, &psGlitterBlob, &errBlob))) {
        if (errBlob) std::fprintf(stderr, "[Vfx PSGlitter] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }

    if (FAILED(m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) return false;
    if (FAILED(m_device->CreatePixelShader(psBokehBlob->GetBufferPointer(), psBokehBlob->GetBufferSize(), nullptr, &m_psBokeh))) return false;
    if (FAILED(m_device->CreatePixelShader(psGlitterBlob->GetBufferPointer(), psGlitterBlob->GetBufferSize(), nullptr, &m_psGlitter))) return false;

    D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(VfxVertex, x),        D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(VfxVertex, u),        D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(VfxVertex, r),        D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(VfxVertex, softness), D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    if (FAILED(m_device->CreateInputLayout(layout, 4, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout))) {
        return false;
    }

    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = static_cast<UINT>(kMaxVerts * sizeof(VfxVertex));
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&vbDesc, nullptr, &m_vb))) return false;

    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    if (FAILED(m_device->CreateRasterizerState(&rs, &m_rasterState))) return false;

    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable = FALSE;
    ds.StencilEnable = FALSE;
    if (FAILED(m_device->CreateDepthStencilState(&ds, &m_depthState))) return false;

    // Exact WebGL screen blend: blendFuncSeparate(ONE, ONE_MINUS_SRC_COLOR, ZERO, ONE)
    D3D11_BLEND_DESC bs{};
    bs.RenderTarget[0].BlendEnable = TRUE;
    bs.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
    bs.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_COLOR;
    bs.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
    bs.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
    bs.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
    bs.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
    bs.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bs, &m_blendScreen))) return false;

    m_bokehVerts.reserve(kMaxVerts);
    m_glitterVerts.reserve(kMaxVerts);
    return true;
}

void VfxLayersD3D11::shutdown() {
    m_blendScreen.Reset();
    m_depthState.Reset();
    m_rasterState.Reset();
    m_vb.Reset();
    m_inputLayout.Reset();
    m_psGlitter.Reset();
    m_psBokeh.Reset();
    m_vs.Reset();
    m_bokehVerts.clear();
    m_glitterVerts.clear();
    clearSimulationState();
    m_device = nullptr;
}

void VfxLayersD3D11::flushBatch(ID3D11DeviceContext* ctx, const std::vector<VfxVertex>& verts, ID3D11PixelShader* ps) {
    if (verts.empty()) return;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(ctx->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) return;
    std::memcpy(mapped.pData, verts.data(), verts.size() * sizeof(VfxVertex));
    ctx->Unmap(m_vb.Get(), 0);

    UINT stride = sizeof(VfxVertex);
    UINT offset = 0;
    ID3D11Buffer* vb = m_vb.Get();
    ctx->IASetInputLayout(m_inputLayout.Get());
    ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);
    ctx->RSSetState(m_rasterState.Get());
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    const float bf[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(m_blendScreen.Get(), bf, 0xFFFFFFFF);
    ctx->Draw(static_cast<UINT>(verts.size()), 0);
}

void VfxLayersD3D11::draw(ID3D11DeviceContext* ctx, float vpW, float vpH, float fadeOutAmount,
                          const MaskLagOffset& maskLag, float l2dScale) {
    m_lastBokehQuads = 0;
    m_lastGlitterQuads = 0;
    if (!ctx || !m_vs || !m_vb || vpW <= 0.0f || vpH <= 0.0f) return;

    buildFrameQuads(vpW, vpH, fadeOutAmount, maskLag, l2dScale, m_bokehVerts, m_glitterVerts);
    flushBatch(ctx, m_bokehVerts, m_psBokeh.Get());
    flushBatch(ctx, m_glitterVerts, m_psGlitter.Get());
}

} // namespace ba
