#include "gfx/D3D11Context.h"

#include <cstdio>

namespace ba {

namespace {

std::string wideToUtf8(const wchar_t* wstr) {
    if (!wstr || !*wstr) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wstr, -1, out.data(), needed, nullptr, nullptr);
    return out;
}

} // namespace

bool D3D11Context::init(HWND hwnd, uint32_t width, uint32_t height, GpuPreference gpuPref) {
    m_width = width > 0 ? width : 1280;
    m_height = height > 0 ? height : 720;

    Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
    HRESULT hr = CreateDXGIFactory2(0, IID_PPV_ARGS(&factory));
    if (FAILED(hr)) {
        std::fprintf(stderr, "[D3D11] CreateDXGIFactory2 failed: 0x%08X\n", static_cast<unsigned>(hr));
        return false;
    }

    const DXGI_GPU_PREFERENCE dxgiPref = (gpuPref == GpuPreference::HighPerformance)
                                             ? DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE
                                             : DXGI_GPU_PREFERENCE_MINIMUM_POWER;

    Microsoft::WRL::ComPtr<IDXGIAdapter1> chosenAdapter;
    for (UINT i = 0;; ++i) {
        Microsoft::WRL::ComPtr<IDXGIAdapter1> candidate;
        if (factory->EnumAdapterByGpuPreference(i, dxgiPref, IID_PPV_ARGS(&candidate)) == DXGI_ERROR_NOT_FOUND) {
            break;
        }
        DXGI_ADAPTER_DESC1 desc{};
        candidate->GetDesc1(&desc);
        if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) {
            continue;
        }
        chosenAdapter = candidate;
        constexpr double kToMB = 1.0 / (1024.0 * 1024.0);
        m_adapterInfo.name = wideToUtf8(desc.Description);
        m_adapterInfo.dedicatedVideoMemoryMB = static_cast<double>(desc.DedicatedVideoMemory) * kToMB;
        m_adapterInfo.sharedSystemMemoryMB = static_cast<double>(desc.SharedSystemMemory) * kToMB;
        break;
    }

    UINT createFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
#if defined(_DEBUG)
    createFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

    const D3D_FEATURE_LEVEL featureLevels[] = {
        D3D_FEATURE_LEVEL_11_1,
        D3D_FEATURE_LEVEL_11_0,
    };
    D3D_FEATURE_LEVEL createdLevel = D3D_FEATURE_LEVEL_11_0;

    hr = D3D11CreateDevice(
        chosenAdapter.Get(),
        chosenAdapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        createFlags,
        featureLevels,
        static_cast<UINT>(std::size(featureLevels)),
        D3D11_SDK_VERSION,
        &m_device,
        &createdLevel,
        &m_context);

    // Retry without debug layer if Windows Graphics Tools SDK isn't installed
    if (FAILED(hr) && (createFlags & D3D11_CREATE_DEVICE_DEBUG)) {
        createFlags &= ~D3D11_CREATE_DEVICE_DEBUG;
        hr = D3D11CreateDevice(
            chosenAdapter.Get(),
            chosenAdapter ? D3D_DRIVER_TYPE_UNKNOWN : D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            createFlags,
            featureLevels,
            static_cast<UINT>(std::size(featureLevels)),
            D3D11_SDK_VERSION,
            &m_device,
            &createdLevel,
            &m_context);
    }

    if (FAILED(hr)) {
        std::fprintf(stderr, "[D3D11] D3D11CreateDevice failed: 0x%08X\n", static_cast<unsigned>(hr));
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 scDesc{};
    scDesc.Width = m_width;
    scDesc.Height = m_height;
    scDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scDesc.SampleDesc.Count = 1;
    scDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scDesc.BufferCount = 2;
    scDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scDesc.Scaling = DXGI_SCALING_STRETCH;

    hr = factory->CreateSwapChainForHwnd(m_device.Get(), hwnd, &scDesc, nullptr, nullptr, &m_swapChain);
    if (FAILED(hr)) {
        std::fprintf(stderr, "[D3D11] CreateSwapChainForHwnd failed: 0x%08X\n", static_cast<unsigned>(hr));
        return false;
    }

    factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    createRenderTarget();
    return m_rtv != nullptr;
}

void D3D11Context::shutdown() {
    releaseRenderTarget();
    m_swapChain.Reset();
    m_context.Reset();
    m_device.Reset();
}

void D3D11Context::resize(uint32_t width, uint32_t height) {
    if (!m_swapChain || width == 0 || height == 0) return;
    if (width == m_width && height == m_height) return;

    m_context->OMSetRenderTargets(0, nullptr, nullptr);
    m_context->Flush();
    releaseRenderTarget();

    HRESULT hr = m_swapChain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0);
    if (SUCCEEDED(hr)) {
        createRenderTarget();
        if (m_rtv) {
            m_width = width;
            m_height = height;
        }
    } else {
        std::fprintf(stderr, "[D3D11] ResizeBuffers(%ux%u) failed: hr=0x%08lX\n",
                     width, height, static_cast<unsigned long>(hr));
    }
}

void D3D11Context::beginFrame(const float clearColor[4]) {
    if (!m_rtv) return;

    ID3D11RenderTargetView* rtvs[] = {m_rtv.Get()};
    m_context->OMSetRenderTargets(1, rtvs, nullptr);

    D3D11_VIEWPORT vp{};
    vp.Width = static_cast<FLOAT>(m_width);
    vp.Height = static_cast<FLOAT>(m_height);
    vp.MinDepth = 0.0f;
    vp.MaxDepth = 1.0f;
    m_context->RSSetViewports(1, &vp);

    m_context->ClearRenderTargetView(m_rtv.Get(), clearColor);
}

void D3D11Context::present(bool vsync) {
    if (m_swapChain) {
        const HRESULT hr = m_swapChain->Present(vsync ? 1 : 0, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            std::fprintf(stderr, "[D3D11] Device lost in Present (hr=0x%08lX)\n", static_cast<unsigned long>(hr));
        }
    }
}

void D3D11Context::trim() {
    if (!m_device) return;
    Microsoft::WRL::ComPtr<IDXGIDevice3> dxgi3;
    if (SUCCEEDED(m_device.As(&dxgi3)) && dxgi3) {
        dxgi3->Trim();
    }
}

void D3D11Context::createRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> backBuffer;
    if (SUCCEEDED(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer)))) {
        m_device->CreateRenderTargetView(backBuffer.Get(), nullptr, &m_rtv);
    }
}

void D3D11Context::releaseRenderTarget() {
    m_rtv.Reset();
}

} // namespace ba
