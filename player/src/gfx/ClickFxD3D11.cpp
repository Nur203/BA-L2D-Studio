// Adapted from CialloKing/ba-click-fx-desktop (GPL-2.0).
// Embeds authentic native C++20 simulation, ring/trail meshes, LZ4-packed
// textures, and Unity Bloom HLSL pipeline onto our D3D11 backbuffer.
// Standalone overlay windowing, WGC capture, DirectComposition, and Spout2 are excluded.

#include "EmbeddedShaders.h"
#include "gfx/ClickFxD3D11.h"

#include "bafx/core/color_space.hpp"
#include "bafx/packed_fx_textures.hpp"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>

namespace ba {

namespace {

constexpr size_t kInitialVertexCap = 4096;
constexpr float kBloomIntensity = 2.1f;
constexpr float kBloomThreshold = 1.0f;
constexpr float kBloomSoftKnee = 0.0f;
constexpr float kBloomClamp = 65472.0f;

struct alignas(16) ViewportCB {
    float viewportSize[2];
    float pad[2];
};

struct alignas(16) BloomCB {
    float sourceTexelSize[2];
    float sampleScale;
    float exposureGain;
    float threshold;
    float knee;
    float clampValue;
    float bloomEnabled;
};
static_assert(sizeof(BloomCB) == 32);

D3D11_RENDER_TARGET_BLEND_DESC sourceOverRtBlend() {
    D3D11_RENDER_TARGET_BLEND_DESC rt{};
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_ONE;
    rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    return rt;
}

D3D11_RENDER_TARGET_BLEND_DESC additiveRtBlend() {
    D3D11_RENDER_TARGET_BLEND_DESC rt{};
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_ONE;
    rt.DestBlend = D3D11_BLEND_ONE;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    return rt;
}

Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> uploadPackedTexture(
    ID3D11Device* device, bafx::windows::PackedFxTextureId id) {
    auto decoded = bafx::windows::decodePackedFxTexture(id);
    if (!decoded.pixels || decoded.width == 0 || decoded.height == 0) return nullptr;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = decoded.width;
    td.Height = decoded.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_IMMUTABLE;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA initData{};
    initData.pSysMem = decoded.pixels.get();
    initData.SysMemPitch = decoded.rowPitch;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
    if (FAILED(device->CreateTexture2D(&td, &initData, &tex))) return nullptr;

    D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
    srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
    srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    srvDesc.Texture2D.MostDetailedMip = 0;
    srvDesc.Texture2D.MipLevels = 1;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    if (FAILED(device->CreateShaderResourceView(tex.Get(), &srvDesc, &srv))) return nullptr;
    return srv;
}

} // namespace

ClickFxD3D11::ClickFxD3D11() : m_runtime(20260716u) {
    if (auto t = bafx::core::createRelativeOklchTheme("#4ca7ff")) {
        m_theme = *t;
    }
    syncLayerVisibility();
}

ClickFxD3D11::~ClickFxD3D11() {
    shutdown();
}

bool ClickFxD3D11::init(ID3D11Device* device, uint32_t width, uint32_t height,
                        const std::filesystem::path& shaderPath) {
    shutdown();
    m_device = device;
    if (!m_device) return false;
    m_width = std::clamp(width > 0 ? width : 1280u, 1u, 8192u);
    m_height = std::clamp(height > 0 ? height : 720u, 1u, 8192u);

    if (!createShaders(shaderPath) || !createStates() || !loadPackedTextures()) {
        shutdown();
        return false;
    }
    updateBloomPlan();

    D3D11_BUFFER_DESC vcb{};
    vcb.ByteWidth = sizeof(ViewportCB);
    vcb.Usage = D3D11_USAGE_DYNAMIC;
    vcb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    vcb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&vcb, nullptr, &m_viewportCb))) {
        shutdown();
        return false;
    }

    D3D11_BUFFER_DESC bcb{};
    bcb.ByteWidth = sizeof(BloomCB);
    bcb.Usage = D3D11_USAGE_DYNAMIC;
    bcb.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    bcb.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&bcb, nullptr, &m_bloomCb))) {
        shutdown();
        return false;
    }

    m_vbCapacity = kInitialVertexCap;
    D3D11_BUFFER_DESC vbDesc{};
    vbDesc.ByteWidth = static_cast<UINT>(m_vbCapacity * sizeof(bafx::fx::geometry::SpriteVertex));
    vbDesc.Usage = D3D11_USAGE_DYNAMIC;
    vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    vbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&vbDesc, nullptr, &m_vb))) {
        shutdown();
        return false;
    }

    m_batchVerts.reserve(kInitialVertexCap);
    m_simTime = bafx::fx::SimulationTime{0};
    return true;
}

void ClickFxD3D11::shutdown() {
    clear();
    releaseTargets();
    m_texCircle.Reset();
    m_texRing.Reset();
    m_texTriangle.Reset();
    m_texTrail.Reset();
    m_blendPremul.Reset();
    m_blendOverwrite.Reset();
    m_blendEmission.Reset();
    m_blendCross.Reset();
    m_depthState.Reset();
    m_rasterScissor.Reset();
    m_rasterState.Reset();
    m_samplerRepeat.Reset();
    m_samplerClamp.Reset();
    m_vb.Reset();
    m_vbCapacity = 0;
    m_bloomCb.Reset();
    m_viewportCb.Reset();
    m_inputLayout.Reset();
    m_psFinal.Reset();
    m_psUp.Reset();
    m_psDown.Reset();
    m_psPrefilter.Reset();
    m_psTrail.Reset();
    m_psAdditive.Reset();
    m_psDissolve.Reset();
    m_psCross.Reset();
    m_vsFull.Reset();
    m_vsSprite.Reset();
    m_device = nullptr;
    m_width = 0;
    m_height = 0;
    m_batchVerts.clear();
}

void ClickFxD3D11::resize(uint32_t width, uint32_t height) {
    if (!m_device || width == 0 || height == 0) return;
    width = std::clamp(width, 1u, 8192u);
    height = std::clamp(height, 1u, 8192u);
    if (width == m_width && height == m_height) return;
    m_width = width;
    m_height = height;
    if (m_targetsAllocated) {
        allocateTargets();
    } else {
        updateBloomPlan();
    }
}

void ClickFxD3D11::setEnabled(bool enabled) {
    if (m_enabled == enabled) return;
    m_enabled = enabled;
    if (!enabled) {
        clear();
        releaseTargets();
    }
}

void ClickFxD3D11::setClickEnabled(bool enabled) {
    if (m_clickEnabled == enabled) return;
    m_clickEnabled = enabled;
    syncLayerVisibility();
}

void ClickFxD3D11::setTrailEnabled(bool enabled) {
    if (m_trailEnabled == enabled) return;
    m_trailEnabled = enabled;
    syncLayerVisibility();
}

void ClickFxD3D11::setEcoMode(bool eco) {
    if (m_ecoMode == eco) return;
    m_ecoMode = eco;
    if (m_device && m_width > 0 && m_height > 0) {
        if (m_targetsAllocated) {
            allocateTargets();
        } else {
            updateBloomPlan();
        }
    }
}

void ClickFxD3D11::setPaused(bool paused) {
    m_paused = paused;
}

void ClickFxD3D11::syncLayerVisibility() {
    bafx::fx::EffectLayerVisibility vis{};
    vis.centerDisk = m_clickEnabled;
    vis.dissolveRings = m_clickEnabled;
    vis.clickShards = m_clickEnabled;
    vis.trailShards = m_trailEnabled;
    vis.trail = m_trailEnabled;
    m_runtime.setLayerVisibility(vis);
}

bool ClickFxD3D11::createShaders(const std::filesystem::path& shaderPath) {
    std::string source;
    std::error_code ec;
    if (!shaderPath.empty() && std::filesystem::exists(shaderPath, ec)) {
        std::ifstream ifs(shaderPath, std::ios::binary);
        std::stringstream ss;
        ss << ifs.rdbuf();
        source = ss.str();
    }
    if (source.empty()) {
        source.assign(ba::shaders::kClickFxHlsl.data(), ba::shaders::kClickFxHlsl.size());
    }

    auto compile = [&](const char* entry, const char* target, Microsoft::WRL::ComPtr<ID3DBlob>& out) {
        Microsoft::WRL::ComPtr<ID3DBlob> err;
        const UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
        if (FAILED(D3DCompile(source.data(), source.size(), "click_fx_d3d11.hlsl",
                              nullptr, nullptr, entry, target, flags, 0, &out, &err))) {
            if (err) std::fprintf(stderr, "[ClickFx %s] %s\n", entry,
                                  static_cast<const char*>(err->GetBufferPointer()));
            return false;
        }
        return true;
    };

    Microsoft::WRL::ComPtr<ID3DBlob> vsSprite, vsFull;
    Microsoft::WRL::ComPtr<ID3DBlob> psCross, psDissolve, psAdd, psTrail;
    Microsoft::WRL::ComPtr<ID3DBlob> psPre, psDown, psUp, psFinal;
    if (!compile("SpriteVertex", "vs_5_0", vsSprite) ||
        !compile("FullscreenVertex", "vs_5_0", vsFull) ||
        !compile("CrossPixel", "ps_5_0", psCross) ||
        !compile("DissolvePixel", "ps_5_0", psDissolve) ||
        !compile("AdditivePixel", "ps_5_0", psAdd) ||
        !compile("TrailPixel", "ps_5_0", psTrail) ||
        !compile("PrefilterPixel", "ps_5_0", psPre) ||
        !compile("DownsamplePixel", "ps_5_0", psDown) ||
        !compile("UpsamplePixel", "ps_5_0", psUp) ||
        !compile("FinalPremulCompositePixel", "ps_5_0", psFinal)) {
        return false;
    }

    using V = bafx::fx::geometry::SpriteVertex;
    const D3D11_INPUT_ELEMENT_DESC layout[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT,       0, static_cast<UINT>(offsetof(V, position)),          D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT,       0, static_cast<UINT>(offsetof(V, uv)),                D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, static_cast<UINT>(offsetof(V, color)),             D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32_FLOAT,          0, static_cast<UINT>(offsetof(V, intensity)),         D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 2, DXGI_FORMAT_R32_FLOAT,          0, static_cast<UINT>(offsetof(V, dissolveThreshold)), D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 3, DXGI_FORMAT_R32_FLOAT,          0, static_cast<UINT>(offsetof(V, bloomEnabled)),      D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 4, DXGI_FORMAT_R32_FLOAT,          0, static_cast<UINT>(offsetof(V, coverageFactor)),    D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 5, DXGI_FORMAT_R32_FLOAT,          0, static_cast<UINT>(offsetof(V, globalOpacity)),     D3D11_INPUT_PER_VERTEX_DATA, 0},
    };

    return SUCCEEDED(m_device->CreateVertexShader(vsSprite->GetBufferPointer(), vsSprite->GetBufferSize(), nullptr, &m_vsSprite)) &&
           SUCCEEDED(m_device->CreateInputLayout(layout, static_cast<UINT>(std::size(layout)),
                                                 vsSprite->GetBufferPointer(), vsSprite->GetBufferSize(), &m_inputLayout)) &&
           SUCCEEDED(m_device->CreateVertexShader(vsFull->GetBufferPointer(), vsFull->GetBufferSize(), nullptr, &m_vsFull)) &&
           SUCCEEDED(m_device->CreatePixelShader(psCross->GetBufferPointer(), psCross->GetBufferSize(), nullptr, &m_psCross)) &&
           SUCCEEDED(m_device->CreatePixelShader(psDissolve->GetBufferPointer(), psDissolve->GetBufferSize(), nullptr, &m_psDissolve)) &&
           SUCCEEDED(m_device->CreatePixelShader(psAdd->GetBufferPointer(), psAdd->GetBufferSize(), nullptr, &m_psAdditive)) &&
           SUCCEEDED(m_device->CreatePixelShader(psTrail->GetBufferPointer(), psTrail->GetBufferSize(), nullptr, &m_psTrail)) &&
           SUCCEEDED(m_device->CreatePixelShader(psPre->GetBufferPointer(), psPre->GetBufferSize(), nullptr, &m_psPrefilter)) &&
           SUCCEEDED(m_device->CreatePixelShader(psDown->GetBufferPointer(), psDown->GetBufferSize(), nullptr, &m_psDown)) &&
           SUCCEEDED(m_device->CreatePixelShader(psUp->GetBufferPointer(), psUp->GetBufferSize(), nullptr, &m_psUp)) &&
           SUCCEEDED(m_device->CreatePixelShader(psFinal->GetBufferPointer(), psFinal->GetBufferSize(), nullptr, &m_psFinal));
}

bool ClickFxD3D11::createStates() {
    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sd, &m_samplerClamp))) return false;

    sd.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    if (FAILED(m_device->CreateSamplerState(&sd, &m_samplerRepeat))) return false;

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rd, &m_rasterState))) return false;
    rd.ScissorEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rd, &m_rasterScissor))) return false;

    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable = FALSE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ds.StencilEnable = FALSE;
    if (FAILED(m_device->CreateDepthStencilState(&ds, &m_depthState))) return false;

    D3D11_BLEND_DESC crossBd{};
    crossBd.RenderTarget[0] = sourceOverRtBlend();
    if (FAILED(m_device->CreateBlendState(&crossBd, &m_blendCross))) return false;

    D3D11_BLEND_DESC emBd{};
    emBd.RenderTarget[0] = additiveRtBlend();
    if (FAILED(m_device->CreateBlendState(&emBd, &m_blendEmission))) return false;

    D3D11_BLEND_DESC owBd{};
    owBd.RenderTarget[0].BlendEnable = FALSE;
    owBd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&owBd, &m_blendOverwrite))) return false;

    D3D11_BLEND_DESC pmBd{};
    pmBd.RenderTarget[0] = sourceOverRtBlend();
    return SUCCEEDED(m_device->CreateBlendState(&pmBd, &m_blendPremul));
}

bool ClickFxD3D11::loadPackedTextures() {
    using Id = bafx::windows::PackedFxTextureId;
    m_texCircle = uploadPackedTexture(m_device, Id::CenterDisk);
    m_texRing = uploadPackedTexture(m_device, Id::DissolveRing);
    m_texTriangle = uploadPackedTexture(m_device, Id::TriangleAtlas);
    m_texTrail = uploadPackedTexture(m_device, Id::Trail);
    return m_texCircle && m_texRing && m_texTriangle && m_texTrail;
}

bool ClickFxD3D11::createRt(RenderTarget& rt, uint32_t w, uint32_t h) {
    rt.width = std::max(1u, w);
    rt.height = std::max(1u, h);
    D3D11_TEXTURE2D_DESC td{};
    td.Width = rt.width;
    td.Height = rt.height;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(m_device->CreateTexture2D(&td, nullptr, &rt.tex))) return false;
    if (FAILED(m_device->CreateRenderTargetView(rt.tex.Get(), nullptr, &rt.rtv))) return false;
    return SUCCEEDED(m_device->CreateShaderResourceView(rt.tex.Get(), nullptr, &rt.srv));
}

void ClickFxD3D11::updateBloomPlan() {
    m_bloomPlan = {};
    if (m_width == 0 || m_height == 0) return;
    const bafx::core::BloomExtent bloomSrc{
        static_cast<int32_t>(m_ecoMode ? std::max(1u, m_width / 2u) : m_width),
        static_cast<int32_t>(m_ecoMode ? std::max(1u, m_height / 2u) : m_height)};
    const auto planned = bafx::core::planUnityBloom(bloomSrc, {bloomDiffusion(), 0.0f, kBloomIntensity});
    if (planned.status == bafx::core::UnityBloomStatus::Ok && planned.plan.mipCount > 0) {
        m_bloomPlan = planned.plan;
    }
}

void ClickFxD3D11::releaseTargets() {
    m_bloomDown.clear();
    m_bloomUp.clear();
    m_msaaSampleCount = 1;
    m_directRt = {};
    m_targetsAllocated = false;
}

bool ClickFxD3D11::allocateTargets() {
    releaseTargets();
    if (!m_device || m_width == 0 || m_height == 0) return false;
    if (!createRt(m_directRt, m_width, m_height)) {
        releaseTargets();
        return false;
    }

    updateBloomPlan();
    if (m_bloomPlan.mipCount == 0) {
        releaseTargets();
        return false;
    }

    m_bloomDown.resize(m_bloomPlan.mipCount);
    m_bloomUp.resize(m_bloomPlan.mipCount > 1 ? (m_bloomPlan.mipCount - 1) : 0);
    for (size_t i = 0; i < m_bloomPlan.mipCount; ++i) {
        const auto ext = m_bloomPlan.mipChain[i];
        if (!createRt(m_bloomDown[i], static_cast<uint32_t>(ext.width), static_cast<uint32_t>(ext.height))) {
            releaseTargets();
            return false;
        }
        if (i < m_bloomUp.size()) {
            if (!createRt(m_bloomUp[i], static_cast<uint32_t>(ext.width), static_cast<uint32_t>(ext.height))) {
                releaseTargets();
                return false;
            }
        }
    }
    m_targetsAllocated = true;
    m_idleSeconds = 0.0f;
    return true;
}

void ClickFxD3D11::advanceEventClock(double eventTimeSec) {
    if (eventTimeSec >= 0.0 && std::isfinite(eventTimeSec)) {
        if (m_lastEventTimeSec >= 0.0) {
            const double delta = std::clamp(eventTimeSec - m_lastEventTimeSec, 0.0, 0.05);
            if (delta > 0.0) {
                const auto stepNs = std::max<int64_t>(1, static_cast<int64_t>(std::llround(delta * 1e9)));
                m_simTime += bafx::fx::SimulationTime{stepNs};
            }
        }
        m_lastEventTimeSec = eventTimeSec;
    }
}

void ClickFxD3D11::onPointerDown(float x, float y, uint32_t pointerId, double eventTimeSec) {
    if (!m_enabled || m_paused || (!m_clickEnabled && !m_trailEnabled)) return;
    if (!std::isfinite(x) || !std::isfinite(y) || m_width == 0 || m_height == 0) return;
    advanceEventClock(eventTimeSec);
    if (m_pointerHeld) {
        m_runtime.pointerUp(m_simTime);
    }
    m_pointerHeld = true;
    m_activePointerId = pointerId;
    m_hasSpline = true;
    m_splineLastRawX = x;
    m_splineLastRawY = y;
    m_splineLastMidX = x;
    m_splineLastMidY = y;
    m_runtime.pointerDown({x, y}, viewport(), m_simTime);
}

void ClickFxD3D11::onPointerMove(float x, float y, uint32_t pointerId, double eventTimeSec) {
    if (!m_enabled || m_paused || !m_pointerHeld || pointerId != m_activePointerId) return;
    if (!std::isfinite(x) || !std::isfinite(y) || m_width == 0 || m_height == 0) return;

    const auto startTime = m_simTime;
    advanceEventClock(eventTimeSec);
    const auto endTime = m_simTime;

    if (!m_hasSpline) {
        m_hasSpline = true;
        m_splineLastRawX = x;
        m_splineLastRawY = y;
        m_splineLastMidX = x;
        m_splineLastMidY = y;
        m_runtime.pointerMove({x, y}, viewport(), m_simTime);
        return;
    }

    // Exact WebGL parity: quadratic Bezier midpoint spline (useBaClickFx.js)
    const float dx = x - m_splineLastRawX;
    const float dy = y - m_splineLastRawY;
    const float dist = std::hypot(dx, dy);
    if (dist < 1.5f) return;

    const float nextMidX = (m_splineLastRawX + x) * 0.5f;
    const float nextMidY = (m_splineLastRawY + y) * 0.5f;
    const float ax = m_splineLastMidX;
    const float ay = m_splineLastMidY;
    const float cx = m_splineLastRawX;
    const float cy = m_splineLastRawY;
    const float bx = nextMidX;
    const float by = nextMidY;

    const float segLen = std::hypot(cx - ax, cy - ay) + std::hypot(bx - cx, by - cy);
    const int steps = std::min(12, std::max(1, static_cast<int>(std::ceil(segLen / 8.0f))));
    const int64_t spanNs = std::max<int64_t>(0, (endTime - startTime).count());

    const auto vp = viewport();
    for (int i = 1; i <= steps; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(steps);
        const float inv = 1.0f - t;
        const float qx = inv * inv * ax + 2.0f * inv * t * cx + t * t * bx;
        const float qy = inv * inv * ay + 2.0f * inv * t * cy + t * t * by;
        const auto sampleTime = (spanNs > 0)
            ? (startTime + bafx::fx::SimulationTime{(spanNs * i) / steps})
            : (endTime + bafx::fx::SimulationTime{static_cast<int64_t>(i) * 50000LL});
        if (sampleTime > m_simTime) m_simTime = sampleTime;
        m_runtime.pointerMove({qx, qy}, vp, sampleTime);
    }

    m_splineLastRawX = x;
    m_splineLastRawY = y;
    m_splineLastMidX = nextMidX;
    m_splineLastMidY = nextMidY;
}

void ClickFxD3D11::onPointerUp(uint32_t pointerId, double eventTimeSec) {
    if (!m_pointerHeld || pointerId != m_activePointerId) return;
    advanceEventClock(eventTimeSec);
    if (m_hasSpline) {
        const float rem = std::hypot(m_splineLastRawX - m_splineLastMidX, m_splineLastRawY - m_splineLastMidY);
        if (rem >= 1.5f) {
            m_runtime.pointerMove({m_splineLastRawX, m_splineLastRawY}, viewport(), m_simTime);
        }
        m_hasSpline = false;
    }
    m_pointerHeld = false;
    m_lastEventTimeSec = -1.0;
    m_runtime.pointerUp(m_simTime);
}

void ClickFxD3D11::clearPointers() {
    m_hasSpline = false;
    m_lastEventTimeSec = -1.0;
    if (!m_pointerHeld) return;
    m_pointerHeld = false;
    m_runtime.pointerCancel(m_simTime);
}

void ClickFxD3D11::clear() {
    m_pointerHeld = false;
    m_hasSpline = false;
    m_lastEventTimeSec = -1.0;
    m_runtime.discardActiveEffects();
    m_snapshotWorkspace.reset();
    m_lastDrawCalls = 0;
}

void ClickFxD3D11::boom(float x, float y) {
    onPointerDown(x, y, 0);
    onPointerUp(0);
}

void ClickFxD3D11::update(float dtSec) {
    if (m_paused) return;
    const float dt = std::isfinite(dtSec) ? std::clamp(dtSec, 0.0f, 0.1f) : 0.0f;
    if (dt > 0.0f) {
        const auto stepNs = std::max<int64_t>(1, static_cast<int64_t>(std::llround(static_cast<double>(dt) * 1e9)));
        m_simTime += bafx::fx::SimulationTime{stepNs};
    }
    m_runtime.advance(m_simTime);
    m_runtime.onFrameRendered(m_simTime);
    if (m_width > 0 && m_height > 0) {
        m_runtime.snapshotInto(viewport(), m_simTime, m_snapshotWorkspace);
    }
    if (hasVisibleEffects() || m_pointerHeld) {
        m_idleSeconds = 0.0f;
    } else if (m_targetsAllocated) {
        m_idleSeconds += dt;
        if (m_idleSeconds >= 3.0f) {
            releaseTargets();
        }
    }
}

bool ClickFxD3D11::hasVisibleEffects() const {
    return m_enabled && m_width > 0 && m_height > 0 && m_snapshotWorkspace.frame.hasDrawableContent();
}

size_t ClickFxD3D11::activeShardCount() const {
    size_t count = 0;
    for (const auto& sp : m_snapshotWorkspace.frame.sprites) {
        if (sp.kind == bafx::fx::SpriteKind::Triangle) ++count;
    }
    return count;
}

size_t ClickFxD3D11::activeTrailPoints() const {
    const auto& frame = m_snapshotWorkspace.frame;
    if (!frame.trailStrokes.empty()) {
        size_t total = 0;
        for (const auto& s : frame.trailStrokes) total += s.points.size();
        return total;
    }
    return frame.trail.size();
}

void ClickFxD3D11::unbindSrvs(ID3D11DeviceContext* ctx) {
    ID3D11ShaderResourceView* nulls[2] = {nullptr, nullptr};
    ctx->PSSetShaderResources(0, 2, nulls);
}

void ClickFxD3D11::flushMaterialBatch(ID3D11DeviceContext* ctx) {
    if (m_batchVerts.empty() || !m_batchTex || !m_batchPs || !m_batchBlend) {
        m_batchVerts.clear();
        return;
    }

    if (m_batchVerts.size() > m_vbCapacity) {
        const size_t newCap = std::max(m_batchVerts.size(), m_vbCapacity * 2);
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth = static_cast<UINT>(newCap * sizeof(bafx::fx::geometry::SpriteVertex));
        desc.Usage = D3D11_USAGE_DYNAMIC;
        desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        Microsoft::WRL::ComPtr<ID3D11Buffer> newVb;
        if (FAILED(m_device->CreateBuffer(&desc, nullptr, &newVb))) {
            m_batchVerts.clear();
            return;
        }
        m_vb = std::move(newVb);
        m_vbCapacity = newCap;
    }

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_vb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, m_batchVerts.data(),
                    m_batchVerts.size() * sizeof(bafx::fx::geometry::SpriteVertex));
        ctx->Unmap(m_vb.Get(), 0);
    }

    const float bf[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx->OMSetBlendState(m_batchBlend, bf, 0xFFFFFFFF);
    ctx->PSSetShader(m_batchPs, nullptr, 0);
    ctx->PSSetShaderResources(0, 1, &m_batchTex);
    ctx->PSSetSamplers(0, 1, &m_batchSampler);
    UINT stride = sizeof(bafx::fx::geometry::SpriteVertex);
    UINT offset = 0;
    ID3D11Buffer* vb = m_vb.Get();
    ctx->IASetVertexBuffers(0, 1, &vb, &stride, &offset);
    ctx->Draw(static_cast<UINT>(m_batchVerts.size()), 0);
    ++m_lastDrawCalls;
    m_batchVerts.clear();
}

void ClickFxD3D11::queueVertices(const std::span<const bafx::fx::geometry::SpriteVertex> verts,
                                 ID3D11ShaderResourceView* tex,
                                 ID3D11SamplerState* sampler,
                                 ID3D11PixelShader* ps,
                                 ID3D11BlendState* blend) {
    if (verts.empty()) return;
    for (const auto& v : verts) {
        if (!m_hasBounds) {
            m_fxMinX = m_fxMaxX = v.position[0];
            m_fxMinY = m_fxMaxY = v.position[1];
            m_hasBounds = true;
        } else {
            m_fxMinX = std::min(m_fxMinX, v.position[0]);
            m_fxMinY = std::min(m_fxMinY, v.position[1]);
            m_fxMaxX = std::max(m_fxMaxX, v.position[0]);
            m_fxMaxY = std::max(m_fxMaxY, v.position[1]);
        }
    }
    if (!m_batchVerts.empty() &&
        (m_batchTex != tex || m_batchSampler != sampler || m_batchPs != ps || m_batchBlend != blend)) {
        flushMaterialBatch(m_activeCtx);
    }
    m_batchTex = tex;
    m_batchSampler = sampler;
    m_batchPs = ps;
    m_batchBlend = blend;
    m_batchVerts.insert(m_batchVerts.end(), verts.begin(), verts.end());
}

void ClickFxD3D11::drawFullscreenPass(ID3D11DeviceContext* ctx,
                                      ID3D11RenderTargetView* targetRtv,
                                      uint32_t vpW, uint32_t vpH,
                                      ID3D11PixelShader* ps,
                                      ID3D11ShaderResourceView* srv0,
                                      ID3D11ShaderResourceView* srv1,
                                      ID3D11BlendState* blend,
                                      uint32_t srcW, uint32_t srcH,
                                      float sampleScale,
                                      float exposureGain,
                                      bool bloomEnabled,
                                      const D3D11_RECT* scissorRect) {
    unbindSrvs(ctx);

    BloomCB cb{};
    cb.sourceTexelSize[0] = 1.0f / static_cast<float>(std::max(1u, srcW));
    cb.sourceTexelSize[1] = 1.0f / static_cast<float>(std::max(1u, srcH));
    cb.sampleScale = sampleScale;
    cb.exposureGain = exposureGain;
    const float thresholdLinear = bafx::core::unityGammaToLinearChannel(kBloomThreshold);
    cb.threshold = thresholdLinear;
    cb.knee = thresholdLinear * kBloomSoftKnee + 0.00001f;
    cb.clampValue = bafx::core::unityGammaToLinearChannel(kBloomClamp);
    cb.bloomEnabled = bloomEnabled ? 1.0f : 0.0f;

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_bloomCb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        ctx->Unmap(m_bloomCb.Get(), 0);
    }

    ID3D11RenderTargetView* rtvs[] = {targetRtv};
    ctx->OMSetRenderTargets(1, rtvs, nullptr);
    D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(vpW), static_cast<float>(vpH), 0.0f, 1.0f};
    ctx->RSSetViewports(1, &vp);

    const float bf[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx->OMSetBlendState(blend, bf, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    if (scissorRect && m_rasterScissor) {
        ctx->RSSetState(m_rasterScissor.Get());
        ctx->RSSetScissorRects(1, scissorRect);
    } else {
        ctx->RSSetState(m_rasterState.Get());
    }
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vsFull.Get(), nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);
    ID3D11Buffer* cbs[] = {m_bloomCb.Get()};
    ctx->PSSetConstantBuffers(1, 1, cbs);
    ctx->PSSetSamplers(0, 1, m_samplerClamp.GetAddressOf());
    ID3D11ShaderResourceView* srvs[] = {srv0, srv1};
    ctx->PSSetShaderResources(0, 2, srvs);
    ctx->Draw(3, 0);
    ++m_lastDrawCalls;
    if (scissorRect) {
        ctx->RSSetState(m_rasterState.Get());
    }
    unbindSrvs(ctx);
}

void ClickFxD3D11::draw(ID3D11DeviceContext* ctx, ID3D11RenderTargetView* backbufferRtv) {
    m_lastDrawCalls = 0;
    if (!m_enabled || !m_device || !ctx || !backbufferRtv ||
        m_width == 0 || m_height == 0 || !m_vsSprite) {
        return;
    }

    const auto& frame = m_runtime.snapshotInto(viewport(), m_simTime, m_snapshotWorkspace);
    if (!frame.hasDrawableContent()) return;

    // Lazy-allocate GPU targets on first active frame (0 MB when idle)
    if (!m_targetsAllocated || !m_directRt.rtv) {
        if (!allocateTargets()) return;
    }
    m_idleSeconds = 0.0f;

    unbindSrvs(ctx);
    ctx->GSSetShader(nullptr, nullptr, 0);
    ctx->HSSetShader(nullptr, nullptr, 0);
    ctx->DSSetShader(nullptr, nullptr, 0);

    const float clearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx->ClearRenderTargetView(m_directRt.rtv.Get(), clearZero);

    ViewportCB vcb{{static_cast<float>(m_width), static_cast<float>(m_height)}, {0.0f, 0.0f}};
    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_viewportCb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &vcb, sizeof(vcb));
        ctx->Unmap(m_viewportCb.Get(), 0);
    }

    ID3D11RenderTargetView* rtvs[1] = {m_directRt.rtv.Get()};
    ctx->OMSetRenderTargets(1, rtvs, nullptr);
    D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 1.0f};
    ctx->RSSetViewports(1, &vp);
    ctx->RSSetState(m_rasterState.Get());
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    ctx->IASetInputLayout(m_inputLayout.Get());
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(m_vsSprite.Get(), nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, m_viewportCb.GetAddressOf());

    m_activeCtx = ctx;
    m_batchVerts.clear();
    m_batchTex = nullptr;
    m_batchSampler = nullptr;
    m_batchPs = nullptr;
    m_batchBlend = nullptr;
    m_hasBounds = false;

    auto emitSprite = [&](const bafx::fx::Sprite& sprite) {
        switch (sprite.kind) {
        case bafx::fx::SpriteKind::CenterDisk: {
            const auto verts = bafx::fx::geometry::makeSpriteVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_texCircle.Get(), m_samplerRepeat.Get(), m_psCross.Get(), m_blendCross.Get());
            break;
        }
        case bafx::fx::SpriteKind::DissolveRing: {
            const auto verts = bafx::fx::geometry::makeRingVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_texRing.Get(), m_samplerClamp.Get(), m_psDissolve.Get(), m_blendEmission.Get());
            break;
        }
        case bafx::fx::SpriteKind::Triangle: {
            const auto verts = bafx::fx::geometry::makeSpriteVertices(sprite, frame.globalOpacity, m_theme);
            queueVertices(verts, m_texTriangle.Get(), m_samplerClamp.Get(), m_psAdditive.Get(), m_blendEmission.Get());
            break;
        }
        }
    };

    // Match ba-click-fx.js _drawGeometryBatches order so CenterDisk source-over never erases rings/bloom:
    // 1. CenterDisk, 2. Trail, 3. DissolveRing, 4. Triangle shards
    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::CenterDisk) emitSprite(sprite);
    }

    auto emitTrail = [&](std::span<const bafx::fx::TrailPoint> pts, float widthPx, float opacity) {
        const auto verts = bafx::fx::geometry::makeTrailVertices(
            pts, widthPx, opacity, frame.globalOpacity, m_theme, m_trailWorkspace);
        queueVertices(verts, m_texTrail.Get(), m_samplerClamp.Get(), m_psTrail.Get(), m_blendEmission.Get());
    };
    if (frame.trailStrokes.empty()) {
        emitTrail(frame.trail, frame.trailWidthPixels, frame.trailOpacity);
    } else {
        for (const auto& stroke : frame.trailStrokes) {
            emitTrail(stroke.points, stroke.widthPixels, stroke.opacity);
        }
    }

    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::DissolveRing) emitSprite(sprite);
    }
    for (const auto& sprite : frame.sprites) {
        if (sprite.kind == bafx::fx::SpriteKind::Triangle) emitSprite(sprite);
    }
    flushMaterialBatch(ctx);
    m_activeCtx = nullptr;
    unbindSrvs(ctx);

    // Authentic Unity Bloom pyramid reading directly from single m_directRt
    ID3D11ShaderResourceView* accumulated = nullptr;
    if (m_bloomPlan.mipCount > 0 && !m_bloomDown.empty()) {
        drawFullscreenPass(ctx, m_bloomDown[0].rtv.Get(),
                           m_bloomDown[0].width, m_bloomDown[0].height,
                           m_psPrefilter.Get(), m_directRt.srv.Get(), nullptr,
                           m_blendOverwrite.Get(), m_width, m_height,
                           m_bloomPlan.sampleScale, 0.0f, true);

        for (size_t i = 1; i < m_bloomPlan.mipCount; ++i) {
            drawFullscreenPass(ctx, m_bloomDown[i].rtv.Get(),
                               m_bloomDown[i].width, m_bloomDown[i].height,
                               m_psDown.Get(), m_bloomDown[i - 1].srv.Get(), nullptr,
                               m_blendOverwrite.Get(),
                               m_bloomDown[i - 1].width, m_bloomDown[i - 1].height,
                               m_bloomPlan.sampleScale, 0.0f, true);
        }

        accumulated = m_bloomDown[m_bloomPlan.mipCount - 1].srv.Get();
        for (size_t coarse = m_bloomPlan.mipCount - 1; coarse > 0; --coarse) {
            const size_t fine = coarse - 1;
            drawFullscreenPass(ctx, m_bloomUp[fine].rtv.Get(),
                               m_bloomUp[fine].width, m_bloomUp[fine].height,
                               m_psUp.Get(), accumulated, m_bloomDown[fine].srv.Get(),
                               m_blendOverwrite.Get(),
                               m_bloomDown[coarse].width, m_bloomDown[coarse].height,
                               m_bloomPlan.sampleScale, 0.0f, true);
            accumulated = m_bloomUp[fine].srv.Get();
        }
    }

    // Dynamic scissor rect around active ClickFX + generous 220px Bloom halo margin
    D3D11_RECT scissor{};
    const D3D11_RECT* scissorPtr = nullptr;
    if (m_hasBounds) {
        constexpr float kHaloMargin = 220.0f;
        scissor.left = static_cast<LONG>(std::clamp(std::floor(m_fxMinX - kHaloMargin), 0.0f, static_cast<float>(m_width)));
        scissor.top = static_cast<LONG>(std::clamp(std::floor(m_fxMinY - kHaloMargin), 0.0f, static_cast<float>(m_height)));
        scissor.right = static_cast<LONG>(std::clamp(std::ceil(m_fxMaxX + kHaloMargin), 0.0f, static_cast<float>(m_width)));
        scissor.bottom = static_cast<LONG>(std::clamp(std::ceil(m_fxMaxY + kHaloMargin), 0.0f, static_cast<float>(m_height)));
        if (scissor.right > scissor.left && scissor.bottom > scissor.top) {
            scissorPtr = &scissor;
        }
    }

    // Final premultiplied-alpha composite onto opaque backbuffer (saturated cyan + full WebGL bloom halo)
    drawFullscreenPass(ctx, backbufferRtv, m_width, m_height,
                       m_psFinal.Get(), m_directRt.srv.Get(), accumulated,
                       m_blendPremul.Get(),
                       accumulated ? m_bloomDown[0].width : m_width,
                       accumulated ? m_bloomDown[0].height : m_height,
                       m_bloomPlan.sampleScale, m_bloomPlan.exposureGain,
                       accumulated != nullptr, scissorPtr);
}

} // namespace ba
