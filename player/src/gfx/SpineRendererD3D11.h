#pragma once

#include <d3d11.h>
#include <wrl/client.h>

#include <spine/SkeletonClipping.h>
#include <spine/Vector.h>

#include <cstdint>
#include <filesystem>
#include <vector>

namespace spine {
class Skeleton;
}

namespace ba {

class SpineCharacter;
struct SpineLayer;

struct SpineVertex {
    float x, y;
    float u, v;
    float r, g, b, a;
    float dr, dg, db, da;
};

struct SpineRenderStats {
    uint32_t drawCalls = 0;
    uint32_t triangleCount = 0;
    uint32_t softMaskPasses = 0;
};

class SpineRendererD3D11 {
public:
    bool init(ID3D11Device* device, const std::filesystem::path& shaderPath);
    void shutdown();

    void drawCharacter(ID3D11DeviceContext* ctx,
                       const SpineCharacter& character,
                       uint32_t canvasW,
                       uint32_t canvasH);

    void draw(ID3D11DeviceContext* ctx,
              spine::Skeleton& skeleton,
              const float viewProj[16],
              bool premultipliedAlpha);

    void drawFullscreenOverlay(ID3D11DeviceContext* ctx, const float rgba[4]);

    const SpineRenderStats& lastStats() const { return m_stats; }

private:
    bool createShaders(ID3D11Device* device, const std::filesystem::path& shaderPath);
    bool createStates(ID3D11Device* device);
    bool ensureBuffers(ID3D11Device* device, size_t vertexCount, size_t indexCount);
    bool ensureSoftMaskTargets(uint32_t canvasW, uint32_t canvasH);
    void releaseSoftMaskTargets();

    void bindSpinePipeline(ID3D11DeviceContext* ctx, const float viewProj[16]);
    void flushBatch(ID3D11DeviceContext* ctx,
                    ID3D11ShaderResourceView* srv,
                    int blendMode,
                    bool pma);

    void drawSlotRange(ID3D11DeviceContext* ctx,
                       spine::Skeleton& skeleton,
                       const float viewProj[16],
                       bool pma,
                       int startIdx,
                       int endIdx);

    void drawMaskedRange(ID3D11DeviceContext* ctx,
                         spine::Skeleton& skeleton,
                         const float viewProj[16],
                         bool pma,
                         int maskSlotIdx,
                         int startIdx,
                         int endIdx,
                         float softness,
                         uint32_t canvasW,
                         uint32_t canvasH);

    ID3D11Device* m_device = nullptr;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_smVs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_smPs;
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_fadeVs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_fadePs;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_inputLayout;

    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cbuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_smCbuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_fadeCbuffer;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_ib;

    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rasterState;
    Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthState;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendStates[2][4]; // [pma][Normal, Additive, Multiply, Screen]
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendSoftMaskComposite;
    Microsoft::WRL::ComPtr<ID3D11BlendState> m_blendFadeOverlay;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_maskTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_maskRtv;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_maskSrv;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_lightTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_lightRtv;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_lightSrv;
    uint32_t m_smWidth = 0;
    uint32_t m_smHeight = 0;
    uint32_t m_maskWidth = 0;
    uint32_t m_maskHeight = 0;

    size_t m_vbCapacity = 0;
    size_t m_ibCapacity = 0;

    std::vector<SpineVertex> m_vertices;
    std::vector<uint32_t> m_indices;
    spine::Vector<float> m_worldVertices;
    spine::SkeletonClipping m_clipper;
    SpineRenderStats m_stats;
};

} // namespace ba
