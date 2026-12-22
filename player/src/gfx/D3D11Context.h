#pragma once

#include <d3d11.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>

namespace ba {

enum class GpuPreference {
    MinimumPower,     // Prefers iGPU (e.g. Intel UHD), keeps dGPU at 0%
    HighPerformance   // Prefers dGPU (e.g. RTX 4050) for A/B benchmarking
};

struct AdapterInfo {
    std::string name;
    double dedicatedVideoMemoryMB = 0.0;
    double sharedSystemMemoryMB = 0.0;
};

class D3D11Context {
public:
    bool init(HWND hwnd, uint32_t width, uint32_t height, GpuPreference gpuPref = GpuPreference::MinimumPower);
    void shutdown();

    void resize(uint32_t width, uint32_t height);
    void beginFrame(const float clearColor[4]);
    void present(bool vsync);
    void trim();

    ID3D11Device* device() const { return m_device.Get(); }
    ID3D11DeviceContext* context() const { return m_context.Get(); }
    ID3D11RenderTargetView* backbufferRtv() const { return m_rtv.Get(); }
    uint32_t width() const { return m_width; }
    uint32_t height() const { return m_height; }
    const AdapterInfo& adapterInfo() const { return m_adapterInfo; }

private:
    void createRenderTarget();
    void releaseRenderTarget();

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_context;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;

    uint32_t m_width = 1280;
    uint32_t m_height = 720;
    AdapterInfo m_adapterInfo;
};

} // namespace ba
