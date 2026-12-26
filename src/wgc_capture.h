// SPDX-License-Identifier: GPL-3.0-only
// Windows Graphics Capture fallback, used only inside the SimHub engine.
// Uses the same D3D11 device; no CPU copy for live frames.
#pragma once
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.h>
#include <winrt/Windows.Graphics.DirectX.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <memory>
#include <d3d11_4.h>

namespace svr {
namespace wg=winrt::Windows::Graphics;
class WgcCapture {
public:
    using CaptureFrame=wg::Capture::Direct3D11CaptureFrame;
private:
    wg::DirectX::Direct3D11::IDirect3DDevice device_{nullptr};
    wg::Capture::GraphicsCaptureItem item_{nullptr};
    wg::Capture::Direct3D11CaptureFramePool pool_{nullptr};
    wg::Capture::GraphicsCaptureSession session_{nullptr};
    wg::SizeInt32 size_{};
public:
    WgcCapture()=default;
    WgcCapture(const WgcCapture&)=delete;
    WgcCapture& operator=(const WgcCapture&)=delete;
    ~WgcCapture(){try{if(session_)session_.Close();}catch(...){}try{if(pool_)pool_.Close();}catch(...){}}
    void initialize(HMONITOR monitor,ID3D11Device* d3d){
        if(!wg::Capture::GraphicsCaptureSession::IsSupported())winrt::throw_hresult(E_NOTIMPL);
        Microsoft::WRL::ComPtr<ID3D11Multithread> multithread;
        if(SUCCEEDED(d3d->QueryInterface(IID_PPV_ARGS(multithread.GetAddressOf()))))multithread->SetMultithreadProtected(TRUE);
        winrt::com_ptr<IDXGIDevice> dxgi;
        winrt::check_hresult(d3d->QueryInterface(IID_PPV_ARGS(dxgi.put())));
        winrt::com_ptr<::IInspectable> inspectable;
        winrt::check_hresult(CreateDirect3D11DeviceFromDXGIDevice(dxgi.get(),inspectable.put()));
        device_=inspectable.as<wg::DirectX::Direct3D11::IDirect3DDevice>();
        auto interop=winrt::get_activation_factory<wg::Capture::GraphicsCaptureItem,IGraphicsCaptureItemInterop>();
        winrt::check_hresult(interop->CreateForMonitor(monitor,winrt::guid_of<wg::Capture::GraphicsCaptureItem>(),winrt::put_abi(item_)));
        size_=item_.Size();
        if(size_.Width<=0||size_.Height<=0)winrt::throw_hresult(E_INVALIDARG);
        pool_=wg::Capture::Direct3D11CaptureFramePool::CreateFreeThreaded(device_,wg::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,2,size_);
        session_=pool_.CreateCaptureSession(item_);
        try { session_.IsCursorCaptureEnabled(false); } catch(...) {}
        // Keep the OS capture indicator and privacy behavior intact.
        session_.StartCapture();
    }
    CaptureFrame next(UINT timeout){
        const auto start=GetTickCount64();
        do {
            auto frame=pool_.TryGetNextFrame();
            if(frame){
                auto content=frame.ContentSize();
                if(content.Width<=0||content.Height<=0){frame.Close();return nullptr;}
                if(content.Width!=size_.Width||content.Height!=size_.Height){
                    frame.Close();size_=content;
                    pool_.Recreate(device_,wg::DirectX::DirectXPixelFormat::B8G8R8A8UIntNormalized,2,size_);
                }else return frame;
            }
            if(!timeout||GetTickCount64()-start>=timeout)break;
            Sleep(8);
        }while(true);
        return nullptr;
    }
    static Microsoft::WRL::ComPtr<ID3D11Texture2D> texture(const CaptureFrame& frame){
        auto access=frame.Surface().as<::Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
        Microsoft::WRL::ComPtr<ID3D11Texture2D> result;
        winrt::check_hresult(access->GetInterface(IID_PPV_ARGS(result.GetAddressOf())));
        return result;
    }
};
}
