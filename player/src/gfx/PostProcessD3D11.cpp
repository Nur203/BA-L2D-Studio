#include "EmbeddedShaders.h"
#include "gfx/PostProcessD3D11.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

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

bool PostProcessD3D11::init(ID3D11Device* device, uint32_t width, uint32_t height,
                            const std::filesystem::path& shaderPath) {
    m_device = device;
    if (!m_device) return false;
    if (!createShaders(shaderPath)) return false;
    if (!ensureTargets(width > 0 ? width : 1280u, height > 0 ? height : 720u, true, true)) return false;

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(PostProcessCBData);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbDesc, nullptr, &m_cbuffer))) return false;

    D3D11_SAMPLER_DESC samp{};
    samp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    samp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    if (FAILED(m_device->CreateSamplerState(&samp, &m_sampler))) return false;

    D3D11_RASTERIZER_DESC rs{};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    if (FAILED(m_device->CreateRasterizerState(&rs, &m_rasterState))) return false;

    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable = FALSE;
    ds.StencilEnable = FALSE;
    if (FAILED(m_device->CreateDepthStencilState(&ds, &m_depthState))) return false;

    D3D11_BLEND_DESC bd{};
    bd.RenderTarget[0].BlendEnable = FALSE;
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bd, &m_blendState))) return false;

    return true;
}

void PostProcessD3D11::shutdown() {
    m_blendState.Reset();
    m_depthState.Reset();
    m_rasterState.Reset();
    m_sampler.Reset();
    m_cbuffer.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_sceneSrv.Reset();
    m_sceneRtv.Reset();
    m_sceneTex.Reset();
    m_msaaRtv.Reset();
    m_msaaTex.Reset();
    m_width = 0;
    m_height = 0;
    m_format = DXGI_FORMAT_UNKNOWN;
    m_msaaSampleCount = 1u;
    m_msaaAllocated = false;
    m_renderedToMsaa = false;
    m_introActive = false;
    m_currentExposure = 0.0f;
    m_currentDofRadius = 0.0f;
    m_currentColorFilterWeight = 1.0f;
    m_device = nullptr;
}

void PostProcessD3D11::resize(uint32_t width, uint32_t height) {
    if (!m_device || width == 0 || height == 0) return;
    if (width == m_width && height == m_height) return;
    const bool keepHdr = (m_format == DXGI_FORMAT_R16G16B16A16_FLOAT);
    ensureTargets(width, height, keepHdr, m_msaaAllocated);
}

bool PostProcessD3D11::ensureTargets(uint32_t width, uint32_t height, bool wantHdr, bool wantMsaa) {
    if (!m_device || width == 0 || height == 0) return false;
    const DXGI_FORMAT desiredFmt = wantHdr ? DXGI_FORMAT_R16G16B16A16_FLOAT : DXGI_FORMAT_R8G8B8A8_UNORM;
    if (m_sceneRtv && width == m_width && height == m_height &&
        desiredFmt == m_format && wantMsaa == m_msaaAllocated) {
        return true;
    }

    m_sceneSrv.Reset();
    m_sceneRtv.Reset();
    m_sceneTex.Reset();
    m_msaaRtv.Reset();
    m_msaaTex.Reset();
    m_msaaAllocated = false;
    m_msaaSampleCount = 1u;
    m_renderedToMsaa = false;

    m_width = width;
    m_height = height;

    auto allocateSingle = [&](DXGI_FORMAT fmt) -> bool {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = m_width;
        desc.Height = m_height;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = fmt;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_DEFAULT;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

        if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &m_sceneTex))) return false;
        if (FAILED(m_device->CreateRenderTargetView(m_sceneTex.Get(), nullptr, &m_sceneRtv))) return false;
        if (FAILED(m_device->CreateShaderResourceView(m_sceneTex.Get(), nullptr, &m_sceneSrv))) return false;
        m_format = fmt;
        return true;
    };

    if (!allocateSingle(desiredFmt)) {
        m_sceneSrv.Reset();
        m_sceneRtv.Reset();
        m_sceneTex.Reset();
        if (desiredFmt == DXGI_FORMAT_R8G8B8A8_UNORM || !allocateSingle(DXGI_FORMAT_R8G8B8A8_UNORM)) {
            m_format = DXGI_FORMAT_UNKNOWN;
            return false;
        }
    }

    if (wantMsaa) {
        for (UINT samples : {4u, 2u}) {
            UINT quality = 0;
            if (FAILED(m_device->CheckMultisampleQualityLevels(m_format, samples, &quality)) || quality == 0) {
                continue;
            }
            D3D11_TEXTURE2D_DESC msaaDesc{};
            msaaDesc.Width = m_width;
            msaaDesc.Height = m_height;
            msaaDesc.MipLevels = 1;
            msaaDesc.ArraySize = 1;
            msaaDesc.Format = m_format;
            msaaDesc.SampleDesc.Count = samples;
            msaaDesc.SampleDesc.Quality = 0;
            msaaDesc.Usage = D3D11_USAGE_DEFAULT;
            msaaDesc.BindFlags = D3D11_BIND_RENDER_TARGET;
            if (SUCCEEDED(m_device->CreateTexture2D(&msaaDesc, nullptr, &m_msaaTex)) &&
                SUCCEEDED(m_device->CreateRenderTargetView(m_msaaTex.Get(), nullptr, &m_msaaRtv))) {
                m_msaaAllocated = true;
                m_msaaSampleCount = samples;
                break;
            }
            m_msaaRtv.Reset();
            m_msaaTex.Reset();
        }
    }

    return true;
}

bool PostProcessD3D11::createShaders(const std::filesystem::path& shaderPath) {
    std::string source;
    std::error_code ec;
    if (!shaderPath.empty() && std::filesystem::exists(shaderPath, ec)) {
        std::ifstream ifs(shaderPath, std::ios::binary);
        std::stringstream ss;
        ss << ifs.rdbuf();
        source = ss.str();
    }
    if (source.empty()) source.assign(ba::shaders::kPostProcessHlsl.data(), ba::shaders::kPostProcessHlsl.size());

    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS;
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
    HRESULT hr = D3DCompile(source.data(), source.size(), "postprocess_d3d11.hlsl",
                            nullptr, nullptr, "VSMain", "vs_5_0", flags, 0, &vsBlob, &errBlob);
    if (FAILED(hr)) {
        if (errBlob) std::fprintf(stderr, "[PostProcess VS] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }
    hr = D3DCompile(source.data(), source.size(), "postprocess_d3d11.hlsl",
                    nullptr, nullptr, "PSMain", "ps_5_0", flags, 0, &psBlob, &errBlob);
    if (FAILED(hr)) {
        if (errBlob) std::fprintf(stderr, "[PostProcess PS] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }

    if (FAILED(m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) {
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) {
        return false;
    }
    return true;
}

bool PostProcessD3D11::isBypassed(const PostProcessParams& params, bool enableEffects) const {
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

void PostProcessD3D11::playStartIntro(const PostProcessParams& params, float durationSec) {
    m_introElapsed = 0.0f;
    m_introDuration = std::max(0.001f, durationSec);
    m_introPeakExposure = std::min(params.initialExposure, 3.2f);
    m_introPeakBlur = params.baseDofRadius * 4.0f;
    m_introEase = 1.0f;
    m_currentExposure = m_introPeakExposure;
    m_currentDofRadius = m_introPeakBlur;
    m_currentColorFilterWeight = 1.0f;
    // Matches unityPostProcess.js: negative exposure (e.g. Hifumi -3.2) also fades in to 0.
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

void PostProcessD3D11::stopIntro(const PostProcessParams& params) {
    m_introActive = false;
    m_introEase = 0.0f;
    m_introElapsed = 0.0f;
    m_currentExposure = 0.0f;
    m_currentDofRadius = 0.0f;
    m_currentColorFilterWeight = params.isIntroFlashVolume ? 0.0f : 1.0f;
}

void PostProcessD3D11::updateIntro(float dt, bool paused, const PostProcessParams& params) {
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

void PostProcessD3D11::beginScenePass(ID3D11DeviceContext* ctx, const float clearColor[4],
                                      const PostProcessParams& params) {
    if (!ctx) return;

    ID3D11ShaderResourceView* nullSrv = nullptr;
    ctx->PSSetShaderResources(0, 1, &nullSrv);

    const bool wantHdr = !params.ecoMode && params.toggleHdr;
    const bool wantMsaa = !params.ecoMode && params.toggleMsaa;
    ensureTargets(m_width, m_height, wantHdr, wantMsaa);
    if (!m_sceneRtv) return;

    m_renderedToMsaa = (m_msaaAllocated && m_msaaRtv != nullptr);
    ID3D11RenderTargetView* targetRtv = m_renderedToMsaa ? m_msaaRtv.Get() : m_sceneRtv.Get();
    ctx->OMSetRenderTargets(1, &targetRtv, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<FLOAT>(m_width);
    vp.Height = static_cast<FLOAT>(m_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp);

    ctx->ClearRenderTargetView(targetRtv, clearColor);
}

void PostProcessD3D11::resolveToBackbuffer(ID3D11DeviceContext* ctx,
                                           ID3D11RenderTargetView* backbufferRtv,
                                           const PostProcessParams& params,
                                           bool enableEffects) {
    if (!ctx || !backbufferRtv || !m_sceneSrv) return;

    if (m_renderedToMsaa && m_msaaTex && m_sceneTex) {
        ctx->ResolveSubresource(m_sceneTex.Get(), 0, m_msaaTex.Get(), 0, m_format);
    }

    ID3D11RenderTargetView* rtvs[] = {backbufferRtv};
    ctx->OMSetRenderTargets(1, rtvs, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<FLOAT>(m_width);
    vp.Height = static_cast<FLOAT>(m_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    ctx->RSSetViewports(1, &vp);

    const bool effCA = !params.ecoMode && params.toggleCA;
    const bool effDOF = !params.ecoMode && params.toggleDOF;

    const float curExposure = m_introActive ? m_currentExposure : params.postExposure;
    const float curDof = m_introActive ? m_currentDofRadius : params.dofRadius;
    const float cfWeight = m_introActive
                               ? (params.isIntroFlashVolume ? m_introEase : 1.0f)
                               : ((params.isIntroFlashVolume && !params.colorFilterEdited) ? 0.0f : 1.0f);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        auto* cb = static_cast<PostProcessCBData*>(mapped.pData);
        std::memset(cb, 0, sizeof(PostProcessCBData));
        cb->texelSize[0] = 1.0f / static_cast<float>(m_width > 0 ? m_width : 1u);
        cb->texelSize[1] = 1.0f / static_cast<float>(m_height > 0 ? m_height : 1u);
        cb->useLinear = (enableEffects && params.useLinear && params.toggleLinear) ? 1 : 0;
        cb->useColorAdj = (enableEffects && params.toggleColorAdj && params.useColorAdj) ? 1 : 0;
        cb->postExposure = curExposure;
        cb->contrast = params.contrast;
        cb->saturation = params.saturation;
        cb->useLGG = (enableEffects && params.useLGG && params.toggleLGG) ? 1 : 0;
        for (int i = 0; i < 3; ++i) {
            cb->colorFilter[i] = 1.0f + (params.colorFilter[i] - 1.0f) * cfWeight;
        }
        cb->colorFilter[3] = 1.0f;
        for (int i = 0; i < 4; ++i) {
            cb->lift[i] = params.lift[i];
            cb->gamma[i] = params.gamma[i];
            cb->gain[i] = params.gain[i];
        }
        cb->useCA = (enableEffects && params.useCA && effCA) ? 1 : 0;
        cb->caIntensity = params.caIntensity;
        cb->useDOF = (enableEffects && params.useDOF && effDOF) ? 1 : 0;
        cb->dofRadius = curDof;
        cb->usePanini = (enableEffects && params.usePanini && params.togglePanini) ? 1 : 0;
        cb->paniniDistance = params.paniniDistance;
        cb->paniniCrop = params.paniniCrop;
        ctx->Unmap(m_cbuffer.Get(), 0);
    }

    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    ID3D11Buffer* cb = m_cbuffer.Get();
    ctx->PSSetConstantBuffers(0, 1, &cb);
    ID3D11ShaderResourceView* srv = m_sceneSrv.Get();
    ctx->PSSetShaderResources(0, 1, &srv);
    ID3D11SamplerState* samp = m_sampler.Get();
    ctx->PSSetSamplers(0, 1, &samp);
    ctx->RSSetState(m_rasterState.Get());
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    const float bf[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(m_blendState.Get(), bf, 0xFFFFFFFF);

    ctx->Draw(3, 0);

    ID3D11ShaderResourceView* nullSrv = nullptr;
    ctx->PSSetShaderResources(0, 1, &nullSrv);
}

} // namespace ba
