#pragma once
// Adapted from CialloKing/ba-click-fx-desktop (GPL-2.0).
// Renders authentic Blue Archive click/ring/shard/trail + Unity Bloom onto the
// existing D3D11 backbuffer with premultiplied-alpha composite (0 draws when idle).

#include "bafx/core/theme_color.hpp"
#include "bafx/core/unity_bloom.hpp"
#include "bafx/fx/simulation_runtime.hpp"
#include "bafx/fx_vertices.hpp"

#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace ba {

class ClickFxD3D11 {
public:
    ClickFxD3D11();
    ~ClickFxD3D11();

    bool init(ID3D11Device* device, uint32_t width, uint32_t height,
              const std::filesystem::path& shaderPath);
    void shutdown();
    void resize(uint32_t width, uint32_t height);

    void setEnabled(bool enabled);
    void setClickEnabled(bool enabled);
    void setTrailEnabled(bool enabled);
    void setEcoMode(bool eco);
    void setPaused(bool paused);

    bool isEnabled() const { return m_enabled; }
    bool isClickEnabled() const { return m_clickEnabled; }
    bool isTrailEnabled() const { return m_trailEnabled; }
    bool isEcoMode() const { return m_ecoMode; }

    void onPointerDown(float x, float y, uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void onPointerMove(float x, float y, uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void onPointerUp(uint32_t pointerId = 1, double eventTimeSec = -1.0);
    void clearPointers();
    void clear();
    void boom(float x, float y);

    void update(float dtSec);
    void draw(ID3D11DeviceContext* ctx, ID3D11RenderTargetView* backbufferRtv);

    bool hasVisibleEffects() const;
    float bloomResolutionScale() const { return m_ecoMode ? 0.25f : 0.50f; }
    float bloomDiffusion() const { return m_ecoMode ? 5.0f : 7.0f; }
    size_t bloomLevelCount() const { return m_bloomPlan.mipCount; }
    uint32_t msaaSampleCount() const { return m_msaaSampleCount; }
    size_t activeWaveCount() const { return m_runtime.instanceCount(); }
    size_t activeShardCount() const;
    size_t activeTrailPoints() const;
    uint32_t lastDrawCalls() const { return m_lastDrawCalls; }

private:
    struct RenderTarget {
        uint32_t width = 0;
        uint32_t height = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
        Microsoft::WRL::ComPtr<ID3D11RenderTargetView> rtv;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    };

    bool createShaders(const std::filesystem::path& shaderPath);
    bool createStates();
    bool loadPackedTextures();
    void updateBloomPlan();
    bool allocateTargets();
    void releaseTargets();
    bool createRt(RenderTarget& rt, uint32_t w, uint32_t h);
    void syncLayerVisibility();
    void unbindSrvs(ID3D11DeviceContext* ctx);
    void advanceEventClock(double eventTimeSec);

    bafx::fx::Viewport viewport() const { return {m_width, m_height}; }

    void queueVertices(const std::span<const bafx::fx::geometry::SpriteVertex> verts,
                       ID3D11ShaderResourceView* tex,
                       ID3D11SamplerState* sampler,
                       ID3D11PixelShader* ps,
                       ID3D11BlendState* blend);
    void flushMaterialBatch(ID3D11DeviceContext* ctx);
    void drawFullscreenPass(ID3D11DeviceContext* ctx,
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
                            const D3D11_RECT* scissorRect = nullptr);

    ID3D11Device* m_device = nullptr;
    uint32_t m_width = 0;
    uint32_t m_height = 0;
    bool m_enabled = true;
    bool m_clickEnabled = true;
    bool m_trailEnabled = true;
    bool m_ecoMode = false;
    bool m_paused = false;
    bool m_pointerHeld = false;
    uint32_t m_activePointerId = 0;

    // Quadratic Bezier midpoint spline state matching WebGL useBaClickFx.js
    bool m_hasSpline = false;
    float m_splineLastRawX = 0.0f;
    float m_splineLastRawY = 0.0f;
    float m_splineLastMidX = 0.0f;
    float m_splineLastMidY = 0.0f;
    double m_lastEventTimeSec = -1.0;

    bafx::fx::SimulationRuntime m_runtime;
    bafx::fx::FrameSnapshotWorkspace m_snapshotWorkspace;
    bafx::fx::geometry::TrailVertexWorkspace m_trailWorkspace;
    bafx::core::RelativeOklchTheme m_theme;
    bafx::core::UnityBloomPlan m_bloomPlan{};
    bafx::fx::SimulationTime m_simTime{0};
    uint32_t m_lastDrawCalls = 0;

    // Lazy RT pool & per-frame active bounding box for dynamic scissor composite
    bool m_targetsAllocated = false;
    float m_idleSeconds = 0.0f;
    bool m_hasBounds = false;
    float m_fxMinX = 0.0f;
    float m_fxMinY = 0.0f;
    float m_fxMaxX = 0.0f;
    float m_fxMaxY = 0.0f;

    std::vector<bafx::fx::geometry::SpriteVertex> m_batchVerts;
    ID3D11ShaderResourceView* m_batchTex = nullptr;
    ID3D11SamplerState* m_batchSampler = nullptr;
    ID3D11PixelShader* m_batchPs = nullptr;
    ID3D11BlendState* m_batchBlend = nullptr;
    ID3D11DeviceContext* m_activeCtx = nullptr;

    RenderTarget m_directRt;
    uint32_t m_msaaSampleCount = 1;
    std::vector<RenderTarget> m_bloomDown;
    std::vector<RenderTarget> m_bloomUp;

    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_texCircle;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_texRing;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_texTriangle;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_texTrail;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vsSprite;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vsFull;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psCross;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psDissolve;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psAdditive;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psTrail;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psPrefilter;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psDown;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psUp;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_psFinal;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;

    Microsoft::WRL::ComPtr<ID3D11Buffer> m_viewportCb;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_bloomCb;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb;
    size_t m_vbCapacity = 0;

    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_samplerClamp;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_samplerRepeat;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterState;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterScissor;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendCross;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendEmission;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendOverwrite;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendPremul;
};

} // namespace ba
