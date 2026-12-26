// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Samviljan
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <locale>
#include <cwchar>
#include <sstream>
#include <string>
#include <vector>
#include <utility>
#ifdef SVR_EMBEDDED
#include <atomic>
#include <mutex>
#include <deque>
#include "wgc_capture.h"
#endif
#include "geometry.h"
#include "image_settings.h"
#include "image_shader.h"
#include "iracing_reader.h"
#include "profile_paths.h"
#include "car_profile_match.h"
#include "simhub_bridge.h"
using Microsoft::WRL::ComPtr;
using svr::Point; using svr::Quad; using svr::Homography;

#ifdef SVR_EMBEDDED
static constexpr wchar_t MainClass[]=L"SVR_EmbeddedControl";
static constexpr wchar_t SelectClass[]=L"SVR_EmbeddedSelect";
static constexpr wchar_t ViewClass[]=L"SVR_EmbeddedOutput";
static constexpr wchar_t ImageClass[]=L"SVR_EmbeddedImage";
#else
static constexpr wchar_t MainClass[]=L"SVR_Control";
static constexpr wchar_t SelectClass[]=L"SVR_Select";
static constexpr wchar_t ViewClass[]=L"SVR_Output";
static constexpr wchar_t ImageClass[]=L"SVR_ImageSettings";
#endif
static HINSTANCE inst;
static HWND mainWindow=nullptr, selector=nullptr, imageWindow=nullptr;
#ifdef SVR_EMBEDDED
static HWND previewHost=nullptr;
static void embeddedPreviewState();
#endif
static bool redrawRequested=false;
static HFONT uiFont=nullptr;
static std::wstring lastError;
static std::wstring errorText(const wchar_t* what,HRESULT hr){
    wchar_t b[256]; swprintf_s(b,L"%ls (0x%08X)",what,(unsigned)hr); return b;
}
static bool fail(const wchar_t* what,HRESULT hr){lastError=errorText(what,hr);return false;}
static bool shaderFail(const wchar_t* what,HRESULT hr,ID3DBlob* detail){fail(what,hr);if(detail){const char* p=(const char*)detail->GetBufferPointer();size_t len=detail->GetBufferSize();lastError+=L"\n";for(size_t i=0;i<len&&p[i];++i)lastError+=(wchar_t)(unsigned char)p[i];}return false;}
static void alert(const std::wstring& e){
#ifdef SVR_EMBEDDED
    lastError=e;
    extern void embeddedAlert(const std::wstring&);
    embeddedAlert(e);
#else
    MessageBoxW(mainWindow,e.c_str(),L"SimRig Video Router",MB_OK|MB_ICONWARNING);
#endif
}
struct Monitor {HMONITOR handle{}; RECT rect{}; std::wstring name;};
static std::vector<Monitor> monitors;
static BOOL CALLBACK enumMon(HMONITOR h,HDC,LPRECT,LPARAM){MONITORINFOEXW mi{}; mi.cbSize=sizeof(mi); if(GetMonitorInfoW(h,reinterpret_cast<MONITORINFO*>(&mi)))monitors.push_back({h,mi.rcMonitor,mi.szDevice}); return TRUE;}
static int monWidth(const Monitor& m){return m.rect.right-m.rect.left;}
static int monHeight(const Monitor& m){return m.rect.bottom-m.rect.top;}
static std::wstring monName(const Monitor& m){return m.name+L"  ("+std::to_wstring(monWidth(m))+L" x "+std::to_wstring(monHeight(m))+L", "+std::to_wstring(m.rect.left)+L", "+std::to_wstring(m.rect.top)+L")";}
static int findMon(const std::wstring& name){for(size_t i=0;i<monitors.size();++i)if(monitors[i].name==name)return (int)i;return -1;}
static void refreshMonitorList(){monitors.clear();EnumDisplayMonitors(nullptr,nullptr,enumMon,0);}

struct Snapshot {unsigned w=0,h=0; std::vector<std::uint32_t> bgra;};
struct Output {
    Quad q=svr::defaultQuad(); svr::ImageSettings image{}; int display=-1; bool mirror=false; HWND hwnd=nullptr;
    ComPtr<IDXGISwapChain1> swap; ComPtr<ID3D11RenderTargetView> rtv;
    unsigned w=0,h=0; unsigned long long presented=0,dropped=0;
};
static std::array<Output,2> outputs;
static int sourceIndex=-1, targetFps=60;
static bool running=false, stopHotkey=false;

// A single D3D device/desktop duplication stream. Both projective crops share one texture.
class Capture {
public:
    ComPtr<IDXGIFactory2> factory; ComPtr<IDXGIAdapter1> adapter; ComPtr<IDXGIOutput1> output;
    ComPtr<IDXGIOutputDuplication> dup;
    ComPtr<ID3D11Device> device; ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11Texture2D> texture; ComPtr<ID3D11ShaderResourceView> srv;
    ComPtr<ID3D11VertexShader> vs; ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11SamplerState> sampler; ComPtr<ID3D11Buffer> cb;
    DXGI_MODE_ROTATION rotation=DXGI_MODE_ROTATION_IDENTITY;
#ifdef SVR_EMBEDDED
    DXGI_MODE_ROTATION dxgiRotation=DXGI_MODE_ROTATION_IDENTITY;
    HMONITOR captureMonitor=nullptr;
    std::unique_ptr<svr::WgcCapture> wgc;
    bool preferWgc=false;
    const wchar_t* backendName()const{return wgc?L"Windows Graphics Capture":L"DXGI";}
    bool makeWgc(){
        dup.Reset();wgc.reset();hasFrame=false;texture.Reset();srv.Reset();
        try{
            auto next=std::make_unique<svr::WgcCapture>();
            next->initialize(captureMonitor,device.Get());
            wgc=std::move(next);rotation=DXGI_MODE_ROTATION_IDENTITY;preferWgc=true;return true;
        }catch(const winrt::hresult_error& e){return fail(L"Windows Graphics Capture unavailable",e.code());}
        catch(...){lastError=L"Windows Graphics Capture initialization failed.";return false;}
    }
#else
    const wchar_t* backendName()const{return L"DXGI";}
#endif
    unsigned width=0,height=0;
    bool hasFrame=false;
    struct Constants {float r0[4],r1[4],r2[4],flags[4],image0[4],image1[4],image2[4];};
    bool init(const Monitor& m){
        *this=Capture{};
        HRESULT hr=CreateDXGIFactory1(IID_PPV_ARGS(factory.GetAddressOf()));
        if(FAILED(hr))return fail(L"Could not create DXGI factory",hr);
        for(UINT ai=0;;ai++){
            ComPtr<IDXGIAdapter1> a; if(factory->EnumAdapters1(ai,a.GetAddressOf())!=S_OK)break;
            for(UINT oi=0;;oi++){
                ComPtr<IDXGIOutput> o; if(a->EnumOutputs(oi,o.GetAddressOf())!=S_OK)break;
                DXGI_OUTPUT_DESC d{}; if(FAILED(o->GetDesc(&d))||d.Monitor!=m.handle||!d.AttachedToDesktop)continue;
                adapter=a; hr=o.As(&output); if(FAILED(hr))return fail(L"Output does not support DXGI duplication",hr); rotation=d.Rotation; break;
            } if(output)break;
        }
        if(!output){lastError=L"The selected monitor is not a DXGI capture output. Select the RTX 4090 Surround display.";return false;}
        if(rotation==DXGI_MODE_ROTATION_ROTATE90||rotation==DXGI_MODE_ROTATION_ROTATE270){lastError=L"Portrait-rotated source is not supported in v1.0. Use the landscape Surround display. Destination monitors may be portrait.";return false;}
        D3D_FEATURE_LEVEL feature{};
        hr=D3D11CreateDevice(adapter.Get(),D3D_DRIVER_TYPE_UNKNOWN,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,device.GetAddressOf(),&feature,context.GetAddressOf());
        if(FAILED(hr))return fail(L"Could not create D3D11 device",hr);
        if(feature<D3D_FEATURE_LEVEL_11_0){lastError=L"Direct3D 11 hardware feature level is required.";return false;}
#ifdef SVR_EMBEDDED
        dxgiRotation=rotation;captureMonitor=m.handle;
#endif
        if(!makeDup())return false;
        return makePipeline();
    }
    bool makeDup(){
#ifdef SVR_EMBEDDED
        wgc.reset();rotation=dxgiRotation;
        if(preferWgc&&makeWgc())return true;
#endif
        dup.Reset(); HRESULT hr=output->DuplicateOutput(device.Get(),dup.GetAddressOf());
        if(FAILED(hr)){
            fail(L"Desktop duplication unavailable. Try borderless mode or close other capture tools",hr);
#ifdef SVR_EMBEDDED
            // DXGI permits only one duplication of a given output per process.
            // SimHub's own capture-based effects may already own it.
            if(hr!=E_ACCESSDENIED&&hr!=DXGI_ERROR_SESSION_DISCONNECTED){
                const auto dxgiError=lastError;
                if(makeWgc())return true;
                lastError=dxgiError+L"; "+lastError;
            }
#endif
            return false;
        }
        return true;
    }
    bool makePipeline(){
        const char* shader=svr::ImageShader;
        ComPtr<ID3DBlob> v,p,err;
        HRESULT hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"VS","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,v.GetAddressOf(),err.GetAddressOf());
        if(FAILED(hr))return shaderFail(L"Vertex shader compilation failed",hr,err.Get());
        err.Reset(); hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"PS","ps_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,p.GetAddressOf(),err.GetAddressOf());
        if(FAILED(hr))return shaderFail(L"Pixel shader compilation failed",hr,err.Get());
        hr=device->CreateVertexShader(v->GetBufferPointer(),v->GetBufferSize(),nullptr,vs.GetAddressOf()); if(FAILED(hr))return fail(L"CreateVertexShader",hr);
        hr=device->CreatePixelShader(p->GetBufferPointer(),p->GetBufferSize(),nullptr,ps.GetAddressOf()); if(FAILED(hr))return fail(L"CreatePixelShader",hr);
        D3D11_SAMPLER_DESC sd{}; sd.Filter=D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT;sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP; sd.ComparisonFunc=D3D11_COMPARISON_NEVER;sd.MaxLOD=D3D11_FLOAT32_MAX;
        hr=device->CreateSamplerState(&sd,sampler.GetAddressOf());if(FAILED(hr))return fail(L"CreateSamplerState",hr);
        D3D11_BUFFER_DESC bd{}; bd.ByteWidth=sizeof(Constants);bd.Usage=D3D11_USAGE_DEFAULT;bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
        hr=device->CreateBuffer(&bd,nullptr,cb.GetAddressOf());if(FAILED(hr))return fail(L"CreateBuffer",hr);
        return true;
    }
    enum class Frame{New,Unchanged,Lost,Error};
    Frame copyFrame(ID3D11Texture2D* src){
        D3D11_TEXTURE2D_DESC desc{}; src->GetDesc(&desc);
        if(!texture||width!=desc.Width||height!=desc.Height){
            texture.Reset();srv.Reset();hasFrame=false;width=desc.Width;height=desc.Height;
            D3D11_TEXTURE2D_DESC td=desc;td.BindFlags=D3D11_BIND_SHADER_RESOURCE;td.MiscFlags=0;td.CPUAccessFlags=0;td.Usage=D3D11_USAGE_DEFAULT;
            HRESULT hr=device->CreateTexture2D(&td,nullptr,texture.GetAddressOf());if(FAILED(hr)){fail(L"Capture texture allocation failed",hr);return Frame::Error;}
            hr=device->CreateShaderResourceView(texture.Get(),nullptr,srv.GetAddressOf());if(FAILED(hr)){fail(L"Capture texture view creation failed",hr);return Frame::Error;}
        }
        ID3D11ShaderResourceView* empty=nullptr;context->PSSetShaderResources(0,1,&empty);
        context->CopyResource(texture.Get(),src);hasFrame=true;return Frame::New;
    }

    Frame acquire(UINT timeout=0){
#ifdef SVR_EMBEDDED
        if(wgc){
            try{
                auto frame=wgc->next(timeout);if(!frame)return Frame::Unchanged;
                auto src=svr::WgcCapture::texture(frame);
                auto result=copyFrame(src.Get());frame.Close();return result;
            }catch(const winrt::hresult_error& e){fail(L"Windows Graphics Capture frame failed",e.code());wgc.reset();hasFrame=false;return Frame::Lost;}
            catch(...){lastError=L"Windows Graphics Capture frame failed.";wgc.reset();hasFrame=false;return Frame::Lost;}
        }
#endif
        if(!dup)return Frame::Lost;
        DXGI_OUTDUPL_FRAME_INFO fi{};ComPtr<IDXGIResource> res;
        HRESULT hr=dup->AcquireNextFrame(timeout,&fi,res.GetAddressOf());
        if(hr==DXGI_ERROR_WAIT_TIMEOUT)return Frame::Unchanged;
        if(hr==DXGI_ERROR_ACCESS_LOST){dup.Reset();hasFrame=false;return Frame::Lost;}
        if(FAILED(hr)){fail(L"AcquireNextFrame failed",hr);return Frame::Error;}
        // Release the duplication frame on every exit after acquiring it.
        struct FrameGuard {IDXGIOutputDuplication* d;~FrameGuard(){d->ReleaseFrame();}} guard{dup.Get()};
        ComPtr<ID3D11Texture2D> src; hr=res.As(&src);if(FAILED(hr)){fail(L"Capture surface unavailable",hr);return Frame::Error;}
        return copyFrame(src.Get());
    }
    bool snapshot(Snapshot& s){
        if(!hasFrame){
            auto f=acquire(1500);
#ifdef SVR_EMBEDDED
            if(!hasFrame&&!wgc&&f!=Frame::Error&&makeWgc())f=acquire(1800);
#endif
            if(f==Frame::Error||!hasFrame){if(f!=Frame::Error)lastError=L"No capture frame received. Switch the simulator to borderless/windowed mode, check the source display and retry.";return false;}
        }
        D3D11_TEXTURE2D_DESC td{};texture->GetDesc(&td);td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.MiscFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
        ComPtr<ID3D11Texture2D> staging; HRESULT hr=device->CreateTexture2D(&td,nullptr,staging.GetAddressOf());if(FAILED(hr))return fail(L"Preview allocation failed",hr);
        context->CopyResource(staging.Get(),texture.Get());D3D11_MAPPED_SUBRESOURCE map{}; hr=context->Map(staging.Get(),0,D3D11_MAP_READ,0,&map);if(FAILED(hr))return fail(L"Preview readback failed",hr);
        s.w=width;s.h=height;s.bgra.resize(size_t(width)*height);
        for(unsigned y=0;y<height;y++)memcpy(s.bgra.data()+size_t(y)*width,(char*)map.pData+size_t(y)*map.RowPitch,size_t(width)*4);
        context->Unmap(staging.Get(),0);
        if(rotation==DXGI_MODE_ROTATION_ROTATE180)std::reverse(s.bgra.begin(),s.bgra.end());
        return true;
    }
    bool createOutput(Output& o,const Monitor& m){
        o.w=monWidth(m);o.h=monHeight(m);o.presented=o.dropped=0;
        o.hwnd=CreateWindowExW((stopHotkey?WS_EX_TOPMOST:0)|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,ViewClass,L"SimRig video output",WS_POPUP,m.rect.left,m.rect.top,o.w,o.h,nullptr,nullptr,inst,nullptr);
        if(!o.hwnd){lastError=L"Output window could not be created.";return false;}
        DXGI_SWAP_CHAIN_DESC1 sd{};sd.Width=o.w;sd.Height=o.h;sd.Format=DXGI_FORMAT_B8G8R8A8_UNORM;sd.SampleDesc.Count=1;sd.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;sd.BufferCount=2;sd.Scaling=DXGI_SCALING_STRETCH;sd.SwapEffect=DXGI_SWAP_EFFECT_FLIP_DISCARD;sd.AlphaMode=DXGI_ALPHA_MODE_IGNORE;
        HRESULT hr=factory->CreateSwapChainForHwnd(device.Get(),o.hwnd,&sd,nullptr,nullptr,o.swap.GetAddressOf());if(FAILED(hr))return fail(L"Output swapchain creation failed",hr);
        factory->MakeWindowAssociation(o.hwnd,DXGI_MWA_NO_ALT_ENTER|DXGI_MWA_NO_WINDOW_CHANGES);
        ComPtr<ID3D11Texture2D> back;hr=o.swap->GetBuffer(0,IID_PPV_ARGS(back.GetAddressOf()));if(FAILED(hr))return fail(L"Output buffer unavailable",hr);
        hr=device->CreateRenderTargetView(back.Get(),nullptr,o.rtv.GetAddressOf());if(FAILED(hr))return fail(L"Output render target creation failed",hr);
        float black[4]={0,0,0,1};context->ClearRenderTargetView(o.rtv.Get(),black);o.swap->Present(0,0);
        ShowWindow(o.hwnd,SW_SHOWNOACTIVATE);return true;
    }
    bool render(Output& o){
        if(!o.hwnd||!hasFrame||!srv)return true;
        Homography H{};if(!svr::makeHomography(o.q,H))return true;
        Constants k{};for(int i=0;i<3;i++){k.r0[i]=(float)H.m[i];k.r1[i]=(float)H.m[3+i];k.r2[i]=(float)H.m[6+i];}k.flags[0]=o.mirror?1.f:0.f;k.flags[1]=rotation==DXGI_MODE_ROTATION_ROTATE180?1.f:0.f;
        k.image0[0]=(float)width;k.image0[1]=(float)height;k.image0[2]=(float)(int)o.image.filter;k.image0[3]=o.image.sharpness/100.f;
        k.image1[0]=o.image.brightness/100.f;k.image1[1]=o.image.contrast/100.f;k.image1[2]=o.image.gamma/100.f;
        auto aspect=svr::aspectFactors(o.image.aspect,svr::estimateAspect(o.q,width,height),(double)o.w/o.h);k.image2[0]=(float)aspect.x;k.image2[1]=(float)aspect.y;
        context->UpdateSubresource(cb.Get(),0,nullptr,&k,0,0);
        D3D11_VIEWPORT vp{};vp.Width=(float)o.w;vp.Height=(float)o.h;vp.MaxDepth=1;context->RSSetViewports(1,&vp);
        ID3D11RenderTargetView* target=o.rtv.Get();context->OMSetRenderTargets(1,&target,nullptr);
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(vs.Get(),nullptr,0);context->PSSetShader(ps.Get(),nullptr,0);
        ID3D11ShaderResourceView* resource=srv.Get();context->PSSetShaderResources(0,1,&resource);ID3D11SamplerState* sm=sampler.Get();context->PSSetSamplers(0,1,&sm);ID3D11Buffer* bf=cb.Get();context->PSSetConstantBuffers(0,1,&bf);
        context->Draw(3,0);context->OMSetRenderTargets(0,nullptr,nullptr);
        HRESULT hr=o.swap->Present(0,DXGI_PRESENT_DO_NOT_WAIT);
        if(hr==DXGI_ERROR_WAS_STILL_DRAWING||hr==DXGI_STATUS_OCCLUDED){o.dropped++;return true;}
        if(FAILED(hr))return fail(L"Output Present failed",hr);o.presented++;return true;
    }
};
static Capture capture;

static HWND sourceCombo,fpsCombo,statusLabel,startBtn,selectBtn[2],targetCombo[2],flipBox[2],sceneLabel[2];
static HWND refreshBtn,saveBtn,openBtn,autoCheck,carLabel,carStatus,bindCarBtn,folderEdit,folderBtn,bridgeCheck;
static HWND imageBtn[2];
static bool autoBusy=false;
static bool autoCar=true;
static svr::IracingReader carReader;
struct VehicleContext{
    std::optional<svr::CarInfo> iracing;
    std::optional<svr::bridge::Vehicle> simhub;
    std::string key()const{return iracing?"iracing:"+std::to_string(iracing->id):"simhub:"+svr::bridge::identity(*simhub);}
};
static std::optional<VehicleContext> currentCar;
static svr::bridge::Selection autoSelection;
static svr::bridge::LiveData simhubData;
static bool bridgeEnabled=false,bridgeLaunch=false;
static void status(const std::wstring& s){if(statusLabel)SetWindowTextW(statusLabel,s.c_str());}
static int comboIndex(HWND w){return (int)SendMessageW(w,CB_GETCURSEL,0,0);}
static void comboSet(HWND w,int i){SendMessageW(w,CB_SETCURSEL,i,0);}
static HWND ctl(const wchar_t* klass,const wchar_t* title,DWORD style,int x,int y,int w,int h,int id=0,HWND parent=nullptr){
    auto t=CreateWindowExW(0,klass,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent?parent:mainWindow,(HMENU)(INT_PTR)id,inst,nullptr);
    SendMessageW(t,WM_SETFONT,(WPARAM)uiFont,TRUE);return t;
}
static void syncSettings(){
    sourceIndex=comboIndex(sourceCombo);
    int f=comboIndex(fpsCombo);targetFps=f==0?30:f==2?120:60;
    for(int i=0;i<2;i++){outputs[i].display=comboIndex(targetCombo[i])-1;outputs[i].mirror=SendMessageW(flipBox[i],BM_GETCHECK,0,0)==BST_CHECKED;}
}
static void describeRegions(){for(int i=0;i<2;i++){
    auto& q=outputs[i].q; double minx=1,miny=1,maxx=0,maxy=0;for(auto p:q){minx=std::min(minx,p.x);miny=std::min(miny,p.y);maxx=std::max(maxx,p.x);maxy=std::max(maxy,p.y);}
    std::wstring s=L"4 points  |  "+std::to_wstring((int)std::round((maxx-minx)*100))+L"% width x "+std::to_wstring((int)std::round((maxy-miny)*100))+L"% height";SetWindowTextW(sceneLabel[i],s.c_str());}}
static void fillCombos(){
    SendMessageW(sourceCombo,CB_RESETCONTENT,0,0);
    for(auto h:targetCombo){SendMessageW(h,CB_RESETCONTENT,0,0);SendMessageW(h,CB_ADDSTRING,0,(LPARAM)L"Disabled");}
    for(const auto&m:monitors){auto name=monName(m);SendMessageW(sourceCombo,CB_ADDSTRING,0,(LPARAM)name.c_str());for(auto h:targetCombo)SendMessageW(h,CB_ADDSTRING,0,(LPARAM)name.c_str());}
    comboSet(sourceCombo,sourceIndex);for(int i=0;i<2;i++)comboSet(targetCombo[i],outputs[i].display+1);
    comboSet(fpsCombo,targetFps==30?0:targetFps==120?2:1);for(int i=0;i<2;i++)SendMessageW(flipBox[i],BM_SETCHECK,outputs[i].mirror?BST_CHECKED:BST_UNCHECKED,0);describeRegions();
}
static void closeOutput(Output& o){o.rtv.Reset();o.swap.Reset();if(o.hwnd){DestroyWindow(o.hwnd);o.hwnd=nullptr;}}
static void updateControls(){for(HWND h:{sourceCombo,fpsCombo,refreshBtn,openBtn,saveBtn,folderBtn})EnableWindow(h,!running);if(bindCarBtn)EnableWindow(bindCarBtn,!running&&currentCar.has_value());for(int i=0;i<2;i++){EnableWindow(targetCombo[i],!running);EnableWindow(selectBtn[i],!running);EnableWindow(flipBox[i],!running);}SetWindowTextW(startBtn,running?L"Stop outputs":L"Start outputs");}
static void stopOutputs(){running=false;if(capture.context){capture.context->ClearState();capture.context->Flush();}for(auto& o:outputs)closeOutput(o);capture=Capture{};updateControls();status(L"Stopped. Your game display settings are unchanged.");}
static bool validateRouting(){
    if(sourceIndex<0||sourceIndex>=(int)monitors.size()){lastError=L"Choose the source display.";return false;}
    if(outputs[0].display<0&&outputs[1].display<0){lastError=L"Choose at least one destination display.";return false;}
    if(outputs[0].display>=0&&outputs[0].display==outputs[1].display){lastError=L"The two outputs must use different displays.";return false;}
    for(auto&o:outputs){if(o.display==sourceIndex){lastError=L"Destination cannot be the capture source (would cause feedback).";return false;}if(o.display>=(int)monitors.size()){lastError=L"Destination display not found. Refresh displays.";return false;}Homography h;if(o.display>=0&&!svr::makeHomography(o.q,h)){lastError=L"An output has invalid corner points.";return false;}}
    return true;
}
static void startOutputs(bool interactive=true){syncSettings();auto report=[&](const std::wstring& e){status(e);if(interactive)alert(e);};if(!validateRouting()){report(lastError);return;}
    if(!capture.init(monitors[sourceIndex])){report(lastError);capture=Capture{};return;}
    for(auto& o:outputs)if(o.display>=0&&!capture.createOutput(o,monitors[o.display])){auto e=lastError;stopOutputs();report(e);return;}
    running=true;updateControls();status(std::wstring(L"Running | ")+capture.backendName()+L" | "+(stopHotkey?L"Ctrl+Alt+F10 stops all outputs.":L"Hotkey unavailable; use Stop outputs."));
}
static ULONGLONG retryAt=0,lastStats=0,firstFrameAt=0;
static bool captureWasLost=false;
static unsigned long long frames=0;
static void tick(){
    auto f=capture.acquire();
#ifdef SVR_EMBEDDED
    // A fullscreen transition can yield no initial DXGI frame even if the
    // duplication opened successfully. Retry once with the alternative.
    if(!capture.hasFrame&&!capture.wgc&&!capture.preferWgc&&f==Capture::Frame::Unchanged&&firstFrameAt&&GetTickCount64()-firstFrameAt>=3000){
        if(capture.makeWgc()){firstFrameAt=GetTickCount64();status(L"Switching to Windows Graphics Capture...");}
        else {auto e=lastError;stopOutputs();status(e);return;}
    }
    if(!capture.hasFrame&&capture.wgc&&f==Capture::Frame::Unchanged&&firstFrameAt&&GetTickCount64()-firstFrameAt>=4000){
        stopOutputs();status(L"No capture frame received. Switch the simulator to borderless/windowed mode and retry.");return;
    }
#endif
    if(f==Capture::Frame::Lost){
        if(!captureWasLost){captureWasLost=true;float black[4]={0,0,0,1};for(auto&o:outputs)if(o.rtv&&o.swap){capture.context->ClearRenderTargetView(o.rtv.Get(),black);o.swap->Present(0,0);}}
        ULONGLONG now=GetTickCount64();if(now>=retryAt){retryAt=now+1000;status(L"Capture temporarily lost; reconnecting. If needed, stop and refresh displays.");capture.makeDup();}return;
    }
    if(f==Capture::Frame::Error){auto e=lastError;stopOutputs();status(e);return;}
    if(f==Capture::Frame::New){captureWasLost=false;firstFrameAt=0;frames++;}
    if(capture.hasFrame&&(f==Capture::Frame::New||redrawRequested)){redrawRequested=false;for(auto&o:outputs)if(!capture.render(o)){auto e=lastError;stopOutputs();status(e);return;}}
    auto now=GetTickCount64();if(now-lastStats>=1000){std::wstring s=std::wstring(L"Running | ")+capture.backendName()+L" | source "+std::to_wstring(capture.width)+L" x "+std::to_wstring(capture.height)+L" | captured "+std::to_wstring(frames)+L" frames/s (approx.)";for(int i=0;i<2;i++)if(outputs[i].display>=0)s+=L" | out "+std::to_wstring(i+1)+L": "+std::to_wstring(outputs[i].dropped)+L" skipped";status(s);frames=0;lastStats=now;}
}

// Selection editor: frozen GPU preview, zoom about cursor, middle-button pan, four draggable points.
struct Selection{Snapshot img;Quad q{};int count=4,index=-1,active=0;double zoom=1,panX=0,panY=0;bool dragging=false,panning=false;POINT mouse{};};
static Selection sel;
static RECT imageViewport(HWND w){RECT r{};GetClientRect(w,&r);r.left=12;r.top=42;r.right-=12;r.bottom-=68;return r;}
struct Placement {double x,y,w,h;};
static Placement placement(HWND w){auto r=imageViewport(w);if(!sel.img.w||!sel.img.h)return {0,0,1,1};double fit=std::min(double(r.right-r.left)/sel.img.w,double(r.bottom-r.top)/sel.img.h);fit=std::max(.0001,fit);double ww=sel.img.w*fit*sel.zoom,hh=sel.img.h*fit*sel.zoom;return {(r.left+r.right-ww)/2+sel.panX,(r.top+r.bottom-hh)/2+sel.panY,ww,hh};}
static POINT toView(Placement p,Point q){return {(LONG)std::lround(p.x+q.x*p.w),(LONG)std::lround(p.y+q.y*p.h)};}
static Point toImage(Placement p,int x,int y){return {std::clamp((x-p.x)/p.w,0.,1.),std::clamp((y-p.y)/p.h,0.,1.)};}
static bool inImage(HWND w,int x,int y){auto r=imageViewport(w);if(x<r.left||x>=r.right||y<r.top||y>=r.bottom)return false;auto p=placement(w);return x>=p.x&&x<=p.x+p.w&&y>=p.y&&y<=p.y+p.h;}
static void selRefresh(){if(!selector)return;Homography h;bool ok=sel.count==4&&svr::makeHomography(sel.q,h);EnableWindow(GetDlgItem(selector,205),ok);InvalidateRect(selector,nullptr,FALSE);}
static void doSelectSave(){Homography h;if(sel.count!=4||!svr::makeHomography(sel.q,h)){MessageBeep(MB_ICONWARNING);return;}outputs[sel.index].q=sel.q;DestroyWindow(selector);describeRegions();status(L"Four points saved. Use Start outputs to test the crop.");}
static LRESULT CALLBACK SelectProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:
        ctl(L"BUTTON",L"Clear points",BS_PUSHBUTTON,12,0,110,30,201,w);ctl(L"BUTTON",L"Fit preview",BS_PUSHBUTTON,132,0,110,30,202,w);ctl(L"BUTTON",L"Cancel",BS_PUSHBUTTON,0,0,100,30,204,w);ctl(L"BUTTON",L"Save points",BS_DEFPUSHBUTTON,0,0,120,30,205,w);return 0;
    case WM_SIZE:{RECT r;GetClientRect(w,&r);int y=r.bottom-45;MoveWindow(GetDlgItem(w,201),12,y,110,30,TRUE);MoveWindow(GetDlgItem(w,202),132,y,110,30,TRUE);MoveWindow(GetDlgItem(w,204),r.right-246,y,108,30,TRUE);MoveWindow(GetDlgItem(w,205),r.right-130,y,118,30,TRUE);sel.panX=sel.panY=0;InvalidateRect(w,nullptr,FALSE);return 0;}
    case WM_GETMINMAXINFO:{auto p=(MINMAXINFO*)lp;p->ptMinTrackSize={660,310};return 0;}
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);FillRect(dc,&r,(HBRUSH)(COLOR_WINDOW+1));SelectObject(dc,uiFont);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(23,39,52));RECT head={12,7,r.right-12,40};
        std::wstring hint=sel.count<4?L"Click corners in order: top-left, top-right, bottom-right, bottom-left.":L"Drag corners. Wheel: zoom | Middle mouse: pan | 1-4: select point | Arrows: 1 pixel (Shift: 10).";
        DrawTextW(dc,hint.c_str(),-1,&head,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS);auto area=imageViewport(w);HBRUSH bg=CreateSolidBrush(RGB(20,25,32));FillRect(dc,&area,bg);DeleteObject(bg);int old=SaveDC(dc);IntersectClipRect(dc,area.left,area.top,area.right,area.bottom);auto p=placement(w);
        if(!sel.img.bgra.empty()){BITMAPINFO bmi{};bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bmi.bmiHeader.biWidth=sel.img.w;bmi.bmiHeader.biHeight=-(LONG)sel.img.h;bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);StretchDIBits(dc,(int)p.x,(int)p.y,std::max(1,(int)p.w),std::max(1,(int)p.h),0,0,sel.img.w,sel.img.h,sel.img.bgra.data(),&bmi,DIB_RGB_COLORS,SRCCOPY);}
        Homography hh; bool ok=sel.count==4&&svr::makeHomography(sel.q,hh);HPEN pen=CreatePen(PS_SOLID,2,ok?RGB(95,235,135):RGB(255,176,50));auto origPen=SelectObject(dc,pen);auto origBrush=SelectObject(dc,GetStockObject(HOLLOW_BRUSH));
        if(sel.count>0){POINT a=toView(p,sel.q[0]);MoveToEx(dc,a.x,a.y,nullptr);for(int i=1;i<sel.count;i++){a=toView(p,sel.q[i]);LineTo(dc,a.x,a.y);}if(sel.count==4){a=toView(p,sel.q[0]);LineTo(dc,a.x,a.y);}}
        const wchar_t* labels[]={L"1 TL",L"2 TR",L"3 BR",L"4 BL"};for(int i=0;i<sel.count;i++){auto a=toView(p,sel.q[i]);HBRUSH b=CreateSolidBrush(i==sel.active?RGB(255,210,65):RGB(235,245,245));auto prev=SelectObject(dc,b);Ellipse(dc,a.x-6,a.y-6,a.x+7,a.y+7);SelectObject(dc,prev);DeleteObject(b);SetBkMode(dc,OPAQUE);SetBkColor(dc,RGB(15,25,35));SetTextColor(dc,RGB(255,255,255));TextOutW(dc,a.x+9,a.y-12,labels[i],(int)wcslen(labels[i]));}
        SelectObject(dc,origBrush);SelectObject(dc,origPen);DeleteObject(pen);RestoreDC(dc,old);RECT info={12,r.bottom-66,r.right-12,r.bottom-46};SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ok?RGB(16,100,50):RGB(165,65,20));std::wstring infoText=L"Source "+std::to_wstring(sel.img.w)+L" x "+std::to_wstring(sel.img.h)+L" | Points "+std::to_wstring(sel.count)+L" / 4";if(sel.count>0){auto q=sel.q[sel.active];infoText+=L" | selected: X "+std::to_wstring((int)std::round(q.x*sel.img.w))+L", Y "+std::to_wstring((int)std::round(q.y*sel.img.h));}if(sel.count==4&&!ok)infoText+=L" | Invalid: corners must form a clockwise convex quad";DrawTextW(dc,infoText.c_str(),-1,&info,DT_SINGLELINE|DT_END_ELLIPSIS);EndPaint(w,&ps);return 0;}
    case WM_LBUTTONDOWN:{int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);if(!inImage(w,x,y))return 0;SetFocus(w);auto p=placement(w);int hit=-1;for(int i=0;i<sel.count;i++){auto a=toView(p,sel.q[i]);if(std::hypot(double(a.x-x),double(a.y-y))<15){hit=i;break;}}
        if(hit>=0){sel.active=hit;sel.dragging=true;SetCapture(w);}else if(sel.count<4){sel.active=sel.count;sel.q[sel.count++]=toImage(p,x,y);sel.dragging=true;SetCapture(w);}selRefresh();return 0;}
    case WM_LBUTTONUP:if(sel.dragging){sel.dragging=false;ReleaseCapture();}return 0;
    case WM_MBUTTONDOWN:sel.panning=true;sel.mouse={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};SetCapture(w);return 0;
    case WM_MBUTTONUP:if(sel.panning){sel.panning=false;ReleaseCapture();}return 0;
    case WM_CAPTURECHANGED:sel.dragging=sel.panning=false;return 0;
    case WM_MOUSEMOVE:{int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);if(sel.dragging){sel.q[sel.active]=toImage(placement(w),x,y);selRefresh();}else if(sel.panning){sel.panX+=x-sel.mouse.x;sel.panY+=y-sel.mouse.y;sel.mouse={x,y};InvalidateRect(w,nullptr,FALSE);}return 0;}
    case WM_MOUSEWHEEL:{POINT a={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(w,&a);auto p=placement(w);auto q=toImage(p,a.x,a.y);sel.zoom=std::clamp(sel.zoom*std::pow(1.25,GET_WHEEL_DELTA_WPARAM(wp)/120.),1.,16.);auto n=placement(w);sel.panX+=a.x-(n.x+q.x*n.w);sel.panY+=a.y-(n.y+q.y*n.h);InvalidateRect(w,nullptr,FALSE);return 0;}
    case WM_KEYDOWN:{if(wp==VK_ESCAPE){DestroyWindow(w);return 0;}if(wp==VK_RETURN){doSelectSave();return 0;}if(wp>='1'&&wp<='4'&&(int)(wp-'1')<sel.count){sel.active=(int)(wp-'1');selRefresh();return 0;}if(sel.count>0){auto &q=sel.q[sel.active];double d=GetKeyState(VK_SHIFT)<0?10.:1.;bool changed=true;switch(wp){case VK_LEFT:q.x-=d/sel.img.w;break;case VK_RIGHT:q.x+=d/sel.img.w;break;case VK_UP:q.y-=d/sel.img.h;break;case VK_DOWN:q.y+=d/sel.img.h;break;default:changed=false;}if(changed){q.x=std::clamp(q.x,0.,1.);q.y=std::clamp(q.y,0.,1.);selRefresh();return 0;}}break;}
    case WM_COMMAND:switch(LOWORD(wp)){case 201:sel.count=0;sel.active=0;selRefresh();SetFocus(w);return 0;case 202:sel.zoom=1;sel.panX=sel.panY=0;selRefresh();SetFocus(w);return 0;case 204:DestroyWindow(w);return 0;case 205:doSelectSave();return 0;}break;
    case WM_CLOSE:DestroyWindow(w);return 0;
    case WM_DESTROY:selector=nullptr;sel=Selection{};EnableWindow(mainWindow,TRUE);if(IsWindowVisible(mainWindow))SetForegroundWindow(mainWindow);status(L"Point selection closed.");return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static void raiseSelector(){
    if(!selector||!IsWindow(selector))return;
    if(IsIconic(selector))ShowWindow(selector,SW_RESTORE);
    else ShowWindow(selector,SW_SHOW);
#ifdef SVR_EMBEDDED
    SetWindowPos(selector,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_SHOWWINDOW);
#endif
    SetForegroundWindow(selector);SetFocus(selector);UpdateWindow(selector);
}
static void beginSelect(int i){
    if(selector){raiseSelector();return;}
    syncSettings();
    if(sourceIndex<0||sourceIndex>=(int)monitors.size()){alert(L"Point selection failed: choose a source monitor first.");return;}
    const bool previousBusy=autoBusy;autoBusy=true;
    struct RestoreBusy{bool previous;~RestoreBusy(){autoBusy=previous;}} restore{previousBusy};
    status(L"Point selection: capturing a frozen preview...");
#ifdef SVR_EMBEDDED
    embeddedPreviewState();
#endif
    try{
        Capture temp;Snapshot snap;
        if(!temp.init(monitors[sourceIndex])||!temp.snapshot(snap)){auto e=lastError;alert(L"Point selection failed: "+e);return;}
        std::wstring backend=temp.backendName();
        temp=Capture{};sel=Selection{};sel.img=std::move(snap);sel.index=i;sel.q=outputs[i].q;sel.count=4;
        HWND placementWindow=mainWindow;
        DWORD exStyle=WS_EX_DLGMODALFRAME;HWND owner=mainWindow;
#ifdef SVR_EMBEDDED
        // The native controller is intentionally hidden. Its owned windows
        // can be hidden or hard to find. Give the preview its own taskbar
        // entry and use the SimHub window only for choosing the monitor.
        DWORD hostPid=0;GetWindowThreadProcessId(previewHost,&hostPid);
        if(IsWindow(previewHost)&&hostPid==GetCurrentProcessId())placementWindow=previewHost;
        exStyle|=WS_EX_APPWINDOW|WS_EX_TOPMOST;owner=nullptr;
#endif
        HMONITOR h=MonitorFromWindow(placementWindow,MONITOR_DEFAULTTONEAREST);
        MONITORINFO mi{sizeof(mi)};
        if(!GetMonitorInfoW(h,&mi)){sel=Selection{};alert(L"Point selection failed: preview monitor is no longer available. Refresh displays.");return;}
        int width=std::max(660,std::min<int>(1450,mi.rcWork.right-mi.rcWork.left-30));
        int height=std::max(310,std::min<int>(820,mi.rcWork.bottom-mi.rcWork.top-30));
        selector=CreateWindowExW(exStyle,SelectClass,i==0?L"Mirror – select four corners":L"Rear camera – select four corners",WS_OVERLAPPEDWINDOW,mi.rcWork.left+15,mi.rcWork.top+15,width,height,owner,nullptr,inst,nullptr);
        if(!selector){const DWORD err=GetLastError();sel=Selection{};alert(L"Point selection failed: editor window could not open (Windows error "+std::to_wstring(err)+L").");return;}
        EnableWindow(mainWindow,FALSE);raiseSelector();selRefresh();
        status(L"Point selection: editor open ("+backend+L"). If needed, use Show point editor or Alt+Tab.");
    }catch(const std::exception&){sel=Selection{};alert(L"Point selection failed: preview could not be prepared.");}
    catch(...){sel=Selection{};alert(L"Point selection failed: unexpected capture error.");}
}

// The chosen location is stored independently of the profile folder, per Windows user.
static std::filesystem::path profileRoot;
static bool defaultWriteBlocked=false;
static constexpr wchar_t profileKey[]=L"Software\\SimRigVideoRouter";
static constexpr wchar_t profileValue[]=L"ProfileFolder";
static std::filesystem::path legacyProfileRoot(){
    wchar_t path[MAX_PATH]{};
    if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,SHGFP_TYPE_CURRENT,path)))return {};
    return std::filesystem::path(path)/L"SimRigVideoRouter";
}
static void initializeProfileRoot(){
    wchar_t path[32768]{};DWORD bytes=static_cast<DWORD>(sizeof(path));
    auto rc=RegGetValueW(HKEY_CURRENT_USER,profileKey,profileValue,RRF_RT_REG_SZ,nullptr,path,&bytes);
    if(rc==ERROR_SUCCESS&&path[0]){profileRoot=path;return;}
    profileRoot=legacyProfileRoot();
    if(!profileRoot.empty()){std::error_code ec;std::filesystem::create_directories(profileRoot,ec);}
}
static bool rememberProfileRoot(const std::filesystem::path& root){
    const auto path=root.wstring();
    return RegSetKeyValueW(HKEY_CURRENT_USER,profileKey,profileValue,REG_SZ,path.c_str(),static_cast<DWORD>((path.size()+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
static std::wstring defaultProfile(){return svr::profiles::defaultFile(profileRoot).wstring();}
static void showProfileRoot(){if(folderEdit)SetWindowTextW(folderEdit,profileRoot.wstring().c_str());}
static bool setIni(const std::wstring& path,const wchar_t* section,const wchar_t* key,const std::wstring& value){return WritePrivateProfileStringW(section,key,value.c_str(),path.c_str())!=FALSE;}
static std::wstring getIni(const std::wstring& path,const wchar_t* sec,const wchar_t* key,const wchar_t* def=L""){wchar_t b[1024]{};GetPrivateProfileStringW(sec,key,def,b,_countof(b),path.c_str());return b;}
static std::wstring deviceName(int idx){return idx>=0&&idx<(int)monitors.size()?monitors[idx].name:L"";}
static bool writeLook(const std::wstring& path){bool ok=true;
    for(int i=0;i<2;i++){std::wstring section=L"Output"+std::to_wstring(i+1);auto&o=outputs[i];auto sec=section.c_str();ok&=setIni(path,sec,L"Mirror",o.mirror?L"1":L"0");std::wostringstream ss;ss.imbue(std::locale::classic());ss<<std::setprecision(12);for(auto p:o.q)ss<<p.x<<L" "<<p.y<<L" ";ok&=setIni(path,sec,L"Points",ss.str());
        ok&=setIni(path,sec,L"Filter",std::to_wstring((int)o.image.filter));ok&=setIni(path,sec,L"Aspect",std::to_wstring((int)o.image.aspect));ok&=setIni(path,sec,L"Brightness",std::to_wstring(o.image.brightness));ok&=setIni(path,sec,L"Contrast",std::to_wstring(o.image.contrast));ok&=setIni(path,sec,L"Gamma",std::to_wstring(o.image.gamma));ok&=setIni(path,sec,L"Sharpness",std::to_wstring(o.image.sharpness));
    }return ok;
}
struct Look {Quad q;bool mirror;svr::ImageSettings image;};
static bool readLook(const std::wstring& path,std::array<Look,2>& looks){
    for(int i=0;i<2;i++){auto section=L"Output"+std::to_wstring(i+1);auto sec=section.c_str();auto str=getIni(path,sec,L"Points");std::wistringstream ss(str);ss.imbue(std::locale::classic());Quad q{};for(auto&p:q)if(!(ss>>p.x>>p.y))return false;Homography H;if(!svr::makeHomography(q,H))return false;
        auto get=[&](const wchar_t* key,int def){return (int)GetPrivateProfileIntW(sec,key,def,path.c_str());};svr::ImageSettings im;im.filter=(svr::Filter)get(L"Filter",0);im.aspect=(svr::Aspect)get(L"Aspect",0);im.brightness=get(L"Brightness",100);im.contrast=get(L"Contrast",100);im.gamma=get(L"Gamma",100);im.sharpness=get(L"Sharpness",0);if(!svr::validImage(im))return false;looks[i]={q,get(L"Mirror",0)!=0,im};
    }return true;
}
static void applyLook(const std::array<Look,2>& looks){for(int i=0;i<2;i++){outputs[i].q=looks[i].q;outputs[i].mirror=looks[i].mirror;outputs[i].image=looks[i].image;SendMessageW(flipBox[i],BM_SETCHECK,outputs[i].mirror?BST_CHECKED:BST_UNCHECKED,0);}describeRegions();redrawRequested=true;}
static bool saveProfile(const std::wstring& path){if(path.empty())return false;syncSettings();bool ok=true;
    ok&=setIni(path,L"General",L"Source",deviceName(sourceIndex));ok&=setIni(path,L"General",L"FPS",std::to_wstring(targetFps));ok&=setIni(path,L"General",L"AutoCarProfiles",autoCar?L"1":L"0");
    for(int i=0;i<2;i++){auto sec=L"Output"+std::to_wstring(i+1);ok&=setIni(path,sec.c_str(),L"Display",deviceName(outputs[i].display));}return writeLook(path)&&ok;
}
static bool loadProfile(const std::wstring& path){if(path.empty()||GetFileAttributesW(path.c_str())==INVALID_FILE_ATTRIBUTES)return false;
    std::array<Look,2> looks{};if(!readLook(path,looks))return false;
    // A CarID-only file has no monitor routing. Opening it manually must
    // preserve the same global routing that an automatic load preserves.
    constexpr wchar_t absent[]=L"__SVR_NO_ROUTING__";
    if(getIni(path,L"General",L"Source",absent)==absent&&
       getIni(path,L"General",L"FPS",absent)==absent&&
       getIni(path,L"Output1",L"Display",absent)==absent&&
       getIni(path,L"Output2",L"Display",absent)==absent){applyLook(looks);return true;}
    auto src=getIni(path,L"General",L"Source");int idx=findMon(src);if(idx>=0)sourceIndex=idx;else if(!src.empty())sourceIndex=-1;
    int fps=GetPrivateProfileIntW(L"General",L"FPS",60,path.c_str());targetFps=fps==30||fps==120?fps:60;
    for(int i=0;i<2;i++){auto sec=L"Output"+std::to_wstring(i+1);outputs[i].display=findMon(getIni(path,sec.c_str(),L"Display"));}
    applyLook(looks);fillCombos();return true;
}
static std::wstring widen(const std::string& str){if(str.empty())return L"";UINT cp=CP_UTF8;DWORD flags=MB_ERR_INVALID_CHARS;int n=MultiByteToWideChar(cp,flags,str.data(),(int)str.size(),nullptr,0);if(!n){cp=CP_ACP;flags=0;n=MultiByteToWideChar(cp,flags,str.data(),(int)str.size(),nullptr,0);}if(n<=0)return L"";std::wstring w(n,L' ');MultiByteToWideChar(cp,flags,str.data(),(int)str.size(),w.data(),n);return w;}
static std::wstring carName(const svr::CarInfo& car){auto name=widen(car.name);return (name.empty()?L"Car":name)+L" (ID "+std::to_wstring(car.id)+L")";}
static std::wstring contextName(const VehicleContext& car){
    if(car.iracing)return L"iRacing: "+carName(*car.iracing);
    const auto& v=*car.simhub;return widen(v.game)+L": "+widen(v.model.empty()?v.id:v.model);
}
static std::filesystem::path carProfile(const VehicleContext& car){
    return car.iracing?svr::profiles::carFile(profileRoot,car.iracing->id):svr::bridge::profilePath(profileRoot,*car.simhub);
}
static std::wstring asciiWide(const std::string& str){return std::wstring(str.begin(),str.end());}
static bool externalIdentityMatches(const std::filesystem::path& file,const svr::bridge::Vehicle& v){
    return getIni(file.wstring(),L"SimHub",L"GameHex")==asciiWide(svr::bridge::hex(v.game))&&
        getIni(file.wstring(),L"SimHub",L"CarHex")==asciiWide(svr::bridge::hex(v.id));
}
struct ContextReading{bool retry=false;std::optional<VehicleContext> car;};
static ContextReading readContext(){
    auto external=bridgeEnabled?simhubData.get(GetTickCount64()):std::nullopt;
    if(external&&!svr::bridge::isIracing(external->game)){
        if(external->id.empty())return {};
        return {false,VehicleContext{{},external}};
    }
    // Preserve native iRacing numeric CarID and the existing profile files.
    auto native=carReader.poll();
    if(native.state==svr::IracingReader::State::Retry)return {true,{}};
    if(native.car)return {false,VehicleContext{native.car,{}}};
    return {};
}
static void carMessage(const std::wstring&s){if(carStatus)SetWindowTextW(carStatus,s.c_str());}
static std::optional<int> storedCarId(const std::filesystem::path& path){
    if(!getIni(path.wstring(),L"SimHub",L"GameHex").empty())return -1;
    constexpr wchar_t missing[]=L"__SVR_NO_ID__";
    const auto text=getIni(path.wstring(),L"Car",L"ID",missing);
    if(text==missing)return {};
    try{size_t end=0;int id=std::stoi(text,&end);if(end==text.size()&&id>=0)return id;}catch(const std::exception&){}
    return -1; // malformed explicit ID: never guess from its filename
}
static void showDetectedCar(){
    if(!currentCar)return;
    const auto label=L"Detected: "+contextName(*currentCar);
    SetWindowTextW(carLabel,label.c_str());EnableWindow(bindCarBtn,!running);
}
static void pollCar(){
    if(autoBusy||selector||imageWindow)return;
    auto r=readContext();if(r.retry)return;
    if(!r.car){
        currentCar.reset();autoSelection.reset();
        SetWindowTextW(carLabel,bridgeEnabled?L"Waiting for SimHub / iRacing vehicle data":L"iRacing: waiting for a session");
        EnableWindow(bindCarBtn,FALSE);carMessage(autoCar?L"Auto mode is waiting. The current output settings are kept.":L"Manual profile mode.");return;
    }
    currentCar=r.car;showDetectedCar();const auto key=currentCar->key();autoSelection.observe(key);
    if(!autoCar){carMessage(L"Manual mode. The detected car can still be saved.");return;}
    const auto now=GetTickCount64();
    if(!autoSelection.shouldAttempt(key,now))return;
    autoSelection.attempted(now);
    if(!svr::profiles::isDirectory(profileRoot)){carMessage(L"Profile folder unavailable. Choose or reconnect the folder.");return;}
    std::filesystem::path file;
    if(currentCar->iracing){
        bool failed=false;const auto match=svr::profiles::resolveProfile(profileRoot,*currentCar->iracing,storedCarId,failed);
        if(failed){carMessage(L"Could not read all profile files. Check folder access. Retrying.");return;}
        if(match.state==svr::profiles::MatchState::Ambiguous){carMessage(L"Multiple profiles match. Open the correct profile and link it to this car.");return;}
        if(match.state==svr::profiles::MatchState::Unique)file=match.file;
    }else{
        const auto candidate=carProfile(*currentCar);std::error_code ec;
        if(std::filesystem::is_regular_file(candidate,ec)){
            if(!externalIdentityMatches(candidate,*currentCar->simhub)){carMessage(L"SimHub profile identity mismatch; file was not loaded.");return;}
            file=candidate;
        }
    }
    if(file.empty()){carMessage(L"No matching car profile. Open the correct INI and link it to this car.");return;}
    std::array<Look,2> looks{};
    if(!readLook(file.wstring(),looks)){carMessage(L"Matching profile is invalid. Current settings retained; retrying.");return;}
    applyLook(looks);autoSelection.settle(key);
    carMessage(L"Auto-loaded: "+file.filename().wstring()+L" (routing unchanged).");
}
static void saveForCar(bool linkManual=false,bool confirmed=false){
    if(!currentCar){alert(L"No player car detected. Join a session first.");return;}
    const auto car=*currentCar;const auto path=carProfile(car);
    if(path.empty()||!svr::profiles::isDirectory(profileRoot)){alert(L"Profile folder unavailable. Choose or reconnect the folder first.");return;}
    const auto directory=svr::profiles::carsFolder(profileRoot);
    // Do not overwrite an external file with incompatible identity metadata.
    std::error_code ec;
    if(car.simhub&&std::filesystem::exists(path,ec)&&!externalIdentityMatches(path,*car.simhub)){
        alert(L"An existing SimHub profile has a different identity. Nothing was overwritten.");return;
    }
    const bool wasBusy=autoBusy;autoBusy=true;
    std::wstring question=(linkManual?L"Use the profile you just opened or saved automatically for ":L"Save both current crop and image settings for ")+contextName(car)+
        L"?\n\n"+path.wstring()+L"\n\nThis saves a game/car-specific copy of current image settings. Display routing and FPS remain global. Existing car settings will be replaced; the original manual file is kept.";
    const int confirm=confirmed?IDYES:MessageBoxW(mainWindow,question.c_str(),linkManual?L"Link profile to detected car":L"Save for detected car",MB_YESNO|MB_ICONQUESTION);
    if(confirm!=IDYES){autoBusy=wasBusy;return;}
    auto check=readContext();
    if(check.retry||!check.car||check.car->key()!=car.key()){
        autoBusy=wasBusy;autoSelection.reset();alert(L"The detected car changed or disconnected. Nothing was saved. Try again.");if(!autoBusy)pollCar();return;
    }
    ec.clear();std::filesystem::create_directory(directory,ec);
    if(ec||!svr::profiles::isDirectory(directory)){autoBusy=wasBusy;alert(L"Could not create the cars subfolder in the selected profile folder.");return;}
    syncSettings();wchar_t temporary[MAX_PATH]{};
    if(!GetTempFileNameW(directory.c_str(),L"svr",0,temporary)){autoBusy=wasBusy;alert(L"Could not create a temporary car profile.");return;}
    const std::wstring tmp=temporary;
    bool ok=writeLook(tmp);
    if(car.iracing){ok&=setIni(tmp,L"Car",L"ID",std::to_wstring(car.iracing->id));ok&=setIni(tmp,L"Car",L"Name",widen(car.iracing->name));}
    else{
        const auto& v=*car.simhub;
        ok&=setIni(tmp,L"SimHub",L"GameHex",asciiWide(svr::bridge::hex(v.game)));
        ok&=setIni(tmp,L"SimHub",L"CarHex",asciiWide(svr::bridge::hex(v.id)));
        ok&=setIni(tmp,L"SimHub",L"Model",widen(v.model));
    }
    WritePrivateProfileStringW(nullptr,nullptr,nullptr,tmp.c_str());
    if(ok)ok=MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
    if(!ok){DeleteFileW(tmp.c_str());autoBusy=wasBusy;alert(L"Car profile could not be saved.");return;}
    autoSelection.settle(car.key());autoBusy=wasBusy;
    carMessage(L"Linked: "+path.filename().wstring()+L". Auto-loads when this car is detected.");
}
static void offerManualLink(const std::wstring& file,bool opened){
    if(!autoCar)return;
    const auto r=readContext();if(r.retry||!r.car)return;
    if(currentCar&&currentCar->key()!=r.car->key()){
        currentCar=r.car;showDetectedCar();autoSelection.reset();
        carMessage(L"Car changed while the file dialog was open. Rechecking automatic profiles.");return;
    }
    currentCar=r.car;showDetectedCar();autoSelection.settle(currentCar->key());
    std::error_code ec;
    if(std::filesystem::equivalent(std::filesystem::path(file),carProfile(*currentCar),ec)&&!ec){
        carMessage(L"Car profile active: "+std::filesystem::path(file).filename().wstring());return;
    }
    carMessage(opened?L"Manual profile opened. Link it to this car for future automatic loading.":L"Manual profile saved. Link it to this car for future automatic loading.");
    saveForCar(true);
}
// Modern shell dialogs deliberately set the selected folder, overriding the Windows
// recent-folder history. The automatic folder never changes from a manual Save/Open.
struct ScopedApartment {
    HRESULT result=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
    ~ScopedApartment(){if(SUCCEEDED(result))CoUninitialize();}
};
static std::wstring profileDialog(bool save,bool chooseFolder=false){
    if(!chooseFolder&&!svr::profiles::isDirectory(profileRoot)){alert(L"Profile folder unavailable. Choose or reconnect the folder first.");return {};}
    ScopedApartment apartment;
    if(FAILED(apartment.result)){alert(L"Could not initialize the Windows file dialog.");return {};}
    ComPtr<IFileDialog> dialog;
    HRESULT hr=CoCreateInstance(save?CLSID_FileSaveDialog:CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(dialog.GetAddressOf()));
    if(FAILED(hr)){alert(errorText(L"Could not open the Windows file dialog",hr));return {};}
    FILEOPENDIALOGOPTIONS options{};
    if(FAILED(dialog->GetOptions(&options)))return {};
    options|=FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR;
    if(chooseFolder)options|=FOS_PICKFOLDERS;
    else if(save)options|=FOS_OVERWRITEPROMPT;
    else options|=FOS_FILEMUSTEXIST;
    if(FAILED(dialog->SetOptions(options)))return {};
    if(chooseFolder)dialog->SetTitle(L"Choose profile folder");
    else {
        const COMDLG_FILTERSPEC types[]={{L"SimRig profile (*.ini)",L"*.ini"}};
        if(FAILED(dialog->SetFileTypes(1,types))||FAILED(dialog->SetDefaultExtension(L"ini")))return {};
        dialog->SetTitle(save?L"Save profile":L"Open profile");
    }
    if(svr::profiles::isDirectory(profileRoot)){
        ComPtr<IShellItem> folder;
        hr=SHCreateItemFromParsingName(profileRoot.c_str(),nullptr,IID_PPV_ARGS(folder.GetAddressOf()));
        if(SUCCEEDED(hr))hr=dialog->SetFolder(folder.Get());
        if(FAILED(hr)&&!chooseFolder){alert(errorText(L"Could not open the selected profile folder",hr));return {};}
    }
    hr=dialog->Show(mainWindow);
    if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return {};
    if(FAILED(hr)){alert(errorText(L"Windows file dialog failed",hr));return {};}
    ComPtr<IShellItem> item;
    if(FAILED(dialog->GetResult(item.GetAddressOf())))return {};
    PWSTR name=nullptr;
    if(FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&name)))return {};
    std::wstring result(name);CoTaskMemFree(name);return result;
}
static void restoreAutoSetting(const std::wstring& path){
    autoCar=!path.empty()&&GetPrivateProfileIntW(L"General",L"AutoCarProfiles",1,path.c_str())!=0;
    SendMessageW(autoCheck,BM_SETCHECK,autoCar?BST_CHECKED:BST_UNCHECKED,0);
}
static bool writableFolder(const std::filesystem::path& folder){
    // Windows INI APIs require ordinary absolute paths; reserve space for car filenames.
    if(!folder.is_absolute()||folder.wstring().size()>MAX_PATH-40||!svr::profiles::isDirectory(folder))return false;
    wchar_t probe[MAX_PATH]{};
    if(!GetTempFileNameW(folder.c_str(),L"svr",0,probe))return false;
    return DeleteFileW(probe)!=FALSE;
}
static void chooseProfileFolder(const std::wstring& chosen=L"",int copyChoice=-1){
    autoBusy=true;
    const auto selected=chosen.empty()?profileDialog(false,true):chosen;
    if(selected.empty()){autoBusy=false;return;}
    std::filesystem::path next=selected;
    const bool same=svr::profiles::sameDirectory(profileRoot,next);
    if(same&&!defaultWriteBlocked){autoBusy=false;return;}
    if(!writableFolder(next)){alert(L"Choose a writable profile folder with a shorter local path. No location was changed.");autoBusy=false;return;}
    if(!same&&svr::profiles::isDirectory(profileRoot)){
        const auto answer=copyChoice>=0?(copyChoice?IDYES:IDNO):MessageBoxW(mainWindow,
            L"Copy saved INI profiles from the current folder to the selected folder?\n\n"
            L"Yes: copy manual profiles, default.ini and car profiles without overwriting existing files. Originals are kept.\n"
            L"No: use the selected folder as it is.\n\n"
            L"If the selected folder contains default.ini, its settings will be loaded. Unsaved edits may be replaced.",
            L"Change profile folder",MB_YESNOCANCEL|MB_ICONQUESTION);
        if(answer==IDCANCEL){autoBusy=false;return;}
        if(answer==IDYES){
            const auto result=svr::profiles::copyProfiles(profileRoot,next);
            if(result.failed){alert(L"Some profiles could not be copied. The selected location was not changed; original files were kept. Any successfully copied files remain in the destination.");autoBusy=false;return;}
        }
    }
    const auto nextDefault=svr::profiles::defaultFile(next).wstring();
    const DWORD attr=GetFileAttributesW(nextDefault.c_str());
    const bool exists=attr!=INVALID_FILE_ATTRIBUTES;
    if(!exists&&GetLastError()!=ERROR_FILE_NOT_FOUND){alert(L"Cannot inspect default.ini in the selected folder. No location was changed.");autoBusy=false;return;}
    if(exists){
        std::array<Look,2> check{};
        if((attr&FILE_ATTRIBUTE_DIRECTORY)||!readLook(nextDefault,check)){
            alert(L"The selected folder contains an invalid default.ini. It was not overwritten. Choose another folder or repair the file.");autoBusy=false;return;
        }
    }else if(!saveProfile(nextDefault)){
        alert(L"Could not save default.ini in the selected folder. No location was changed.");autoBusy=false;return;
    }
    if(!rememberProfileRoot(next)){alert(L"Could not remember the profile folder in Windows. The location was not changed.");autoBusy=false;return;}
    profileRoot=std::move(next);defaultWriteBlocked=false;showProfileRoot();
    if(!loadProfile(nextDefault)){
        defaultWriteBlocked=true;alert(L"Profile folder changed, but default.ini could not be read. It will not be overwritten on exit.");
    }else restoreAutoSetting(nextDefault);
    autoSelection.reset();autoBusy=false;pollCar();
    status(L"Profile folder updated. Save/Open and automatic car profiles now use this folder.");
}
static void refreshDisplays(){syncSettings();auto src=deviceName(sourceIndex),a=deviceName(outputs[0].display),b=deviceName(outputs[1].display);refreshMonitorList();sourceIndex=findMon(src);outputs[0].display=findMon(a);outputs[1].display=findMon(b);fillCombos();status(L"Displays refreshed. Verify source and destinations before starting.");}
static void setDefaults(){sourceIndex=-1;long long maxArea=0;for(size_t i=0;i<monitors.size();i++){long long area=(long long)monWidth(monitors[i])*monHeight(monitors[i]);if(area>maxArea){maxArea=area;sourceIndex=(int)i;}}outputs[0].display=outputs[1].display=-1;outputs[0].q=svr::defaultQuad(.40,.02,.20,.12);outputs[1].q=svr::defaultQuad(.45,.55,.10,.12);}
static int imageIndex=0;static svr::ImageSettings previousImage;static HWND filterCombo,aspectCombo,imageHelp,slider[4],valueLabel[4];
static const wchar_t* filterDetail[]={L"Bilinear: smooth, fast interpolation. Very low GPU cost (one filtered sample per pixel).",L"Bicubic: sharper edges and finer detail. Medium GPU cost (16 texture taps per pixel).",L"Lanczos3: strongest detail reconstruction; can produce slight edge ringing. Higher GPU cost (36 taps per pixel)."};
static void showImageValues(){auto&s=outputs[imageIndex].image;int values[]={s.brightness,s.contrast,s.gamma,s.sharpness};for(int i=0;i<4;i++){std::wstring val;if(i==2){wchar_t b[32];swprintf_s(b,L"%.2f",values[i]/100.0);val=b;}else val=std::to_wstring(values[i])+L"%";SetWindowTextW(valueLabel[i],val.c_str());}SetWindowTextW(imageHelp,filterDetail[(int)s.filter]);redrawRequested=true;}
static void populateImage(){auto&s=outputs[imageIndex].image;comboSet(filterCombo,(int)s.filter);comboSet(aspectCombo,(int)s.aspect);int v[]={s.brightness,s.contrast,s.gamma,s.sharpness};for(int i=0;i<4;i++)SendMessageW(slider[i],TBM_SETPOS,TRUE,v[i]);showImageValues();}
static void readImage(){auto&s=outputs[imageIndex].image;s.filter=(svr::Filter)std::clamp(comboIndex(filterCombo),0,2);s.aspect=(svr::Aspect)std::clamp(comboIndex(aspectCombo),0,2);s.brightness=(int)SendMessageW(slider[0],TBM_GETPOS,0,0);s.contrast=(int)SendMessageW(slider[1],TBM_GETPOS,0,0);s.gamma=(int)SendMessageW(slider[2],TBM_GETPOS,0,0);s.sharpness=(int)SendMessageW(slider[3],TBM_GETPOS,0,0);showImageValues();}
static void closeImage(HWND w,bool save){if(!save)outputs[imageIndex].image=previousImage;redrawRequested=true;DestroyWindow(w);}
static LRESULT CALLBACK ImageProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){switch(msg){
    case WM_CREATE:{
        ctl(L"STATIC",L"Scaling method",SS_LEFT,18,18,125,24,0,w);
        filterCombo=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,155,15,440,120,301,w);
        for(auto text:{L"Bilinear — smooth | very low GPU load",L"Bicubic — sharper | medium GPU load",L"Lanczos3 — high detail | higher GPU load"})SendMessageW(filterCombo,CB_ADDSTRING,0,(LPARAM)text);
        imageHelp=ctl(L"STATIC",L"",SS_LEFT,18,51,580,47,0,w);
        ctl(L"STATIC",L"Aspect ratio",SS_LEFT,18,102,125,24,0,w);
        aspectCombo=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,155,99,440,120,302,w);
        for(auto text:{L"Stretch — fill entire display",L"Fit — preserve estimated aspect ratio (black bars)",L"Fill — preserve estimated aspect ratio (center crop)"})SendMessageW(aspectCombo,CB_ADDSTRING,0,(LPARAM)text);
        const wchar_t* labs[]={L"Brightness",L"Contrast",L"Gamma",L"Sharpness"};int low[]={50,50,50,0},high[]={150,150,200,100};
        for(int i=0;i<4;i++){int y=148+i*48;ctl(L"STATIC",labs[i],SS_LEFT,18,y+9,122,22,0,w);slider[i]=ctl(TRACKBAR_CLASSW,L"",TBS_AUTOTICKS|WS_TABSTOP,141,y,380,42,310+i,w);SendMessageW(slider[i],TBM_SETRANGEMIN,FALSE,low[i]);SendMessageW(slider[i],TBM_SETRANGEMAX,TRUE,high[i]);SendMessageW(slider[i],TBM_SETTICFREQ,25,0);valueLabel[i]=ctl(L"STATIC",L"",SS_RIGHT,526,y+9,67,22,0,w);}
        ctl(L"STATIC",L"Changes are live while outputs run. Sharpening adds 5 filtered samples per pixel when enabled. Actual GPU load depends on the output size and hardware.",SS_LEFT,18,344,580,46,0,w);
        ctl(L"BUTTON",L"Reset defaults",BS_PUSHBUTTON|WS_TABSTOP,18,400,128,34,303,w);ctl(L"BUTTON",L"Cancel",BS_PUSHBUTTON|WS_TABSTOP,369,400,105,34,304,w);ctl(L"BUTTON",L"Save settings",BS_DEFPUSHBUTTON|WS_TABSTOP,480,400,115,34,305,w);populateImage();return 0;}
    case WM_HSCROLL:readImage();return 0;
    case WM_COMMAND:if((LOWORD(wp)==301||LOWORD(wp)==302)&&HIWORD(wp)==CBN_SELCHANGE){readImage();return 0;}switch(LOWORD(wp)){case 303:outputs[imageIndex].image=svr::ImageSettings{};populateImage();return 0;case 304:closeImage(w,false);return 0;case 305:readImage();closeImage(w,true);return 0;}break;
    case WM_CLOSE:closeImage(w,false);return 0;
    case WM_DESTROY:imageWindow=nullptr;EnableWindow(mainWindow,TRUE);if(IsWindowVisible(mainWindow))SetForegroundWindow(mainWindow);return 0;
    }return DefWindowProcW(w,msg,wp,lp);}
static void openImage(int index){if(imageWindow||selector)return;imageIndex=index;previousImage=outputs[index].image;RECT plan{0,0,615,450};AdjustWindowRectEx(&plan,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,0,WS_EX_DLGMODALFRAME);RECT parent{};GetWindowRect(mainWindow,&parent);imageWindow=CreateWindowExW(WS_EX_DLGMODALFRAME,ImageClass,index==0?L"Image settings — Virtual mirror":L"Image settings — Rear camera",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,parent.left+26,parent.top+35,plan.right-plan.left,plan.bottom-plan.top,mainWindow,nullptr,inst,nullptr);if(!imageWindow){alert(L"Image settings could not be opened.");return;}EnableWindow(mainWindow,FALSE);ShowWindow(imageWindow,SW_SHOW);SetForegroundWindow(imageWindow);}
static constexpr int ID_START=100,ID_REFRESH=101,ID_SAVE=102,ID_OPEN=103,ID_SOURCE=104,ID_FPS=105,ID_DELAY=106,ID_FOLDER=107,ID_SELECT1=111,ID_SELECT2=112,ID_TARGET1=121,ID_TARGET2=122,ID_FLIP1=131,ID_FLIP2=132,ID_IMAGE1=141,ID_IMAGE2=142,ID_AUTO=151,ID_BIND=152,ID_BRIDGE=153;
static HWND delayBox;static int pendingSelect=-1;
static bool bridgeBusy(){return autoBusy||selector||imageWindow||pendingSelect>=0;}
static LRESULT bridgeReply(bool rejected=false){
    using namespace svr::bridge;
    std::uint32_t result=ReplyMagic;
    if(bridgeEnabled)result|=Enabled;if(running)result|=Running;
    if(bridgeBusy())result|=Busy;if(currentCar)result|=Detected;
    if(currentCar&&autoSelection.settled(currentCar->key()))result|=ProfileActive;
    if(autoCar)result|=AutoSelect;if(bridgeEnabled&&simhubData.get(GetTickCount64()))result|=TelemetryLive;
    if(rejected)result|=Rejected;
    return static_cast<LRESULT>(result);
}
static LRESULT handleBridge(const COPYDATASTRUCT* data){
    using namespace svr::bridge;
    if(!data||data->dwData!=MessageId||!data->lpData||data->cbData==0||data->cbData>MaxPacket)return FALSE;
    auto cmd=parse(std::string_view(static_cast<const char*>(data->lpData),data->cbData));
    if(!cmd)return bridgeReply(true);
    if(cmd->kind==Kind::Status)return bridgeReply();
    if(!bridgeEnabled)return bridgeReply(true);
    if(cmd->kind==Kind::Online){
        const auto now=GetTickCount64();auto previous=simhubData.get(now);
        if(!previous||!(*previous==cmd->vehicle))autoSelection.reset();
        simhubData.accept(cmd->vehicle,now);return bridgeReply();
    }
    if(cmd->kind==Kind::Offline){simhubData.clear();return bridgeReply();}
    if(bridgeBusy())return bridgeReply(true);
    switch(cmd->kind){
        case Kind::Start:case Kind::AutoStart:
            if(!running){
                pollCar();
                if(cmd->kind==Kind::AutoStart&&(!autoCar||!currentCar||!autoSelection.settled(currentCar->key())))return bridgeReply(true);
                startOutputs(false);
            }return bridgeReply(!running);
        case Kind::Stop:if(running)stopOutputs();return bridgeReply();
        case Kind::Show:ShowWindow(mainWindow,SW_RESTORE);SetForegroundWindow(mainWindow);return bridgeReply();
        case Kind::Reload:if(!autoCar)return bridgeReply(true);autoSelection.reset();pollCar();return bridgeReply();
        default:return bridgeReply(true);
    }
}
static void initializeBridge(){
    DWORD value=0,bytes=sizeof(value);
    RegGetValueW(HKEY_CURRENT_USER,profileKey,L"SimHubLink",RRF_RT_REG_DWORD,nullptr,&value,&bytes);
    #ifdef SVR_EMBEDDED
    bridgeEnabled=true;
#else
    bridgeEnabled=bridgeLaunch||value!=0;
#endif
}
static void toggleBridge(){
    bridgeEnabled=SendMessageW(bridgeCheck,BM_GETCHECK,0,0)==BST_CHECKED;
    DWORD value=bridgeEnabled?1:0;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,profileKey,L"SimHubLink",REG_DWORD,&value,sizeof(value))!=ERROR_SUCCESS)
        status(L"SimHub link changed for this session; Windows could not remember the setting.");
    simhubData.clear();autoSelection.reset();pollCar();
}
static LRESULT CALLBACK MainProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){
    switch(msg){
    case WM_CREATE:{mainWindow=w;
        ctl(L"STATIC",L"SimRig Video Router  |  v1.2.1 preview",SS_LEFT,20,16,650,26);
        ctl(L"STATIC",L"One source display, two independent four-corner video outputs.",SS_LEFT,20,44,650,22);
        ctl(L"BUTTON",L"Capture source",BS_GROUPBOX,16,74,665,117);
        ctl(L"STATIC",L"Game display",SS_LEFT,30,99,110,23);
        sourceCombo=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,145,95,394,260,ID_SOURCE);
        refreshBtn=ctl(L"BUTTON",L"Refresh",BS_PUSHBUTTON|WS_TABSTOP,547,95,118,29,ID_REFRESH);
        ctl(L"STATIC",L"Max output FPS",SS_LEFT,30,141,112,23);
        fpsCombo=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,145,137,89,120,ID_FPS);for(auto s:{L"30",L"60",L"120"})SendMessageW(fpsCombo,CB_ADDSTRING,0,(LPARAM)s);
        delayBox=ctl(L"BUTTON",L"3-second delay before point selection",BS_AUTOCHECKBOX|WS_TABSTOP,246,138,402,26,ID_DELAY);
        for(int i=0;i<2;i++){int y=200+i*116;
            ctl(L"BUTTON",i==0?L"Output 1 – Virtual mirror":L"Output 2 – Rear camera",BS_GROUPBOX,16,y,665,108);
            ctl(L"STATIC",L"Destination",SS_LEFT,30,y+26,105,24);
            targetCombo[i]=ctl(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP,145,y+23,394,260,i==0?ID_TARGET1:ID_TARGET2);
            flipBox[i]=ctl(L"BUTTON",L"Flip image",BS_AUTOCHECKBOX|WS_TABSTOP,553,y+24,110,24,i==0?ID_FLIP1:ID_FLIP2);
            selectBtn[i]=ctl(L"BUTTON",L"Select 4 points",BS_PUSHBUTTON|WS_TABSTOP,30,y+62,135,30,i==0?ID_SELECT1:ID_SELECT2);
            sceneLabel[i]=ctl(L"STATIC",L"",SS_LEFT,179,y+68,338,22);
            imageBtn[i]=ctl(L"BUTTON",L"Image settings...",BS_PUSHBUTTON|WS_TABSTOP,526,y+62,135,30,i==0?ID_IMAGE1:ID_IMAGE2);
        }
        ctl(L"BUTTON",L"Automatic game / car profiles",BS_GROUPBOX,16,437,665,117);
        autoCheck=ctl(L"BUTTON",L"Auto-select profile for detected car",BS_AUTOCHECKBOX|WS_TABSTOP,30,458,405,24,ID_AUTO);
        bindCarBtn=ctl(L"BUTTON",L"Save for this car",BS_PUSHBUTTON|WS_TABSTOP,510,453,154,31,ID_BIND);EnableWindow(bindCarBtn,FALSE);
        carLabel=ctl(L"STATIC",L"iRacing: waiting for a session",SS_LEFT,30,488,630,23);carStatus=ctl(L"STATIC",L"",SS_LEFT,30,514,630,33);
        ctl(L"BUTTON",L"Profile folder",BS_GROUPBOX,16,560,665,65);
        folderEdit=ctl(L"EDIT",L"",WS_BORDER|ES_READONLY|ES_AUTOHSCROLL|WS_TABSTOP,30,581,510,28);
        folderBtn=ctl(L"BUTTON",L"Browse...",BS_PUSHBUTTON|WS_TABSTOP,547,579,118,31,ID_FOLDER);
        startBtn=ctl(L"BUTTON",L"Start outputs",BS_DEFPUSHBUTTON|WS_TABSTOP,20,637,175,38,ID_START);
        saveBtn=ctl(L"BUTTON",L"Save profile...",BS_PUSHBUTTON|WS_TABSTOP,207,637,140,38,ID_SAVE);openBtn=ctl(L"BUTTON",L"Open profile...",BS_PUSHBUTTON|WS_TABSTOP,359,637,140,38,ID_OPEN);
        bridgeCheck=ctl(L"BUTTON",L"Enable SimHub link",BS_AUTOCHECKBOX|WS_TABSTOP,510,640,170,30,ID_BRIDGE);
        initializeBridge();SendMessageW(bridgeCheck,BM_SETCHECK,bridgeEnabled?BST_CHECKED:BST_UNCHECKED,0);
        statusLabel=ctl(L"STATIC",L"",SS_LEFT,20,686,660,50);
        stopHotkey=RegisterHotKey(w,90,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F10)!=FALSE;
        refreshMonitorList();setDefaults();fillCombos();status(L"Choose the Surround source and separate destination monitors. Point selection uses a frozen preview.");
        initializeProfileRoot();showProfileRoot();
        if(!svr::profiles::isDirectory(profileRoot)){defaultWriteBlocked=true;status(L"Profile folder unavailable. Reconnect and reselect it, or choose another folder before saving.");}
        else if(loadProfile(defaultProfile())){restoreAutoSetting(defaultProfile());status(L"Last profile restored from the selected folder.");}
        else if(GetFileAttributesW(defaultProfile().c_str())!=INVALID_FILE_ATTRIBUTES){
            defaultWriteBlocked=true;status(L"default.ini is invalid and will not be overwritten. Choose another folder or repair the file.");
        }
        SendMessageW(autoCheck,BM_SETCHECK,autoCar?BST_CHECKED:BST_UNCHECKED,0);SetTimer(w,34,1000,nullptr);pollCar();
        return 0;}
    case WM_COMMAND:{switch(LOWORD(wp)){
        case ID_START:if(running)stopOutputs();else startOutputs();return 0;
        case ID_BRIDGE:toggleBridge();return 0;
        case ID_REFRESH:if(!running)refreshDisplays();return 0;
        case ID_FOLDER:if(!running&&pendingSelect<0)chooseProfileFolder();return 0;
        case ID_IMAGE1:case ID_IMAGE2:openImage(LOWORD(wp)==ID_IMAGE1?0:1);return 0;
        case ID_AUTO:autoCar=SendMessageW(autoCheck,BM_GETCHECK,0,0)==BST_CHECKED;autoSelection.reset();pollCar();return 0;
        case ID_BIND:if(!running)saveForCar();return 0;
        case ID_SELECT1:case ID_SELECT2:if(!running){int i=LOWORD(wp)==ID_SELECT1?0:1;if(SendMessageW(delayBox,BM_GETCHECK,0,0)==BST_CHECKED){pendingSelect=i;status(L"Point selection: capturing in 3 seconds. Return focus to the simulator now.");if(!SetTimer(w,33,3000,nullptr)){pendingSelect=-1;alert(L"Point selection failed: capture timer could not start.");}}else beginSelect(i);}return 0;
        case ID_OPEN:if(!running){autoBusy=true;auto p=profileDialog(false);if(!p.empty()){if(loadProfile(p)){status(L"Profile loaded. Verify source and destination displays.");offerManualLink(p,true);}else alert(L"Profile could not be opened.");}autoBusy=false;}return 0;
        case ID_SAVE:{if(!running){autoBusy=true;auto p=profileDialog(true);if(!p.empty()){if(saveProfile(p)){status(L"Profile saved.");offerManualLink(p,false);}else alert(L"Profile could not be saved.");}autoBusy=false;}return 0;}
        }break;}
    case WM_COPYDATA:
#ifdef SVR_EMBEDDED
        return FALSE; // only the exported in-process API may control the engine
#else
        return handleBridge(reinterpret_cast<const COPYDATASTRUCT*>(lp));
#endif
    case WM_HOTKEY:if(wp==90){if(running)stopOutputs();return 0;}break;
    case WM_TIMER:if(wp==34){if(pendingSelect<0)pollCar();return 0;}if(wp==33){KillTimer(w,33);int i=pendingSelect;pendingSelect=-1;if(!running&&i>=0&&!selector)beginSelect(i);return 0;}break;
    case WM_DISPLAYCHANGE:if(running){stopOutputs();status(L"Display configuration changed. Refresh displays and restart outputs.");}return 0;
    case WM_CLOSE:if(selector)DestroyWindow(selector);if(imageWindow)closeImage(imageWindow,false);KillTimer(w,34);KillTimer(w,33);pendingSelect=-1;if(running)stopOutputs();if(defaultWriteBlocked)alert(L"Last settings were not saved because the selected default profile could not be restored. Existing files were kept.");else if(!svr::profiles::isDirectory(profileRoot)||!saveProfile(defaultProfile()))alert(L"Last settings could not be saved to the selected profile folder.");DestroyWindow(w);return 0;
    case WM_DESTROY:if(stopHotkey)UnregisterHotKey(w,90);PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}
static LRESULT CALLBACK OutputProc(HWND w,UINT msg,WPARAM wp,LPARAM lp){if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATEANDEAT;if(msg==WM_ERASEBKGND)return 1;if(msg==WM_CLOSE){if(running)PostMessageW(mainWindow,WM_COMMAND,MAKEWPARAM(ID_START,BN_CLICKED),0);return 0;}return DefWindowProcW(w,msg,wp,lp);}
static bool registerClass(const wchar_t* name,WNDPROC proc,HBRUSH bg){WNDCLASSEXW c{};c.cbSize=sizeof(c);c.hInstance=inst;c.lpfnWndProc=proc;c.lpszClassName=name;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hIcon=LoadIconW(nullptr,IDI_APPLICATION);c.hbrBackground=bg;c.style=CS_DBLCLKS;return RegisterClassExW(&c)!=0;}
#ifdef SVR_EMBEDDED
#include "embedded_api.h"
#endif
static int runRouter(HINSTANCE h,int show){
    inst=h;INITCOMMONCONTROLSEX icc{sizeof(icc),ICC_BAR_CLASSES};InitCommonControlsEx(&icc);
#ifdef SVR_EMBEDDED
    SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#else
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
#endif
    uiFont=CreateFontW(-15,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Segoe UI");
    if(!registerClass(MainClass,MainProc,(HBRUSH)(COLOR_BTNFACE+1))||!registerClass(SelectClass,SelectProc,(HBRUSH)(COLOR_WINDOW+1))||!registerClass(ViewClass,OutputProc,(HBRUSH)GetStockObject(BLACK_BRUSH))||!registerClass(ImageClass,ImageProc,(HBRUSH)(COLOR_BTNFACE+1)))return 1;
    RECT wanted{0,0,698,745};AdjustWindowRectEx(&wanted,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,0,0);
    HWND w=CreateWindowExW(
#ifdef SVR_EMBEDDED
        WS_EX_TOOLWINDOW,
#else
        0,
#endif
        MainClass,L"SimRig Video Router",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,wanted.right-wanted.left,wanted.bottom-wanted.top,nullptr,nullptr,h,nullptr);
    if(!w)return 1;
    // Keep controls away from the capture source when a spare monitor is available.
    int controlMon=-1; long long areaBest=0;
    for(size_t i=0;i<monitors.size();i++)if((int)i!=sourceIndex&&(int)i!=outputs[0].display&&(int)i!=outputs[1].display&&monWidth(monitors[i])>=720&&monHeight(monitors[i])>=800){long long area=(long long)monWidth(monitors[i])*monHeight(monitors[i]);if(area>areaBest){areaBest=area;controlMon=(int)i;}}
    if(controlMon>=0){auto r=monitors[controlMon].rect;SetWindowPos(w,nullptr,r.left+24,r.top+24,0,0,SWP_NOSIZE|SWP_NOZORDER);}
#ifdef SVR_EMBEDDED
    (void)show;
    embeddedReady();
#else
    ShowWindow(w,show);UpdateWindow(w);
#endif
    using Clock=std::chrono::steady_clock;auto next=Clock::now();bool wasRunning=false;MSG msg{};bool quit=false;
    // High-resolution waitable timer: pace video without busy-spinning or changing the system timer resolution.
    HANDLE pace=CreateWaitableTimerExW(nullptr,nullptr,0x00000002,TIMER_MODIFY_STATE|SYNCHRONIZE); // CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
    if(!pace)pace=CreateWaitableTimerW(nullptr,FALSE,nullptr);
    while(!quit){while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){if(msg.message==WM_QUIT){quit=true;break;}TranslateMessage(&msg);DispatchMessageW(&msg);}if(quit)break;
#ifdef SVR_EMBEDDED
        if(embeddedShouldStop()){SendMessageW(w,WM_CLOSE,0,0);break;}
        embeddedProcess();
#endif
        if(!running){wasRunning=false;MsgWaitForMultipleObjectsEx(0,nullptr,
#ifdef SVR_EMBEDDED
            100,
#else
            INFINITE,
#endif
            QS_ALLINPUT,MWMO_INPUTAVAILABLE);continue;}
        auto now=Clock::now();if(!wasRunning){lastStats=GetTickCount64();firstFrameAt=lastStats;retryAt=0;frames=0;captureWasLost=false;next=now;wasRunning=true;}
        if(now>=next){tick();auto period=std::chrono::microseconds(1000000/targetFps);next+=period;if(next<=Clock::now())next=Clock::now()+period;}
        if(!running)continue;
        auto rem=std::chrono::duration_cast<std::chrono::microseconds>(next-Clock::now()).count();if(rem<=0)continue;
        LARGE_INTEGER due{};due.QuadPart=-rem*10;
        if(pace&&SetWaitableTimer(pace,&due,0,nullptr,nullptr,FALSE))MsgWaitForMultipleObjectsEx(1,&pace,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
        else {DWORD ms=(DWORD)std::max<long long>(1,(rem+999)/1000);MsgWaitForMultipleObjectsEx(0,nullptr,ms,QS_ALLINPUT,MWMO_INPUTAVAILABLE);}
    }
    if(pace)CloseHandle(pace);for(auto&o:outputs)closeOutput(o);capture=Capture{};if(uiFont){DeleteObject(uiFont);uiFont=nullptr;}return 0;
}
#ifndef SVR_EMBEDDED
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int show){
    int argc=0;LPWSTR* argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(argv){for(int i=1;i<argc;++i)if(std::wstring_view(argv[i])==L"--simhub")bridgeLaunch=true;LocalFree(argv);}
    return runRouter(h,show);
}
#endif
