#include "EmbeddedShaders.h"
#include "gfx/SubtitleRendererD3D11.h"
#include "spine/TouchPhysics.h"

#include <d3dcompiler.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ba {

namespace {

struct alignas(16) SubConstantBuffer {
    float rect[4];
    float opacity;
    float pad[3];
};

} // namespace

SubtitleRendererD3D11::SubtitleRendererD3D11() = default;

SubtitleRendererD3D11::~SubtitleRendererD3D11() {
    shutdown();
}

bool SubtitleRendererD3D11::init(ID3D11Device* device) {
    if (!device) return false;
    m_device = device;

    if (!m_rasterizer.init()) {
        std::fprintf(stderr, "[SubtitleRendererD3D11] Warning: failed to load subtitle font (NotoSans-Medium.ttf / fallback).\n");
    }

    if (!createD3DResources()) {
        shutdown();
        return false;
    }

    m_initialized = true;
    return true;
}

void SubtitleRendererD3D11::shutdown() {
    m_rasterizer.shutdown();
    m_outSrv.Reset();
    m_outTex.Reset();
    m_hudSrv.Reset();
    m_hudTex.Reset();
    m_hudW = m_hudH = 0;
    m_cachedHudText.clear();
    m_bubbleSrv.Reset();
    m_bubbleTex.Reset();
    m_bubbleW = m_bubbleH = 0;
    m_cachedBubbleText.clear();
    m_cachedBubbleSpeaker.clear();
    m_cachedBubbleStyle.clear();
    m_cachedBubbleTail = -1;
    m_cachedBubbleDpiBucket = 0;
    m_cachedBubbleVpWBucket = 0;
    releaseDebugHitboxResources();
    m_depthState.Reset();
    m_blendPremul.Reset();
    m_sampler.Reset();
    m_rast.Reset();
    m_cbuffer.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_device = nullptr;
    m_initialized = false;
    m_texW = m_texH = 0;
    m_cachedLines.clear();
}

bool SubtitleRendererD3D11::createD3DResources() {
    Microsoft::WRL::ComPtr<ID3DBlob> vsBlob, psBlob, errBlob;
    UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;

    if (FAILED(D3DCompile(ba::shaders::kSubtitleHlsl.data(), ba::shaders::kSubtitleHlsl.size(),
                          "subtitle.hlsl", nullptr, nullptr,
                          "VSMain", "vs_5_0", flags, 0, &vsBlob, &errBlob))) {
        if (errBlob) std::fprintf(stderr, "[SubtitleVS] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }
    if (FAILED(D3DCompile(ba::shaders::kSubtitleHlsl.data(), ba::shaders::kSubtitleHlsl.size(),
                          "subtitle.hlsl", nullptr, nullptr,
                          "PSMain", "ps_5_0", flags, 0, &psBlob, &errBlob))) {
        if (errBlob) std::fprintf(stderr, "[SubtitlePS] %s\n", static_cast<const char*>(errBlob->GetBufferPointer()));
        return false;
    }

    if (FAILED(m_device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_vs))) {
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &m_ps))) {
        return false;
    }

    D3D11_BUFFER_DESC cbDesc{};
    cbDesc.ByteWidth = sizeof(SubConstantBuffer);
    cbDesc.Usage = D3D11_USAGE_DYNAMIC;
    cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbDesc, nullptr, &m_cbuffer))) return false;

    D3D11_BLEND_DESC bd{};
    auto& rt = bd.RenderTarget[0];
    rt.BlendEnable = TRUE;
    rt.SrcBlend = D3D11_BLEND_ONE;
    rt.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOp = D3D11_BLEND_OP_ADD;
    rt.SrcBlendAlpha = D3D11_BLEND_ONE;
    rt.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
    rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(m_device->CreateBlendState(&bd, &m_blendPremul))) return false;

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(m_device->CreateSamplerState(&sd, &m_sampler))) return false;

    D3D11_RASTERIZER_DESC rd{};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = TRUE;
    if (FAILED(m_device->CreateRasterizerState(&rd, &m_rast))) return false;

    D3D11_DEPTH_STENCIL_DESC ds{};
    ds.DepthEnable = FALSE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    ds.StencilEnable = FALSE;
    if (FAILED(m_device->CreateDepthStencilState(&ds, &m_depthState))) return false;

    return true;
}

bool SubtitleRendererD3D11::uploadImage(ID3D11DeviceContext* ctx,
                                        const RasterImage& img,
                                        Microsoft::WRL::ComPtr<ID3D11Texture2D>& tex,
                                        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv,
                                        uint32_t& curW,
                                        uint32_t& curH) {
    if (!m_device || !ctx || img.width == 0 || img.height == 0 ||
        img.rgba.size() < static_cast<size_t>(img.width) * img.height * 4u) {
        return false;
    }

    if (!tex || !srv || curW != img.width || curH != img.height) {
        srv.Reset();
        tex.Reset();
        curW = 0;
        curH = 0;

        D3D11_TEXTURE2D_DESC td{};
        td.Width = img.width;
        td.Height = img.height;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DEFAULT;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA initData{};
        initData.pSysMem = img.rgba.data();
        initData.SysMemPitch = img.width * 4u;

        if (FAILED(m_device->CreateTexture2D(&td, &initData, &tex)) ||
            FAILED(m_device->CreateShaderResourceView(tex.Get(), nullptr, &srv))) {
            srv.Reset();
            tex.Reset();
            return false;
        }
        curW = img.width;
        curH = img.height;
        return true;
    }

    ctx->UpdateSubresource(tex.Get(), 0, nullptr, img.rgba.data(), img.width * 4u, 0);
    return true;
}

void SubtitleRendererD3D11::drawQuad(ID3D11DeviceContext* ctx,
                                     ID3D11RenderTargetView* backbufferRtv,
                                     float vpW,
                                     float vpH,
                                     ID3D11ShaderResourceView* srv,
                                     float leftPx,
                                     float topPx,
                                     float drawW,
                                     float drawH,
                                     float opacity) {
    if (!srv) return;

    SubConstantBuffer cb{};
    cb.rect[0] = (leftPx / vpW) * 2.0f - 1.0f;
    cb.rect[1] = 1.0f - (topPx / vpH) * 2.0f;
    cb.rect[2] = ((leftPx + drawW) / vpW) * 2.0f - 1.0f;
    cb.rect[3] = 1.0f - ((topPx + drawH) / vpH) * 2.0f;
    cb.opacity = std::clamp(opacity, 0.0f, 1.0f);

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(ctx->Map(m_cbuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
        std::memcpy(mapped.pData, &cb, sizeof(cb));
        ctx->Unmap(m_cbuffer.Get(), 0);
    }

    ID3D11RenderTargetView* rtvs[] = {backbufferRtv};
    ctx->OMSetRenderTargets(1, rtvs, nullptr);

    D3D11_VIEWPORT vp{0.0f, 0.0f, vpW, vpH, 0.0f, 1.0f};
    ctx->RSSetViewports(1, &vp);

    const float blendFactor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    ctx->OMSetBlendState(m_blendPremul.Get(), blendFactor, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(m_depthState.Get(), 0);
    ctx->RSSetState(m_rast.Get());
    ctx->GSSetShader(nullptr, nullptr, 0);
    ctx->HSSetShader(nullptr, nullptr, 0);
    ctx->DSSetShader(nullptr, nullptr, 0);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    ctx->VSSetShader(m_vs.Get(), nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, m_cbuffer.GetAddressOf());
    ctx->PSSetShader(m_ps.Get(), nullptr, 0);
    ctx->PSSetConstantBuffers(0, 1, m_cbuffer.GetAddressOf());
    ID3D11ShaderResourceView* srvs[] = {srv};
    ctx->PSSetShaderResources(0, 1, srvs);
    ctx->PSSetSamplers(0, 1, m_sampler.GetAddressOf());
    ctx->Draw(4, 0);

    ID3D11ShaderResourceView* nullSrv[] = {nullptr};
    ctx->PSSetShaderResources(0, 1, nullSrv);
}

void SubtitleRendererD3D11::draw(ID3D11DeviceContext* ctx,
                                 ID3D11RenderTargetView* backbufferRtv,
                                 float vpW,
                                 float vpH,
                                 const std::vector<std::string>& lines,
                                 float alpha,
                                 const SubtitleStyleConfig& style) {
    if (!m_initialized || !ctx || !backbufferRtv || !style.show || lines.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || !std::isfinite(alpha) ||
        alpha <= 0.001f || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    const bool dirty = (m_cachedLines != lines) ||
                       (m_cachedVpW != vpW) ||
                       (m_cachedVpH != vpH) ||
                       (m_cachedSize != style.size) ||
                       (m_cachedPosX != style.posX) ||
                       (m_cachedPosY != style.posY) ||
                       (m_cachedColor != style.color);
    if (dirty) {
        ID3D11ShaderResourceView* nullSrv[] = {nullptr};
        ctx->PSSetShaderResources(0, 1, nullSrv);

        RasterImage img;
        float leftPx = 0.0f, topPx = 0.0f, drawW = 0.0f, drawH = 0.0f;
        if (!m_rasterizer.rasterizeSubtitle(vpW, vpH, lines, style, img, leftPx, topPx, drawW, drawH) ||
            !uploadImage(ctx, img, m_outTex, m_outSrv, m_texW, m_texH)) {
            m_cachedLines.clear();
            return;
        }
        m_drawLeftPx = leftPx;
        m_drawTopPx = topPx;
        m_drawW = drawW;
        m_drawH = drawH;
        m_cachedLines = lines;
        m_cachedVpW = vpW;
        m_cachedVpH = vpH;
        m_cachedSize = style.size;
        m_cachedPosX = style.posX;
        m_cachedPosY = style.posY;
        m_cachedColor = style.color;
        ++m_rasterizeCount;
    }

    drawQuad(ctx, backbufferRtv, vpW, vpH, m_outSrv.Get(),
             m_drawLeftPx, m_drawTopPx, m_drawW, m_drawH, alpha);
}

void SubtitleRendererD3D11::drawCornerHud(ID3D11DeviceContext* ctx,
                                          ID3D11RenderTargetView* backbufferRtv,
                                          float vpW,
                                          float vpH,
                                          const std::string& text) {
    if (!m_initialized || !ctx || !backbufferRtv || text.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    if (text != m_cachedHudText || !m_hudSrv) {
        ID3D11ShaderResourceView* nullSrv[] = {nullptr};
        ctx->PSSetShaderResources(0, 1, nullSrv);

        RasterImage img;
        if (!m_rasterizer.rasterizeCornerHud(text, img) ||
            !uploadImage(ctx, img, m_hudTex, m_hudSrv, m_hudW, m_hudH)) {
            m_cachedHudText.clear();
            return;
        }
        m_cachedHudText = text;
    }

    const float left = vpW - static_cast<float>(m_hudW) - 14.0f;
    const float top = 14.0f;
    drawQuad(ctx, backbufferRtv, vpW, vpH, m_hudSrv.Get(),
             left, top, static_cast<float>(m_hudW), static_cast<float>(m_hudH), 1.0f);
}

void SubtitleRendererD3D11::drawSpeechBubble(ID3D11DeviceContext* ctx,
                                             ID3D11RenderTargetView* backbufferRtv,
                                             float vpW,
                                             float vpH,
                                             const std::string& text,
                                             float anchorX,
                                             float anchorY,
                                             float alpha,
                                             const SpeechBubbleStyle& style,
                                             float animScale,
                                             float animOffsetY) {
    if (!m_initialized || !ctx || !backbufferRtv || text.empty() ||
        !std::isfinite(vpW) || !std::isfinite(vpH) || !std::isfinite(alpha) ||
        alpha <= 0.001f || vpW < 1.0f || vpH < 1.0f) {
        return;
    }

    const int dpiBucket = static_cast<int>(std::lround(std::clamp(style.dpiScale, 0.75f, 2.0f) * 20.0f));
    const int vpWBucket = static_cast<int>(std::lround(vpW / 16.0f));
    const bool dirty = !m_bubbleSrv ||
                       (m_cachedBubbleText != text) ||
                       (m_cachedBubbleSpeaker != style.speaker) ||
                       (m_cachedBubbleStyle != style.style) ||
                       (m_cachedBubbleTail != style.tailSide) ||
                       (m_cachedBubblePlana != style.isPlana) ||
                       (m_cachedBubbleThemePlana != style.themeIsPlana) ||
                       (m_cachedBubbleCloseUp != style.isCloseUp) ||
                       (m_cachedBubbleDpiBucket != dpiBucket) ||
                       (style.isCloseUp && m_cachedBubbleVpWBucket != vpWBucket);
    if (dirty) {
        ID3D11ShaderResourceView* nullSrv[] = {nullptr};
        ctx->PSSetShaderResources(0, 1, nullSrv);

        SpeechBubbleStyle effStyle = style;
        effStyle.viewportW = vpW;
        RasterImage img;
        float tipX = 0.0f, tipY = 0.0f;
        if (!m_rasterizer.rasterizeSpeechBubble(text, effStyle, img, tipX, tipY) ||
            !uploadImage(ctx, img, m_bubbleTex, m_bubbleSrv, m_bubbleW, m_bubbleH)) {
            m_cachedBubbleText.clear();
            return;
        }
        m_bubbleTipX = tipX;
        m_bubbleTipY = tipY;
        m_cachedBubbleText = text;
        m_cachedBubbleSpeaker = style.speaker;
        m_cachedBubbleStyle = style.style;
        m_cachedBubbleTail = style.tailSide;
        m_cachedBubblePlana = style.isPlana;
        m_cachedBubbleThemePlana = style.themeIsPlana;
        m_cachedBubbleCloseUp = style.isCloseUp;
        m_cachedBubbleDpiBucket = dpiBucket;
        m_cachedBubbleVpWBucket = vpWBucket;
        ++m_rasterizeCount;
    }

    const float sc = std::clamp(animScale, 0.5f, 1.25f);
    const float drawW = static_cast<float>(m_bubbleW) * sc;
    const float drawH = static_cast<float>(m_bubbleH) * sc;
    const float scaledTipX = m_bubbleTipX * sc;
    const float scaledTipY = m_bubbleTipY * sc;
    const float margin = 10.0f;
    const float maxLeft = std::max(margin, vpW - drawW - margin);
    const float maxTop = std::max(margin, vpH - drawH - margin);
    const float left = std::clamp(anchorX - scaledTipX, margin, maxLeft);
    const float top = std::clamp(anchorY - scaledTipY + animOffsetY, margin, maxTop);
    drawQuad(ctx, backbufferRtv, vpW, vpH, m_bubbleSrv.Get(), left, top, drawW, drawH, alpha);
}

void SubtitleRendererD3D11::releaseDebugHitboxResources() {
    if (!m_debugTex && !m_debugSrv) return;
    m_debugSrv.Reset();
    m_debugTex.Reset();
    m_debugW = 0;
    m_debugH = 0;
}

void SubtitleRendererD3D11::computeSubtitlePreviewRect(float vpW,
                                                       float vpH,
                                                       const SubtitleStyleConfig& style,
                                                       float& outX,
                                                       float& outY,
                                                       float& outW,
                                                       float& outH) {
    OverlayRasterizer::computeSubtitlePreviewRect(vpW, vpH, style, outX, outY, outW, outH);
}

void SubtitleRendererD3D11::drawDebugHitboxes(ID3D11DeviceContext* ctx,
                                              ID3D11RenderTargetView* backbufferRtv,
                                              float vpW,
                                              float vpH,
                                              const std::vector<DebugHitboxRect>& boxes,
                                              bool editMode,
                                              const std::string& activeKey,
                                              int activeHandle,
                                              const SubtitleStyleConfig* subStyle,
                                              bool subActive) {
    if (!m_initialized || !ctx || !backbufferRtv || vpW <= 1.0f || vpH <= 1.0f || (boxes.empty() && !editMode)) return;

    RasterImage img;
    if (!m_rasterizer.rasterizeDebugHitboxes(vpW, vpH, boxes, editMode, activeKey, activeHandle,
                                             subStyle, subActive, img) ||
        !uploadImage(ctx, img, m_debugTex, m_debugSrv, m_debugW, m_debugH)) {
        return;
    }

    drawQuad(ctx, backbufferRtv, vpW, vpH, m_debugSrv.Get(), 0.0f, 0.0f, vpW, vpH, 1.0f);
}

} // namespace ba
