#pragma once

#include "core/CharacterConfig.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>

namespace ba {

class PostProcessD3D11 {
public:
    bool init(ID3D11Device* device, uint32_t width, uint32_t height, const std::filesystem::path& shaderPath);
    void shutdown();

    void resize(uint32_t width, uint32_t height);

    bool isBypassed(const PostProcessParams& params, bool enableEffects) const;

    void beginScenePass(ID3D11DeviceContext* ctx, const float clearColor[4], const PostProcessParams& params);

    void playStartIntro(const PostProcessParams& params, float durationSec = 1.4f);
    void updateIntro(float dt, bool paused, const PostProcessParams& params);
    void stopIntro(const PostProcessParams& params);

    void resolveToBackbuffer(ID3D11DeviceContext* ctx,
                             ID3D11RenderTargetView* backbufferRtv,
                             const PostProcessParams& params,
                             bool enableEffects);

    bool isReady() const { return m_sceneRtv != nullptr && m_ps != nullptr; }
    bool isHdr() const { return m_format == DXGI_FORMAT_R16G16B16A16_FLOAT; }
    bool isMsaaActive() const { return m_msaaAllocated; }
    UINT msaaSampleCount() const { return m_msaaAllocated ? m_msaaSampleCount : 1u; }
    DXGI_FORMAT format() const { return m_format; }
    const char* bufferLabel() const { return isHdr() ? "HDR 16F" : "8-bit"; }

    bool isIntroActive() const { return m_introActive; }
    float currentExposure() const { return m_currentExposure; }
    float currentDofRadius() const { return m_currentDofRadius; }
    float currentColorFilterWeight() const { return m_currentColorFilterWeight; }

    ID3D11Texture2D* resolvedSceneTexture() const { return m_sceneTex.Get(); }

private:
    bool ensureTargets(uint32_t width, uint32_t height, bool wantHdr, bool wantMsaa);
    bool createShaders(const std::filesystem::path& shaderPath);

    ID3D11Device* m_device = nullptr;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    DXGI_FORMAT m_format = DXGI_FORMAT_UNKNOWN;
    UINT m_msaaSampleCount = 1u;
    bool m_msaaAllocated = false;
    bool m_renderedToMsaa = false;

    bool m_introActive = false;
    float m_introElapsed = 0.0f;
    float m_introDuration = 1.4f;
    float m_introPeakExposure = 0.0f;
    float m_introPeakBlur = 0.0f;
    float m_introEase = 0.0f;
    float m_currentExposure = 0.0f;
    float m_currentDofRadius = 0.0f;
    float m_currentColorFilterWeight = 1.0f;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_msaaTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_msaaRtv;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_sceneTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_sceneRtv;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_sceneSrv;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cbuffer;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterState;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendState;
};

} // namespace ba
