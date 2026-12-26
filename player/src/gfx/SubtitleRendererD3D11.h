#pragma once

#include "core/CharacterConfig.h"
#include "gfx/OverlayRasterizer.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ba {

struct DebugHitboxRect;

class SubtitleRendererD3D11 {
public:
    SubtitleRendererD3D11();
    ~SubtitleRendererD3D11();

    bool init(ID3D11Device* device);
    void shutdown();

    void draw(ID3D11DeviceContext* ctx,
              ID3D11RenderTargetView* backbufferRtv,
              float vpW,
              float vpH,
              const std::vector<std::string>& lines,
              float alpha,
              const SubtitleStyleConfig& style);

    void drawCornerHud(ID3D11DeviceContext* ctx,
                       ID3D11RenderTargetView* backbufferRtv,
                       float vpW,
                       float vpH,
                       const std::string& text);

    void drawSpeechBubble(ID3D11DeviceContext* ctx,
                          ID3D11RenderTargetView* backbufferRtv,
                          float vpW,
                          float vpH,
                          const std::string& text,
                          float anchorX,
                          float anchorY,
                          float alpha,
                          const SpeechBubbleStyle& style,
                          float animScale = 1.0f,
                          float animOffsetY = 0.0f);

    static void computeSubtitlePreviewRect(float vpW,
                                           float vpH,
                                           const SubtitleStyleConfig& style,
                                           float& outX,
                                           float& outY,
                                           float& outW,
                                           float& outH);

    void drawDebugHitboxes(ID3D11DeviceContext* ctx,
                           ID3D11RenderTargetView* backbufferRtv,
                           float vpW,
                           float vpH,
                           const std::vector<DebugHitboxRect>& boxes,
                           bool editMode = false,
                           const std::string& activeKey = {},
                           int activeHandle = -1,
                           const SubtitleStyleConfig* subStyle = nullptr,
                           bool subActive = false);
    void releaseDebugHitboxResources();

    bool isReady() const { return m_initialized; }
    uint32_t cachedWidth() const { return m_texW; }
    uint32_t cachedHeight() const { return m_texH; }
    uint64_t rasterizeCount() const { return m_rasterizeCount; }

private:
    bool createD3DResources();
    bool uploadImage(ID3D11DeviceContext* ctx,
                     const RasterImage& img,
                     Microsoft::WRL::ComPtr<ID3D11Texture2D>& tex,
                     Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv,
                     uint32_t& curW,
                     uint32_t& curH);
    void drawQuad(ID3D11DeviceContext* ctx,
                  ID3D11RenderTargetView* backbufferRtv,
                  float vpW,
                  float vpH,
                  ID3D11ShaderResourceView* srv,
                  float leftPx,
                  float topPx,
                  float drawW,
                  float drawH,
                  float opacity);

    ID3D11Device* m_device = nullptr;
    OverlayRasterizer m_rasterizer;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_outTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_outSrv;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_hudTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_hudSrv;
    uint32_t m_hudW = 0;
    uint32_t m_hudH = 0;
    std::string m_cachedHudText;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_bubbleTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_bubbleSrv;
    uint32_t m_bubbleW = 0;
    uint32_t m_bubbleH = 0;
    float m_bubbleTipX = 0.0f;
    float m_bubbleTipY = 0.0f;
    std::string m_cachedBubbleText;
    std::string m_cachedBubbleSpeaker;
    std::string m_cachedBubbleStyle;
    int m_cachedBubbleTail = -1;
    bool m_cachedBubblePlana = false;
    bool m_cachedBubbleThemePlana = false;
    bool m_cachedBubbleCloseUp = false;
    int m_cachedBubbleDpiBucket = 0;
    int m_cachedBubbleVpWBucket = 0;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_debugTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_debugSrv;
    uint32_t m_debugW = 0;
    uint32_t m_debugH = 0;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cbuffer;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendPremul;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rast;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;

    bool m_initialized = false;

    uint32_t m_texW = 0;
    uint32_t m_texH = 0;
    float m_drawLeftPx = 0.0f;
    float m_drawTopPx = 0.0f;
    float m_drawW = 0.0f;
    float m_drawH = 0.0f;

    std::vector<std::string> m_cachedLines;
    float m_cachedVpW = 0.0f;
    float m_cachedVpH = 0.0f;
    float m_cachedSize = 0.0f;
    float m_cachedPosX = 0.0f;
    float m_cachedPosY = 0.0f;
    std::array<float, 3> m_cachedColor = {0.0f, 0.0f, 0.0f};
    uint64_t m_rasterizeCount = 0;
};

} // namespace ba
