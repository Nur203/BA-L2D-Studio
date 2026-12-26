#include "EmbeddedShaders.h"
#include "gfx/SpineRendererD3D11.h"
#include "gfx/D3D11TextureLoader.h"
#include "spine/SpineCharacter.h"

#include <d3dcompiler.h>
#include <spine/spine.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace ba {

namespace {

struct alignas(16) SpineCBData {
    float viewProj[16];
};

struct alignas(16) SoftMaskCBData {
    float texelSize[2];
    float softness;
    float pad;
};

struct alignas(16) FadeCBData {
    float color[4];
};

} // namespace

bool SpineRendererD3D11::init(ID3D11Device* device, const std::filesystem::path& shaderPath) {
    m_device = device;
    if (!createShaders(device, shaderPath)) return false;
    if (!createStates(device)) return false;

    auto makeCB = [&](UINT byteSize, Microsoft::WRL::ComPtr<ID3D11Buffer>& out) {
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = byteSize;
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(device->CreateBuffer(&desc, nullptr, &out));
    };

    if (!makeCB(sizeof(SpineCBData), m_cbuffer)) return false;
    if (!makeCB(sizeof(SoftMaskCBData), m_smCbuffer)) return false;
    if (!makeCB(sizeof(FadeCBData), m_fadeCbuffer)) return false;

    m_vertices.reserve(4096);
    m_indices.reserve(8192);
    return true;
}

void SpineRendererD3D11::shutdown() {
    releaseSoftMaskTargets();
    m_blendFadeOverlay.Reset();
    m_blendSoftMaskComposite.Reset();
    for (auto& row : m_blendStates) {
        for (auto& b : row) b.Reset();
    }
    m_sampler.Reset();
    m_depthState.Reset();
    m_rasterState.Reset();
    m_ib.Reset();
    m_vb.Reset();
    m_fadeCbuffer.Reset();
    m_smCbuffer.Reset();
    m_cbuffer.Reset();
    m_inputLayout.Reset();
    m_fadePs.Reset();
    m_fadeVs.Reset();
    m_smPs.Reset();
    m_smVs.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_device = nullptr;
}

bool SpineRendererD3D11::createShaders(ID3D11Device* device, const std::filesystem::path& shaderPath) {
    std::string source;
    if (!shaderPath.empty() && std::filesystem::exists(shaderPath)) {
        std::ifstream ifs(shaderPath, std::ios::binary);
        std::stringstream ss;
        ss << ifs.rdbuf();
        source = ss.str();
    }
    if (source.empty()) {
        source.assign(ba::shaders::kSpineHlsl.data(), ba::shaders::kSpineHlsl.size());
    }

    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
#if defined(_DEBUG)
    flags |= D3DCOMPILE_DEBUG;
#endif

    auto compile = [&](const char* entry, const char* target, Microsoft::WRL::ComPtr<ID3DBlob>& out) {
        Microsoft::WRL::ComPtr<ID3DBlob> err;
        HRESULT hr = D3DCompile(source.data(), source.size(), "spine_d3d11.hlsl",
                                nullptr, nullptr, entry, target, flags, 0, &out, &err);
        if (FAILED(hr)) {
            if (err) std::fprintf(stderr, "[SpineRenderer %s] %s\n", entry,
                                  static_cast<const char*>(err->GetBufferPointer()));
            return false;
        }
        return true;
    };

    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, smVsBlob, smPsBlob, fadeVsBlob, fadePsBlob;
    if (!compile("VSMain", "vs_5_0", vsBlob)) return false;
    if (!compile("PSMain", "ps_5_0", psBlob)) return false;
    if (!compile("SoftMaskVSMain", "vs_5_0", smVsBlob)) return false;
    if (!compile("SoftMaskPSMain", "ps_5_0", smPsBlob)) return false;
    if (!compile("FadeVSMain", "vs_5_0", fadeVsBlob)) return false;
    if (!compile("FadePSMain", "ps_5_0", fadePsBlob)) return false;

    if (FAILED(device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) return false;
    if (FAILED(device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) return false;
    if (FAILED(device->CreateVertexShader(smVsBlob->GetBufferPointer(), smVsBlob->GetBufferSize(), nullptr, &m_smVs))) return false;
    if (FAILED(device->CreatePixelShader(smPsBlob->GetBufferPointer(), smPsBlob->GetBufferSize(), nullptr, &m_smPs))) return false;
    if (FAILED(device->CreateVertexShader(fadeVsBlob->GetBufferPointer(), fadeVsBlob->GetBufferSize(), nullptr, &m_fadeVs))) return false;
    if (FAILED(device->CreatePixelShader(fadePsBlob->GetBufferPointer(), fadePsBlob->GetBufferSize(), nullptr, &m_fadePs))) return false;

    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(SpineVertex, x),  D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, offsetof(SpineVertex, u),  D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(SpineVertex, r),  D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(SpineVertex, dr), D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    return SUCCEEDED(device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)),
                                               vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &m_inputLayout));
}

bool SpineRendererD3D11::createStates(ID3D11Device* device) {
    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.ScissorEnable = FALSE;
    rs.DepthClipEnable = TRUE;
    if (FAILED(device->CreateRasterizerState(&rs, &m_rasterState))) return false;

    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable = FALSE;
    ds.StencilEnable = FALSE;
    if (FAILED(device->CreateDepthStencilState(&ds, &m_depthState))) return false;

    D3D11_SAMPLER_DESC samp{};
    samp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(device->CreateSamplerState(&samp, &m_sampler))) return false;

    auto makeBlend = [&](D3D11_BLEND srcRgb, D3D11_BLEND dstRgb, D3D11_BLEND srcA, D3D11_BLEND dstA,
                         Microsoft::WRL::ComPtr<ID3D11BlendState>& out) -> bool {
        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].BlendEnable = TRUE;
        bd.RenderTarget[0].SrcBlend = srcRgb;
        bd.RenderTarget[0].DestBlend = dstRgb;
        bd.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].SrcBlendAlpha = srcA;
        bd.RenderTarget[0].DestBlendAlpha = dstA;
        bd.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        return SUCCEEDED(device->CreateBlendState(&bd, &out));
    };

    // Straight alpha (pma = 0), exact match to spine-webgl PolygonBatcher.ts
    // Note: DestBlendAlpha uses INV_SRC_ALPHA for Screen since INV_SRC_COLOR is illegal on alpha channel in D3D11
    if (!makeBlend(D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[0][0])) return false;
    if (!makeBlend(D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_ONE,           D3D11_BLEND_ONE, D3D11_BLEND_ONE,           m_blendStates[0][1])) return false;
    if (!makeBlend(D3D11_BLEND_DEST_COLOR, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[0][2])) return false;
    if (!makeBlend(D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_COLOR,       D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[0][3])) return false;

    // Premultiplied alpha (pma = 1), exact match to spine-webgl PolygonBatcher.ts
    if (!makeBlend(D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA,       D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[1][0])) return false;
    if (!makeBlend(D3D11_BLEND_ONE, D3D11_BLEND_ONE,                 D3D11_BLEND_ONE, D3D11_BLEND_ONE,           m_blendStates[1][1])) return false;
    if (!makeBlend(D3D11_BLEND_DEST_COLOR, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[1][2])) return false;
    if (!makeBlend(D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_COLOR,       D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendStates[1][3])) return false;

    // Soft mask composite: ONE, ONE_MINUS_SRC_ALPHA (matching softMaskRenderer.js)
    if (!makeBlend(D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendSoftMaskComposite)) return false;
    // Fade flash overlay: SRC_ALPHA, INV_SRC_ALPHA
    if (!makeBlend(D3D11_BLEND_SRC_ALPHA, D3D11_BLEND_INV_SRC_ALPHA, D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, m_blendFadeOverlay)) return false;

    return true;
}

bool SpineRendererD3D11::ensureBuffers(ID3D11Device* device, size_t vertexCount, size_t indexCount) {
    if (vertexCount > m_vbCapacity) {
        const size_t newCap = std::max(vertexCount * 2, static_cast<size_t>(4096));
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(newCap * sizeof(SpineVertex));
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        Microsoft::WRL::ComPtr<ID3D11Buffer> newVb;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &newVb))) return false;
        m_vb = std::move(newVb);
        m_vbCapacity = newCap;
    }

    if (indexCount > m_ibCapacity) {
        const size_t newCap = std::max(indexCount * 2, static_cast<size_t>(8192));
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(newCap * sizeof(uint32_t));
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        Microsoft::WRL::ComPtr<ID3D11Buffer> newIb;
        if (FAILED(device->CreateBuffer(&desc, nullptr, &newIb))) return false;
        m_ib = std::move(newIb);
        m_ibCapacity = newCap;
    }
    return true;
}

void SpineRendererD3D11::releaseSoftMaskTargets() {
    m_lightSrv.Reset();
    m_lightRtv.Reset();
    m_lightTex.Reset();
    m_maskSrv.Reset();
    m_maskRtv.Reset();
    m_maskTex.Reset();
    m_smWidth = 0;
    m_smHeight = 0;
    m_maskWidth = 0;
    m_maskHeight = 0;
}

bool SpineRendererD3D11::ensureSoftMaskTargets(uint32_t canvasW, uint32_t canvasH) {
    const uint32_t w = std::clamp(canvasW, 1u, 8192u);
    const uint32_t h = std::clamp(canvasH, 1u, 8192u);
    if (m_maskRtv && m_lightRtv && m_smWidth == w && m_smHeight == h) return true;

    releaseSoftMaskTargets();
    const uint32_t maskW = std::max(1u, static_cast<uint32_t>(std::lround(w * 0.5f)));
    const uint32_t maskH = std::max(1u, static_cast<uint32_t>(std::lround(h * 0.5f)));

    auto makeTarget = [&](uint32_t tw, uint32_t th,
                          Microsoft::WRL::ComPtr<ID3D11Texture2D>& tex,
                          Microsoft::WRL::ComPtr<ID3D11RenderTargetView>& rtv,
                          Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv) -> bool {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = tw;
        desc.Height = th;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
        if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &tex))) return false;
        if (FAILED(m_device->CreateRenderTargetView(tex.Get(), nullptr, &rtv))) return false;
        if (FAILED(m_device->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return false;
        return true;
    };

    if (!makeTarget(maskW, maskH, m_maskTex, m_maskRtv, m_maskSrv) ||
        !makeTarget(w, h, m_lightTex, m_lightRtv, m_lightSrv)) {
        releaseSoftMaskTargets();
        return false;
    }

    m_smWidth = w;
    m_smHeight = h;
    m_maskWidth = maskW;
    m_maskHeight = maskH;
    return true;
}

void SpineRendererD3D11::bindSpinePipeline(ID3D11DeviceContext* ctx, const float viewProj[16]) {
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<SpineCBData*>(mapped.pData);
        std::memcpy(cb->viewProj, viewProj, sizeof(float) * 16);
        ctx->Unmap(m_cbuffer.Get(), 0);
    }

    ctx->IASetInputLayout(m_inputLayout.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    ID3D11Buffer* cb = m_cbuffer.Get();
    ctx->VSSetConstantBuffers(0, 1, &cb);
    ID3D11SamplerState* samp = m_sampler.Get();
    ctx->PSSetSamplers(0, 1, &samp);
    ctx->RSSetState(m_rasterState.Get());
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
}

void SpineRendererD3D11::flushBatch(ID3D11DeviceContext* ctx,
                                    ID3D11ShaderResourceView* srv,
                                    int blendMode,
                                    bool pma) {
    if (m_vertices.empty() || m_indices.empty() || !srv) {
        m_vertices.clear();
        m_indices.clear();
        return;
    }

    if (!ensureBuffers(m_device, m_vertices.size(), m_indices.size())) {
        m_vertices.clear();
        m_indices.clear();
        return;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_vertices.data(), m_vertices.size() * sizeof(SpineVertex));
        ctx->Unmap(m_vb.Get(), 0);
    }
    if (SUCCEEDED(ctx->Map(m_ib.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_indices.data(), m_indices.size() * sizeof(uint32_t));
        ctx->Unmap(m_ib.Get(), 0);
    }

    const int pmaIdx = pma ? 1 : 0;
    const int blendIdx = (blendMode >= 0 && blendMode < 4) ? blendMode : 0;
    const float blendFactor[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(m_blendStates[pmaIdx][blendIdx].Get(), blendFactor, 0xFFFFFFFF);
    ctx->PSSetShaderResources(0, 1, &srv);

    UINT stride = sizeof(SpineVertex);
    UINT offset = 0;
    ID3D11Buffer* vb = m_vb.Get();
    ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    ctx->IASetIndexBuffer(m_ib.Get(), DXGI_FORMAT_R32_UINT, 0);
    ctx->DrawIndexed(static_cast<UINT>(m_indices.size()), 0, 0);

    m_stats.drawCalls += 1;
    m_stats.triangleCount += static_cast<uint32_t>(m_indices.size() / 3);

    m_vertices.clear();
    m_indices.clear();
}

void SpineRendererD3D11::drawSlotRange(ID3D11DeviceContext* ctx,
                                       spine::Skeleton& skeleton,
                                       const float viewProj[16],
                                       bool pma,
                                       int startIdx,
                                       int endIdx) {
    if (!ctx || endIdx < startIdx) return;

    auto& drawOrder = skeleton.getDrawOrder();
    const int maxIdx = static_cast<int>(drawOrder.size()) - 1;
    if (maxIdx < 0) return;
    startIdx = std::max(0, startIdx);
    endIdx = std::min(maxIdx, endIdx);
    if (endIdx < startIdx) return;

    bindSpinePipeline(ctx, viewProj);

    m_vertices.clear();
    m_indices.clear();

    ID3D11ShaderResourceView* currentSrv = nullptr;
    int currentBlend = -1;
    static const unsigned short kQuadIndices[6] = {0, 1, 2, 2, 3, 0};

    for (int i = startIdx; i <= endIdx; ++i) {
        spine::Slot* slot = drawOrder[static_cast<size_t>(i)];
        if (!slot->getBone().isActive()) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        spine::Attachment* attachment = slot->getAttachment();
        if (!attachment) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        if (attachment->getRTTI().isExactly(spine::ClippingAttachment::rtti)) {
            m_clipper.clipStart(*slot, static_cast<spine::ClippingAttachment*>(attachment));
            continue;
        }

        D3D11Texture* tex = nullptr;
        const float* uvs = nullptr;
        const unsigned short* indices = nullptr;
        size_t numVertices = 0;
        size_t numIndices = 0;
        spine::Color attColor(1, 1, 1, 1);

        if (attachment->getRTTI().isExactly(spine::RegionAttachment::rtti)) {
            auto* region = static_cast<spine::RegionAttachment*>(attachment);
            auto* atlasRegion = static_cast<spine::AtlasRegion*>(region->getRegion());
            if (!atlasRegion || !atlasRegion->page || !atlasRegion->page->texture) {
                m_clipper.clipEnd(*slot);
                continue;
            }
            tex = static_cast<D3D11Texture*>(atlasRegion->page->texture);
            m_worldVertices.setSize(8, 0.0f);
            region->computeWorldVertices(*slot, m_worldVertices, 0, 2);
            uvs = region->getUVs().buffer();
            indices = kQuadIndices;
            numVertices = 4;
            numIndices = 6;
            attColor = region->getColor();
        } else if (attachment->getRTTI().isExactly(spine::MeshAttachment::rtti)) {
            auto* mesh = static_cast<spine::MeshAttachment*>(attachment);
            auto* atlasRegion = static_cast<spine::AtlasRegion*>(mesh->getRegion());
            if (!atlasRegion || !atlasRegion->page || !atlasRegion->page->texture) {
                m_clipper.clipEnd(*slot);
                continue;
            }
            tex = static_cast<D3D11Texture*>(atlasRegion->page->texture);
            const size_t worldLen = mesh->getWorldVerticesLength();
            m_worldVertices.setSize(worldLen, 0.0f);
            mesh->computeWorldVertices(*slot, 0, worldLen, m_worldVertices, 0, 2);
            uvs = mesh->getUVs().buffer();
            indices = mesh->getTriangles().buffer();
            numVertices = worldLen / 2;
            numIndices = mesh->getTriangles().size();
            attColor = mesh->getColor();
        } else {
            m_clipper.clipEnd(*slot);
            continue;
        }

        if (!tex || !tex->srv) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        const int blendMode = static_cast<int>(slot->getData().getBlendMode());
        if (currentSrv != tex->srv.Get() || currentBlend != blendMode) {
            flushBatch(ctx, currentSrv, currentBlend, pma);
            currentSrv = tex->srv.Get();
            currentBlend = blendMode;
        }

        // Exact spine-webgl SkeletonRenderer.ts color packing
        const spine::Color& skelColor = skeleton.getColor();
        const spine::Color& slotColor = slot->getColor();
        const float alpha = skelColor.a * slotColor.a * attColor.a;
        if (alpha <= 0.001f) {
            m_clipper.clipEnd(*slot);
            continue;
        }
        float r = skelColor.r * slotColor.r * attColor.r;
        float g = skelColor.g * slotColor.g * attColor.g;
        float b = skelColor.b * slotColor.b * attColor.b;
        if (pma) {
            r *= alpha;
            g *= alpha;
            b *= alpha;
        }

        float dr = 0.0f, dg = 0.0f, db = 0.0f, da = 1.0f;
        if (slot->hasDarkColor()) {
            const spine::Color& dark = slot->getDarkColor();
            if (pma) {
                dr = dark.r * alpha;
                dg = dark.g * alpha;
                db = dark.b * alpha;
                da = 1.0f;
            } else {
                dr = dark.r;
                dg = dark.g;
                db = dark.b;
                da = 0.0f;
            }
        }

        const float* vertsPtr = m_worldVertices.buffer();
        const float* uvsPtr = uvs;
        const unsigned short* idxPtr = indices;
        size_t vertCountOut = numVertices;
        size_t idxCountOut = numIndices;

        if (m_clipper.isClipping()) {
            m_clipper.clipTriangles(m_worldVertices.buffer(), const_cast<unsigned short*>(indices), numIndices,
                                    const_cast<float*>(uvs), 2);
            vertsPtr = m_clipper.getClippedVertices().buffer();
            uvsPtr = m_clipper.getClippedUVs().buffer();
            idxPtr = m_clipper.getClippedTriangles().buffer();
            vertCountOut = m_clipper.getClippedVertices().size() / 2;
            idxCountOut = m_clipper.getClippedTriangles().size();
        }
        if (vertCountOut == 0 || idxCountOut == 0 || !vertsPtr || !uvsPtr || !idxPtr) {
            m_clipper.clipEnd(*slot);
            continue;
        }

        const uint32_t baseVertex = static_cast<uint32_t>(m_vertices.size());
        for (size_t v = 0; v < vertCountOut; ++v) {
            SpineVertex sv{};
            sv.x = vertsPtr[v * 2];
            sv.y = vertsPtr[v * 2 + 1];
            sv.u = uvsPtr[v * 2];
            sv.v = uvsPtr[v * 2 + 1];
            sv.r = r;
            sv.g = g;
            sv.b = b;
            sv.a = alpha;
            sv.dr = dr;
            sv.dg = dg;
            sv.db = db;
            sv.da = da;
            m_vertices.push_back(sv);
        }
        for (size_t idx = 0; idx < idxCountOut; ++idx) {
            m_indices.push_back(baseVertex + idxPtr[idx]);
        }

        m_clipper.clipEnd(*slot);
    }

    flushBatch(ctx, currentSrv, currentBlend, pma);
    m_clipper.clipEnd();
}

void SpineRendererD3D11::drawMaskedRange(ID3D11DeviceContext* ctx,
                                         spine::Skeleton& skeleton,
                                         const float viewProj[16],
                                         bool pma,
                                         int maskSlotIdx,
                                         int startIdx,
                                         int endIdx,
                                         float softness,
                                         uint32_t canvasW,
                                         uint32_t canvasH) {
    if (endIdx < startIdx) return;
    auto& drawOrder = skeleton.getDrawOrder();
    if (maskSlotIdx < 0 || maskSlotIdx >= static_cast<int>(drawOrder.size())) return;

    spine::Slot* maskSlot = drawOrder[static_cast<size_t>(maskSlotIdx)];
    if (!maskSlot || !maskSlot->getAttachment()) return;

    bool hasVisibleSlot = false;
    for (int j = startIdx; j <= endIdx && j < static_cast<int>(drawOrder.size()); ++j) {
        spine::Slot* s = drawOrder[static_cast<size_t>(j)];
        if (s && s->getAttachment() && s->getColor().a > 0.001f) {
            hasVisibleSlot = true;
            break;
        }
    }
    if (!hasVisibleSlot) return;

    if (!ensureSoftMaskTargets(canvasW, canvasH)) return;

    // Save current RTV/DSV and Viewport
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> savedRtv;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilView> savedDsv;
    ctx->OMGetRenderTargets(1, &savedRtv, &savedDsv);
    D3D11_VIEWPORT savedVp{};
    UINT numVps = 1;
    ctx->RSGetViewports(&numVps, &savedVp);

    const float clearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    // Pass 1: Render mask slot at half-res with alpha forced to 1.0
    ID3D11RenderTargetView* maskRtv = m_maskRtv.Get();
    ctx->OMSetRenderTargets(1, &maskRtv, nullptr);
    D3D11_VIEWPORT maskVp{0.0f, 0.0f, static_cast<float>(m_maskWidth), static_cast<float>(m_maskHeight), 0.0f, 1.0f};
    ctx->RSSetViewports(1, &maskVp);
    ctx->ClearRenderTargetView(maskRtv, clearZero);
    const float prevAlpha = maskSlot->getColor().a;
    maskSlot->getColor().a = 1.0f;
    drawSlotRange(ctx, skeleton, viewProj, pma, maskSlotIdx, maskSlotIdx);
    maskSlot->getColor().a = prevAlpha;

    // Pass 2: Render light slots at full-res
    ID3D11RenderTargetView* lightRtv = m_lightRtv.Get();
    ctx->OMSetRenderTargets(1, &lightRtv, nullptr);
    D3D11_VIEWPORT lightVp{0.0f, 0.0f, static_cast<float>(m_smWidth), static_cast<float>(m_smHeight), 0.0f, 1.0f};
    ctx->RSSetViewports(1, &lightVp);
    ctx->ClearRenderTargetView(lightRtv, clearZero);
    drawSlotRange(ctx, skeleton, viewProj, pma, startIdx, endIdx);

    // Pass 3: Restore target and composite feathered mask
    ID3D11RenderTargetView* restoreRtv = savedRtv.Get();
    ctx->OMSetRenderTargets(1, &restoreRtv, savedDsv.Get());
    if (numVps > 0) ctx->RSSetViewports(1, &savedVp);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_smCbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<SoftMaskCBData*>(mapped.pData);
        cb->texelSize[0] = 1.0f / static_cast<float>(m_maskWidth);
        cb->texelSize[1] = 1.0f / static_cast<float>(m_maskHeight);
        cb->softness = softness;
        cb->pad = 0.0f;
        ctx->Unmap(m_smCbuffer.Get(), 0);
    }

    const float blendFactor[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(m_blendSoftMaskComposite.Get(), blendFactor, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    ctx->RSSetState(m_rasterState.Get());
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_smVs.Get(), nullptr, 0);
    ctx->PSSetShader(m_smPs.Get(), nullptr, 0);
    ID3D11Buffer* smCb = m_smCbuffer.Get();
    ctx->PSSetConstantBuffers(1, 1, &smCb);
    ID3D11SamplerState* samp = m_sampler.Get();
    ctx->PSSetSamplers(0, 1, &samp);
    ID3D11ShaderResourceView* srvs[2] = {m_lightSrv.Get(), m_maskSrv.Get()};
    ctx->PSSetShaderResources(0, 2, srvs);
    ctx->Draw(3, 0);

    // Unbind SRVs immediately to avoid RTV/SRV hazard on next masked pass
    ID3D11ShaderResourceView* nullSrvs[2] = {nullptr, nullptr};
    ctx->PSSetShaderResources(0, 2, nullSrvs);

    m_stats.softMaskPasses += 1;
    m_stats.drawCalls += 1;
    m_stats.triangleCount += 1;
}

void SpineRendererD3D11::drawCharacter(ID3D11DeviceContext* ctx,
                                       const SpineCharacter& character,
                                       uint32_t canvasW,
                                       uint32_t canvasH) {
    m_stats = {};
    if (!ctx || canvasW == 0 || canvasH == 0) return;

    for (const SpineLayer* layer : character.sortedLayers()) {
        if (!layer || !layer->visible || !layer->skeleton) continue;
        spine::Skeleton& skel = *layer->skeleton;
        const int totalSlots = static_cast<int>(skel.getDrawOrder().size());
        if (totalSlots <= 0) continue;

        if (!layer->softMask.valid) {
            drawSlotRange(ctx, skel, layer->mvp, layer->isPma, 0, totalSlots - 1);
        } else {
            const auto& sm = layer->softMask;
            drawSlotRange(ctx, skel, layer->mvp, layer->isPma, 0, sm.bgLightStart - 1);
            drawMaskedRange(ctx, skel, layer->mvp, layer->isPma, sm.bgMaskIdx,
                            sm.bgLightStart, sm.bgLightEnd, sm.softness, canvasW, canvasH);
            drawMaskedRange(ctx, skel, layer->mvp, layer->isPma, sm.chaMaskIdx,
                            sm.chaLightStart, sm.chaLightEnd, sm.softness, canvasW, canvasH);
            drawSlotRange(ctx, skel, layer->mvp, layer->isPma, sm.chaMaskIdx + 1, totalSlots - 1);
        }
    }
}

void SpineRendererD3D11::draw(ID3D11DeviceContext* ctx,
                              spine::Skeleton& skeleton,
                              const float viewProj[16],
                              bool premultipliedAlpha) {
    m_stats = {};
    if (!ctx) return;
    const int totalSlots = static_cast<int>(skeleton.getDrawOrder().size());
    drawSlotRange(ctx, skeleton, viewProj, premultipliedAlpha, 0, totalSlots - 1);
}

void SpineRendererD3D11::drawFullscreenOverlay(ID3D11DeviceContext* ctx, const float rgba[4]) {
    if (!ctx || !rgba || rgba[3] <= 0.001f) return;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_fadeCbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<FadeCBData*>(mapped.pData);
        cb->color[0] = rgba[0];
        cb->color[1] = rgba[1];
        cb->color[2] = rgba[2];
        cb->color[3] = rgba[3];
        ctx->Unmap(m_fadeCbuffer.Get(), 0);
    }

    const float blendFactor[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(m_blendFadeOverlay.Get(), blendFactor, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    ctx->RSSetState(m_rasterState.Get());
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_fadeVs.Get(), nullptr, 0);
    ctx->PSSetShader(m_fadePs.Get(), nullptr, 0);
    ID3D11Buffer* cb = m_fadeCbuffer.Get();
    ctx->PSSetConstantBuffers(2, 1, &cb);
    ctx->Draw(3, 0);
}

} // namespace ba
