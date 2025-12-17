// 修改成员变量声明，使用基础接口类型
#pragma once
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>
#include <wrl/client.h>
#include <d2d1.h>
#include <d2d1_1.h>
#include <dwrite.h>
#include <dxgi1_2.h>
#include <d3d11.h>
#include <dxgi.h>
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"d2d1.lib")
#pragma comment(lib,"dxgi.lib")
#pragma comment(lib,"dwrite.lib")

using Microsoft::WRL::ComPtr;

namespace OtterD2 {

    inline HRESULT Init();
    inline void    Deinit();

    class Context
    {
    public:
        Context();
        ~Context() { Cleanup(); }

        HRESULT Create(HWND hwnd, UINT width, UINT height);
        HRESULT Resize(UINT width, UINT height);
        HRESULT BeginDraw();
        HRESULT EndDraw();

        ID2D1DeviceContext* DC() { return m_dc.Get(); }
        ID2D1Factory1* Factory() { return m_factory.Get(); }
        ID2D1Bitmap1* BackBuf() { return m_backBuf.Get(); }

        HRESULT CreateSolidBrush(D2D1_COLOR_F color, ID2D1SolidColorBrush** out);

    private:
        void Cleanup();
        HRESULT CreateD3DDevice();

        ComPtr<ID2D1Factory1>       m_factory;
        ComPtr<ID2D1Device>         m_device;
        ComPtr<ID2D1DeviceContext>  m_dc;
        ComPtr<IDXGIDevice1>        m_dxgiDev;
        ComPtr<IDXGISwapChain>      m_swap;  // 改为基础接口类型
        ComPtr<ID2D1Bitmap1>        m_backBuf;
        ComPtr<ID3D11Device>        m_d3dDevice;
        ComPtr<ID3D11DeviceContext> m_d3dContext;
        HWND                        m_hwnd{};
    };

    // 实现
    inline HRESULT Init()
    {
        HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        return (FAILED(hr) && hr != RPC_E_CHANGED_MODE) ? hr : S_OK;
    }

    inline void Deinit() { CoUninitialize(); }

    inline Context::Context()
    {
        // 创建 D2D 工厂
        D2D1_FACTORY_OPTIONS options = {};
#if defined(_DEBUG)
        options.debugLevel = D2D1_DEBUG_LEVEL_INFORMATION;
#endif

        D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
            options,
            m_factory.GetAddressOf());
    }

    inline HRESULT Context::CreateD3DDevice()
    {
        UINT creationFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;

#if defined(_DEBUG)
        creationFlags |= D3D11_CREATE_DEVICE_DEBUG;
#endif

        D3D_FEATURE_LEVEL featureLevels[] = {
            D3D_FEATURE_LEVEL_11_1,
            D3D_FEATURE_LEVEL_11_0,
        };

        D3D_FEATURE_LEVEL selectedFeatureLevel;

        HRESULT hr = D3D11CreateDevice(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            creationFlags,
            featureLevels,
            ARRAYSIZE(featureLevels),
            D3D11_SDK_VERSION,
            &m_d3dDevice,
            &selectedFeatureLevel,
            &m_d3dContext
        );

        // 如果硬件设备创建失败，尝试参考设备
        if (FAILED(hr)) {
            hr = D3D11CreateDevice(
                nullptr,
                D3D_DRIVER_TYPE_REFERENCE,
                nullptr,
                creationFlags,
                featureLevels,
                ARRAYSIZE(featureLevels),
                D3D11_SDK_VERSION,
                &m_d3dDevice,
                &selectedFeatureLevel,
                &m_d3dContext
            );
        }

        if (SUCCEEDED(hr)) {
            hr = m_d3dDevice.As(&m_dxgiDev);
        }

        return hr;
    }

    inline void Context::Cleanup()
    {
        m_backBuf.Reset();
        m_swap.Reset();
        m_dc.Reset();
        m_device.Reset();
        m_dxgiDev.Reset();
        m_d3dContext.Reset();
        m_d3dDevice.Reset();
    }

    inline HRESULT Context::Create(HWND hwnd, UINT width, UINT height)
    {
        Cleanup();
        m_hwnd = hwnd;

        // 1. 创建 D3D 设备
        HRESULT hr = CreateD3DDevice();
        if (FAILED(hr)) {
            return hr;
        }

        // 2. 创建 D2D 设备
        hr = m_factory->CreateDevice(m_dxgiDev.Get(), m_device.GetAddressOf());
        if (FAILED(hr)) return hr;

        hr = m_device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE,
            m_dc.GetAddressOf());
        if (FAILED(hr)) return hr;

        // 3. 创建交换链
        ComPtr<IDXGIFactory> dxgiFactory;
        hr = CreateDXGIFactory(IID_PPV_ARGS(dxgiFactory.GetAddressOf()));
        if (FAILED(hr)) return hr;

        // 检查窗口是否为分层窗口
        LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
        bool isLayered = (exStyle & WS_EX_LAYERED) != 0;

        // 使用传统的交换链描述，兼容性更好
        DXGI_SWAP_CHAIN_DESC scd = {};
        scd.BufferCount = 2;
        scd.BufferDesc.Width = width;
        scd.BufferDesc.Height = height;
        scd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        scd.BufferDesc.RefreshRate.Numerator = 60;
        scd.BufferDesc.RefreshRate.Denominator = 1;
        scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.OutputWindow = hwnd;
        scd.SampleDesc.Count = 1;
        scd.SampleDesc.Quality = 0;
        scd.Windowed = TRUE;
        scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        // 对于透明窗口，我们需要设置这些标志
        if (isLayered) {
            scd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            scd.Flags = DXGI_SWAP_CHAIN_FLAG_GDI_COMPATIBLE; // 支持GDI兼容
        }

        hr = dxgiFactory->CreateSwapChain(
            m_d3dDevice.Get(),
            &scd,
            m_swap.GetAddressOf()
        );

        if (FAILED(hr)) {
            // 备用方案：尝试不同的交换链设置
            scd.SwapEffect = DXGI_SWAP_EFFECT_SEQUENTIAL;
            hr = dxgiFactory->CreateSwapChain(
                m_d3dDevice.Get(),
                &scd,
                m_swap.GetAddressOf()
            );
        }

        if (FAILED(hr)) return hr;

        // 4. 禁用 ALT+ENTER 全屏切换
        dxgiFactory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);

        return Resize(width, height);
    }

    inline HRESULT Context::Resize(UINT width, UINT height)
    {
        if (!m_swap) return E_FAIL;

        m_backBuf.Reset();
        m_dc->SetTarget(nullptr);

        HRESULT hr = m_swap->ResizeBuffers(0, width, height,
            DXGI_FORMAT_UNKNOWN, 0);
        if (FAILED(hr)) return hr;

        ComPtr<IDXGISurface> surface;
        hr = m_swap->GetBuffer(0, IID_PPV_ARGS(surface.GetAddressOf()));
        if (FAILED(hr)) return hr;

        D2D1_BITMAP_PROPERTIES1 bp = {};
        bp.pixelFormat.format = DXGI_FORMAT_B8G8R8A8_UNORM;
        bp.pixelFormat.alphaMode = D2D1_ALPHA_MODE_PREMULTIPLIED;
        bp.bitmapOptions = D2D1_BITMAP_OPTIONS_TARGET |
            D2D1_BITMAP_OPTIONS_CANNOT_DRAW;

        return m_dc->CreateBitmapFromDxgiSurface(surface.Get(),
            bp,
            m_backBuf.GetAddressOf());
    }

    inline HRESULT Context::BeginDraw()
    {
        if (!m_dc || !m_backBuf) return E_FAIL;
        m_dc->SetTarget(m_backBuf.Get());
        m_dc->BeginDraw();
        return S_OK;
    }

    inline HRESULT Context::EndDraw()
    {
        if (!m_dc) return E_FAIL;
        HRESULT hr = m_dc->EndDraw();
        if (SUCCEEDED(hr) && m_swap) {
            hr = m_swap->Present(1, 0);
        }
        return hr;
    }

    inline HRESULT Context::CreateSolidBrush(D2D1_COLOR_F color,
        ID2D1SolidColorBrush** out)
    {
        return m_dc ? m_dc->CreateSolidColorBrush(color, out) : E_FAIL;
    }

} // namespace OtterD2