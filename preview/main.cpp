#include <ftools/api.h>
#include "settings.hpp"
#include <windows.h>
#include <shellapi.h>
#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
struct Plugin {
    HMODULE module=nullptr;
    decltype(&FTools_Initialize) initialize=nullptr;
    decltype(&FTools_Render) render=nullptr;
    decltype(&FTools_BeforeReset) beforeReset=nullptr;
    decltype(&FTools_AfterReset) afterReset=nullptr;
    decltype(&FTools_SubmitSnapshot) submit=nullptr;
    decltype(&FTools_SubmitTelemetry) telemetry=nullptr;
    decltype(&FTools_SubmitGameplay) gameplay=nullptr;
    decltype(&FTools_ConnectSource) connectSource=nullptr;
    decltype(&FTools_DisconnectSource) disconnectSource=nullptr;
    decltype(&FTools_ControlSession) control=nullptr;
    decltype(&FTools_GetState) state=nullptr;
    decltype(&FTools_Shutdown) shutdown=nullptr;
    template<class T> void symbol(T& p,const char* name) {
        p=reinterpret_cast<T>(GetProcAddress(module,name));
        if(!p) throw std::runtime_error("Missing FTools DLL export");
    }
    void load(const std::filesystem::path& folder) {
        module=LoadLibraryExW((folder/L"FTools.dll").c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!module) throw std::runtime_error("Could not load FTools.dll");
        symbol(initialize,"FTools_Initialize"); symbol(render,"FTools_Render");
        symbol(beforeReset,"FTools_BeforeReset"); symbol(afterReset,"FTools_AfterReset");
        symbol(submit,"FTools_SubmitSnapshot"); symbol(state,"FTools_GetState");
        symbol(telemetry,"FTools_SubmitTelemetry");
        symbol(gameplay,"FTools_SubmitGameplay"); symbol(connectSource,"FTools_ConnectSource");
        symbol(disconnectSource,"FTools_DisconnectSource");
        symbol(control,"FTools_ControlSession");
        symbol(shutdown,"FTools_Shutdown");
    }
    ~Plugin() { if(shutdown) shutdown(); if(module) FreeLibrary(module); }
};
Plugin plugin;
IDirect3D9* d3d=nullptr;
IDirect3DDevice9* device=nullptr;
D3DPRESENT_PARAMETERS present{};
bool initialized=false, resizing=false;
unsigned resizeWidth=0,resizeHeight=0;

void require(bool condition,const char* message) { if(!condition) throw std::runtime_error(message); }
LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l) {
    if(m==WM_SIZE && w!=SIZE_MINIMIZED) { resizeWidth=LOWORD(l); resizeHeight=HIWORD(l); resizing=true; return 0; }
    if(m==WM_CLOSE) { DestroyWindow(h); return 0; }
    if(m==WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h,m,w,l);
}
void resetDevice(unsigned width,unsigned height) {
    if(!width || !height) return;
    if(initialized) plugin.beforeReset();
    present.BackBufferWidth=width; present.BackBufferHeight=height;
    auto result=device->Reset(&present);
    if(SUCCEEDED(result)) { resizing=false; if(initialized) plugin.afterReset(); }
}
struct Vertex { float x,y,z,rhw; DWORD color; };
void triangle(float ax,float ay,DWORD ac,float bx,float by,DWORD bc,float cx,float cy,DWORD cc) {
    Vertex v[]={{ax,ay,0,1,ac},{bx,by,0,1,bc},{cx,cy,0,1,cc}};
    device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,1,v,sizeof(Vertex));
}
void background() {
    float w=static_cast<float>(present.BackBufferWidth),h=static_cast<float>(present.BackBufferHeight);
    device->SetTexture(0,nullptr); device->SetVertexShader(nullptr); device->SetPixelShader(nullptr);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    device->SetRenderState(D3DRS_ZENABLE,FALSE); device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_LIGHTING,FALSE); device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    const DWORD sky=D3DCOLOR_XRGB(20,38,45),horizon=D3DCOLOR_XRGB(59,83,77),ground=D3DCOLOR_XRGB(17,34,29);
    triangle(0,0,sky,w,0,sky,w,h,horizon); triangle(0,0,sky,w,h,horizon,0,h,horizon);
    triangle(-w*.1f,h*.66f,D3DCOLOR_XRGB(32,62,55),w*.24f,h*.25f,D3DCOLOR_XRGB(39,67,62),w*.65f,h*.75f,ground);
    triangle(w*.32f,h*.7f,ground,w*.79f,h*.33f,D3DCOLOR_XRGB(33,58,52),w*1.2f,h*.75f,ground);
    triangle(0,h*.66f,ground,w,h*.66f,ground,w,h,D3DCOLOR_XRGB(31,51,37));
    triangle(0,h*.66f,ground,w,h,D3DCOLOR_XRGB(31,51,37),0,h,D3DCOLOR_XRGB(31,51,37));
}
void capture(const std::filesystem::path& path) {
    IDirect3DSurface9* target=nullptr;
    require(SUCCEEDED(device->GetRenderTarget(0,&target)),"Capture target failed");
    D3DSURFACE_DESC desc{}; target->GetDesc(&desc);
    IDirect3DSurface9* copy=nullptr;
    HRESULT hr=device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr);
    if(SUCCEEDED(hr)) hr=device->GetRenderTargetData(target,copy);
    target->Release();
    require(SUCCEEDED(hr),"Capture readback failed");
    D3DLOCKED_RECT locked{};
    require(SUCCEEDED(copy->LockRect(&locked,nullptr,D3DLOCK_READONLY)),"Capture lock failed");
    BITMAPFILEHEADER file{}; BITMAPINFOHEADER info{};
    file.bfType=0x4D42; file.bfOffBits=sizeof file+sizeof info;
    file.bfSize=file.bfOffBits+desc.Width*desc.Height*4;
    info.biSize=sizeof info; info.biWidth=static_cast<LONG>(desc.Width); info.biHeight=-static_cast<LONG>(desc.Height);
    info.biPlanes=1; info.biBitCount=32; info.biCompression=BI_RGB;
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out(path,std::ios::binary);
    out.write(reinterpret_cast<char*>(&file),sizeof file); out.write(reinterpret_cast<char*>(&info),sizeof info);
    for(unsigned y=0;y<desc.Height;++y) out.write(static_cast<const char*>(locked.pBits)+y*locked.Pitch,desc.Width*4);
    copy->UnlockRect(); copy->Release();
    require(static_cast<bool>(out),"Capture write failed");
}
void frame(const std::filesystem::path& screenshot={}) {
    if(resizing) resetDevice(resizeWidth,resizeHeight);
    auto cooperative=device->TestCooperativeLevel();
    if(cooperative==D3DERR_DEVICENOTRESET) resetDevice(present.BackBufferWidth,present.BackBufferHeight);
    if(cooperative==D3DERR_DEVICELOST) { Sleep(20); return; }
    device->Clear(0,nullptr,D3DCLEAR_TARGET,D3DCOLOR_XRGB(15,30,25),1,0);
    if(SUCCEEDED(device->BeginScene())) {
        background();
        DWORD before=0,after=0;
        device->GetRenderState(D3DRS_CULLMODE,&before);
        plugin.render();
        device->GetRenderState(D3DRS_CULLMODE,&after);
        require(before==after,"FTools leaked graphics state");
        device->EndScene();
        if(!screenshot.empty()) capture(screenshot);
    }
    device->Present(nullptr,nullptr,nullptr,nullptr);
}
void pump() {
    MSG msg{};
    while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
}
void settle(int frames=30) { for(int i=0;i<frames;++i) { pump(); frame(); Sleep(8); } }
void key(HWND window,UINT message,WPARAM code,LPARAM bits=0) { SendMessageW(window,message,code,bits); }
void resize(HWND window,int width,int height) {
    RECT r{0,0,width,height}; AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    SetWindowPos(window,nullptr,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);
    pump();
}
void smoke(HWND window,const std::filesystem::path& folder,const std::filesystem::path& settingsPath,const std::filesystem::path& assets) {
    require(plugin.state()&FTOOLS_STATE_MENU,"Preview menu should start open");
    require(SUCCEEDED(plugin.control(FTOOLS_SESSION_START)),"Farm start failed");
    require(plugin.state()&FTOOLS_STATE_FARM_RUNNING,"Farm did not start");
    settle(); frame(folder/L"menu.bmp");
    key(window,WM_KEYDOWN,VK_F10);
    require(!(plugin.state()&FTOOLS_STATE_MENU),"F10 did not close menu");
    key(window,WM_KEYDOWN,VK_F10,1LL<<30);
    require(!(plugin.state()&FTOOLS_STATE_MENU),"F10 auto-repeat toggled menu");
    key(window,WM_KEYUP,VK_F10);
    settle(); frame(folder/L"overlays.bmp");
    key(window,WM_SYSKEYDOWN,VK_F10); key(window,WM_SYSKEYUP,VK_F10);
    require(plugin.state()&FTOOLS_STATE_MENU,"F10 did not reopen menu");
    settle();
    for(auto size:std::array<std::array<int,2>,3>{{{960,640},{640,480},{384,320}}}) {
        resize(window,size[0],size[1]); settle();
        frame(folder/(std::to_wstring(size[0])+L"x"+std::to_wstring(size[1])+L".bmp"));
    }
    key(window,WM_KEYDOWN,VK_ESCAPE); key(window,WM_KEYUP,VK_ESCAPE);
    require(!(plugin.state()&FTOOLS_STATE_MENU),"Escape did not close menu");
    require(SUCCEEDED(plugin.control(FTOOLS_SESSION_PAUSE)),"Farm pause failed");
    require(plugin.state()&FTOOLS_STATE_FARM_PAUSED,"Farm did not pause");
    require(SUCCEEDED(plugin.control(FTOOLS_SESSION_RESUME)),"Farm resume failed");
    require(SUCCEEDED(plugin.control(FTOOLS_SESSION_STOP)),"Farm stop failed");
    require(!(plugin.state()&(FTOOLS_STATE_FARM_RUNNING|FTOOLS_STATE_FARM_PAUSED)),"Farm did not stop");
    // Exercise shutdown/reload and production data isolation using the same DLL.
    plugin.shutdown(); initialized=false;
    FToolsInit init{sizeof init,FTOOLS_ABI_VERSION,window,device,settingsPath.c_str(),0,assets.empty() ? nullptr : assets.c_str()};
    require(SUCCEEDED(plugin.initialize(&init)),"Production initialization failed"); initialized=true;
    require(!(plugin.state()&(FTOOLS_STATE_PREVIEW|FTOOLS_STATE_DATA|FTOOLS_STATE_MENU)),"Production state includes preview data");
    FToolsSnapshot snapshot{sizeof snapshot,FTOOLS_ABI_VERSION,1000,200,20,.5,10,2,400,123456789,.12};
    require(SUCCEEDED(plugin.submit(&snapshot)),"Valid push snapshot rejected");
    snapshot.damage=-1;
    require(plugin.submit(&snapshot)==E_INVALIDARG,"Invalid push snapshot accepted");
    snapshot.damage=1000;
    FToolsTelemetry telemetry{sizeof telemetry,FTOOLS_ABI_VERSION,snapshot,3,10000,2,FTOOLS_TELEMETRY_CAPABILITIES};
    require(SUCCEEDED(plugin.telemetry(&telemetry)),"Extended telemetry rejected");
    require(SUCCEEDED(plugin.control(FTOOLS_SESSION_START)),"Production farm start failed");
    telemetry.experienceToNextLevel=-2;
    require(plugin.telemetry(&telemetry)==E_INVALIDARG,"Invalid remaining XP accepted");
    telemetry.experienceToNextLevel=10000; telemetry.capabilities=FTOOLS_HAS_KILLS;
    require(SUCCEEDED(plugin.telemetry(&telemetry)),"Partial-capability telemetry rejected");
    telemetry.capabilities=0x80000000u;
    require(plugin.telemetry(&telemetry)==E_INVALIDARG,"Unknown telemetry capability accepted");
    FToolsGameplayTelemetry details{};
    details.size=sizeof details; details.abiVersion=FTOOLS_ABI_VERSION;
    details.base=telemetry; details.base.capabilities=FTOOLS_DETAIL_CAPABILITIES;
    details.incomingDamage=35; details.incomingHits=3; details.dodges=2; details.blocks=1; details.incomingAttempts=5;
    details.lootCount=1; details.loot[0]={42,2,"Item"};
    require(SUCCEEDED(plugin.gameplay(&details)),"Gameplay telemetry rejected");
    details.blocks=4;
    require(plugin.gameplay(&details)==E_INVALIDARG,"Impossible block count accepted");
    details.blocks=1; details.lootCount=129;
    require(plugin.gameplay(&details)==E_INVALIDARG,"Oversized loot accepted");
    FToolsSourceOptions source{sizeof source,FTOOLS_ABI_VERSION,GetCurrentProcessId(),0};
    require(FAILED(plugin.connectSource(&source)),"Unsupported executable accepted as source");
    require(plugin.state()&FTOOLS_STATE_SOURCE_ERROR,"Source error state missing");
    plugin.disconnectSource();
    require(plugin.state()&FTOOLS_STATE_DATA,"Submitted data missing");
    key(window,WM_KEYDOWN,VK_F10); key(window,WM_KEYUP,VK_F10);
    resize(window,1280,800); settle(); frame(folder/L"production.bmp");
    plugin.shutdown(); initialized=false;
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int show) {
    int result=0;
    HWND window=nullptr;
    try {
        SetProcessDPIAware();
        wchar_t exe[32768]{}; GetModuleFileNameW(nullptr,exe,32768);
        auto folder=std::filesystem::path(exe).parent_path();
        auto settingsPath=folder/L"preview"/L"settings.ini";
        auto captures=folder/L"preview"/L"captures";
        std::filesystem::path gameAssets;
        bool testing=false,russian=false; int width=1440,height=900; DWORD sourcePid=0;
        int argc=0; auto args=CommandLineToArgvW(GetCommandLineW(),&argc);
        for(int i=1;i<argc;++i) {
            std::wstring arg=args[i];
            if(arg==L"--smoke") testing=true;
            else if(arg==L"--ru") russian=true;
            else if(arg==L"--source-pid" && i+1<argc) {
                wchar_t* end=nullptr; sourcePid=std::wcstoul(args[++i],&end,10);
                require(sourcePid && end && !*end,"Invalid source PID");
            }
            else if(arg==L"--settings" && i+1<argc) settingsPath=args[++i];
            else if(arg==L"--captures" && i+1<argc) captures=args[++i];
            else if(arg==L"--game-assets" && i+1<argc) gameAssets=args[++i];
            else if(arg==L"--width" && i+1<argc) width=std::clamp(_wtoi(args[++i]),320,3840);
            else if(arg==L"--height" && i+1<argc) height=std::clamp(_wtoi(args[++i]),240,2160);
        }
        LocalFree(args);
        // This is developer-local state beside the isolated preview settings,
        // never a machine-specific portable default or a bundled game image.
        const auto assetPreference=settingsPath.parent_path()/L"game-assets.path";
        if(gameAssets.empty()) {
            std::ifstream saved(assetPreference,std::ios::binary);
            std::string line;
            if(std::getline(saved,line) && line.size()<32768)
                gameAssets=std::filesystem::path(std::u8string(reinterpret_cast<const char8_t*>(line.data()),line.size()));
        } else {
            std::filesystem::create_directories(assetPreference.parent_path());
            std::ofstream saved(assetPreference,std::ios::binary|std::ios::trunc);
            const auto utf8=std::filesystem::absolute(gameAssets).u8string();
            saved.write(reinterpret_cast<const char*>(utf8.data()),utf8.size());
        }
        if(testing || russian) {
            auto settings=ftools::loadSettings(settingsPath);
            settings.language=russian ? ftools::Language::Russian : ftools::Language::English;
            require(ftools::saveSettings(settingsPath,settings),"Preview settings preparation failed");
        }
        WNDCLASSEXW cls{}; cls.cbSize=sizeof cls; cls.lpfnWndProc=windowProc; cls.hInstance=instance;
        cls.lpszClassName=L"FToolsPreview"; cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);
        require(RegisterClassExW(&cls)!=0,"Preview window class failed");
        RECT r{0,0,width,height}; AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
        window=CreateWindowExW(0,cls.lpszClassName,L"FTools",WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);
        require(window!=nullptr,"Preview window failed");
        d3d=Direct3DCreate9(D3D_SDK_VERSION); require(d3d!=nullptr,"Direct3D 9 unavailable");
        present.Windowed=TRUE; present.SwapEffect=D3DSWAPEFFECT_DISCARD;
        present.BackBufferFormat=D3DFMT_A8R8G8B8; present.BackBufferWidth=width; present.BackBufferHeight=height;
        present.PresentationInterval=D3DPRESENT_INTERVAL_ONE;
        auto hr=d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_HARDWARE_VERTEXPROCESSING,&present,&device);
        if(FAILED(hr)) hr=d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&present,&device);
        require(SUCCEEDED(hr),"Direct3D 9 device failed");
        plugin.load(folder);
        require(!testing || !sourcePid,"Live collection cannot be combined with smoke fixtures");
        FToolsInit init{sizeof init,FTOOLS_ABI_VERSION,window,device,settingsPath.c_str(),sourcePid ? 0u : FTOOLS_PREVIEW,gameAssets.empty() ? nullptr : gameAssets.c_str()};
        require(SUCCEEDED(plugin.initialize(&init)),"FTools initialization failed"); initialized=true;
        if(sourcePid) {
            FToolsSourceOptions source{sizeof source,FTOOLS_ABI_VERSION,sourcePid,0};
            require(SUCCEEDED(plugin.connectSource(&source)),"Game source connection failed");
        }
        ShowWindow(window,show); UpdateWindow(window);
        if(testing) smoke(window,captures,settingsPath,gameAssets);
        else {
            MSG msg{};
            while(msg.message!=WM_QUIT) {
                if(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
                else if(IsIconic(window)) Sleep(40);
                else frame();
            }
        }
    } catch(const std::exception& error) {
        std::ofstream log("build/preview-error.log",std::ios::app); log<<error.what()<<'\n';
        OutputDebugStringA(error.what()); result=1;
    }
    if(initialized && plugin.shutdown) { plugin.shutdown(); initialized=false; }
    if(device) { device->Release(); device=nullptr; }
    if(d3d) { d3d->Release(); d3d=nullptr; }
    if(window && IsWindow(window)) DestroyWindow(window);
    return result;
}
