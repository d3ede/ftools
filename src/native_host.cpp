#include <ftools/game_host.h>
#include "sources/client_source.hpp"
#include "presentation_hook.hpp"
#include "startup_readiness.hpp"
#include "world_boundary.hpp"
#include "world_pass.hpp"
#include "shop_tint.hpp"
#include "game_skin_host.hpp"
#include <MinHook.h>
#include <commctrl.h>
#include <array>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <cstring>
#if defined(_MSC_VER) && !defined(__clang__)
#include <intrin.h>
#endif

namespace {
using Present = HRESULT (WINAPI*)(IDirect3DDevice9*,const RECT*,const RECT*,HWND,const RGNDATA*);
using ChainPresent = HRESULT (WINAPI*)(IDirect3DSwapChain9*,const RECT*,const RECT*,HWND,const RGNDATA*,DWORD);
using Reset = HRESULT (WINAPI*)(IDirect3DDevice9*,D3DPRESENT_PARAMETERS*);
using PresentEx = HRESULT (WINAPI*)(IDirect3DDevice9Ex*,const RECT*,const RECT*,HWND,const RGNDATA*,DWORD);
using ResetEx = HRESULT (WINAPI*)(IDirect3DDevice9Ex*,D3DPRESENT_PARAMETERS*,D3DDISPLAYMODEEX*);
Present presentOriginal = nullptr;
ChainPresent chainOriginal = nullptr;
Reset resetOriginal = nullptr;
std::array<void*,3> targets{};
std::size_t created = 0;
std::atomic<bool> installed{false}, stopping{false};
std::atomic<DWORD> result{static_cast<DWORD>(E_PENDING)};
HANDLE ready = nullptr, stopped = nullptr;
IDirect3DDevice9* mainDevice = nullptr;
IDirect3DSwapChain9* mainChain = nullptr;
ftools::PresentationTable deviceTable,chainTable;
std::atomic<HWND> mainWindow{nullptr};
std::atomic<bool> runtimeReady{false}, attempted{false};
UINT stopMessage = 0;
thread_local bool insidePresent = false;
thread_local bool insideWorld = false;
std::atomic<bool> worldWanted{false};
std::atomic<bool> shopTintWanted{false};
std::atomic<bool> skinWanted{false};
std::atomic<DWORD> worldThread{0};
ftools::WorldPass worldPass;
SRWLOCK administration = SRWLOCK_INIT;
constexpr UINT_PTR SubclassId = 0x46544853;
LRESULT CALLBACK hostWindowProc(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
bool installPresentation(IDirect3DDevice9*);
bool installDevicePresentation(IDirect3DDevice9*);
bool disableHost();
struct Diagnostics {
    std::filesystem::path path;
    std::atomic<bool> active{false};
    ULONGLONG last=0;
    std::atomic<ULONGLONG> frames{0}, rendered{0}, entries{0}, nested{0};
    std::atomic<std::uintptr_t> actualDevice{0}, expectedDevice{0};
    SRWLOCK lock=SRWLOCK_INIT;
    void initialize() {
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&FTools_AttachToGame),&module)) return;
        wchar_t file[32768]{};
        if(!GetModuleFileNameW(module,file,32768)) return;
        const auto directory=std::filesystem::path(file).parent_path();
        std::error_code error;
        const bool requested=std::filesystem::is_regular_file(directory/L"FTools-host-diagnostics.enable",error);
        active=false;
        AcquireSRWLockExclusive(&lock);
        path=requested ? directory/L"FTools-host-diagnostics.json" : std::filesystem::path{};
        last=0; frames=0; rendered=0; entries=0; nested=0;
        ReleaseSRWLockExclusive(&lock);
        active=requested;
    }
    void write(const char* stage,HRESULT status) noexcept {
        if(!active.load(std::memory_order_relaxed)) return;
        if(!TryAcquireSRWLockExclusive(&lock)) return;
        const auto time=GetTickCount64();
        if(last && time-last<1000) { ReleaseSRWLockExclusive(&lock); return; }
        last=time;
        try {
            std::ofstream output(path,std::ios::binary|std::ios::trunc);
            output<<"{\"stage\":\""<<stage<<"\",\"hresult\":"<<static_cast<DWORD>(status)
                <<",\"frames\":"<<frames.load()<<",\"rendered\":"<<rendered.load()<<",\"entries\":"<<entries.load()
                <<",\"nested\":"<<nested.load()<<",\"device\":"<<actualDevice.load()<<",\"expectedDevice\":"<<expectedDevice.load()
                <<",\"state\":"<<(GetWindowThreadProcessId(mainWindow.load(),nullptr)==GetCurrentThreadId() ? FTools_GetState() : 0)
                <<",\"window\":"<<reinterpret_cast<std::uintptr_t>(mainWindow.load())
                <<",\"thread\":"<<GetCurrentThreadId()<<"}\n";
        } catch(...) {}
        ReleaseSRWLockExclusive(&lock);
    }
} diagnostics;

void shutdownOnWindowThread() {
    worldWanted=false;shopTintWanted=false;skinWanted=false;worldPass.frame();
    chainTable.restore(); deviceTable.restore();
    if(runtimeReady) { FTools_Shutdown(); runtimeReady = false; }
    const auto window=mainWindow.load();
    if(window && IsWindow(window)) RemoveWindowSubclass(window,hostWindowProc,SubclassId);
    if(mainDevice) { mainDevice->Release(); mainDevice = nullptr; }
    if(mainChain) { mainChain->Release(); mainChain = nullptr; }
    SetEvent(stopped);
}
LRESULT CALLBACK hostWindowProc(HWND hwnd,UINT message,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR) {
    if(message == stopMessage || message == WM_NCDESTROY) {
        stopping = true;
        shutdownOnWindowThread();
        RemoveWindowSubclass(hwnd,hostWindowProc,SubclassId);
        if(message == stopMessage) return 0;
    }
    return DefSubclassProc(hwnd,message,w,l);
}
bool initialize(IDirect3DDevice9* device) {
    if(attempted || stopping.load()) return runtimeReady;
    D3DDEVICE_CREATION_PARAMETERS params{};
    if(FAILED(device->GetCreationParameters(&params)) || !params.hFocusWindow) return false;
    DWORD pid = 0;
    if(GetWindowThreadProcessId(params.hFocusWindow,&pid) != GetCurrentThreadId() || pid != GetCurrentProcessId()) return false;
    RECT client{};
    if(!GetClientRect(params.hFocusWindow,&client) || client.right < 128 || client.bottom < 128) return false;
    attempted = true;
    mainWindow = params.hFocusWindow;
    worldThread=GetCurrentThreadId();
    mainDevice = device; device->AddRef();
    diagnostics.expectedDevice=reinterpret_cast<std::uintptr_t>(device);
    wchar_t executable[32768]{};
    GetModuleFileNameW(nullptr,executable,32768);
    const auto assets = std::filesystem::path(executable).parent_path();
    FToolsInit init{sizeof init,FTOOLS_ABI_VERSION,mainWindow.load(),device,nullptr,0,assets.c_str()};
    auto status = FTools_Initialize(&init);
    if(SUCCEEDED(status)) {
        runtimeReady = true;
        FToolsSourceOptions source{sizeof source,FTOOLS_ABI_VERSION,GetCurrentProcessId(),FTOOLS_SOURCE_EVENTS};
        status = FTools_ConnectSource(&source);
    }
    if(SUCCEEDED(status) && !SetWindowSubclass(mainWindow.load(),hostWindowProc,SubclassId,0)) status = E_FAIL;
    if(SUCCEEDED(status) && (!installPresentation(device) || !disableHost())) status=E_FAIL;
    if(FAILED(status)) shutdownOnWindowThread();
    result = static_cast<DWORD>(status);
    SetEvent(ready);
    return SUCCEEDED(status);
}
class Surfaces {
public:
    HRESULT result=E_PENDING;
    const char* operation="caps";
    explicit Surfaces(IDirect3DDevice9* value) : device(value) {
        D3DCAPS9 caps{};
        if(FAILED(result=device->GetDeviceCaps(&caps))) return;
        count = std::clamp<UINT>(caps.NumSimultaneousRTs,1,4);
        for(UINT i=0;i<count;++i) {
            constexpr std::array names{"target-0","target-1","target-2","target-3"};
            operation=names[i];
            const auto status = result=device->GetRenderTarget(i,&targets[i]);
            if(FAILED(status) && (i==0 || status!=D3DERR_NOTFOUND)) return;
        }
        operation="depth";
        const auto status = result=device->GetDepthStencilSurface(&depth);
        if(FAILED(status) && status!=D3DERR_NOTFOUND) return;
        operation="viewport";
        if(FAILED(result=device->GetViewport(&viewport))) return;
        operation="state-block";
        if(FAILED(result=device->CreateStateBlock(D3DSBT_ALL,&state))) return;
        valid = true;
    }
    ~Surfaces() {
        if(changed) {
            if(state) state->Apply();
            device->SetRenderTarget(0,targets[0]);
            for(UINT i=1;i<count;++i) device->SetRenderTarget(i,targets[i]);
            device->SetDepthStencilSurface(depth);
            device->SetViewport(&viewport);
        }
        if(state) state->Release();
        if(depth) depth->Release();
        for(auto* surface:targets) if(surface) surface->Release();
    }
    bool use(IDirect3DSurface9* target) {
        if(!valid) return false;
        changed = true;
        operation="set-secondary";
        for(UINT i=1;i<count;++i) if(FAILED(result=device->SetRenderTarget(i,nullptr))) return false;
        operation="set-depth";
        if(FAILED(result=device->SetDepthStencilSurface(nullptr))) return false;
        operation="set-primary";
        return SUCCEEDED(result=device->SetRenderTarget(0,target));
    }
private:
    IDirect3DDevice9* device;
    std::array<IDirect3DSurface9*,4> targets{};
    IDirect3DSurface9* depth = nullptr;
    IDirect3DStateBlock9* state = nullptr;
    D3DVIEWPORT9 viewport{};
    UINT count = 0;
    bool valid = false, changed = false;
};
void frame(IDirect3DDevice9* device,IDirect3DSwapChain9* chain,DWORD flags) {
    if(diagnostics.active.load(std::memory_order_relaxed)) { ++diagnostics.frames; diagnostics.actualDevice=reinterpret_cast<std::uintptr_t>(device); }
    const auto window=mainWindow.load();
    if(window && GetWindowThreadProcessId(window,nullptr)!=GetCurrentThreadId()) { diagnostics.write("thread",S_FALSE); return; }
    if(stopping.load()) {
        if(mainDevice == device) shutdownOnWindowThread();
        return;
    }
    if(flags & D3DPRESENT_DONOTWAIT) return;
    if(!runtimeReady && !initialize(device)) return;
    if(device != mainDevice) { diagnostics.write("device",S_FALSE); return; }
    const auto cooperative=device->TestCooperativeLevel();
    if(FAILED(cooperative)) { diagnostics.write("cooperative",cooperative); return; }
    IDirect3DSurface9* backbuffer = nullptr;
    const auto got = chain ? chain->GetBackBuffer(0,D3DBACKBUFFER_TYPE_MONO,&backbuffer) :
        device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&backbuffer);
    if(FAILED(got)) { diagnostics.write("backbuffer",got); return; }
    Surfaces surfaces(device);
    if(!surfaces.use(backbuffer)) diagnostics.write(surfaces.operation,surfaces.result);
    else if(const auto begin=device->BeginScene(); FAILED(begin)) diagnostics.write("begin",begin);
    else {
        FTools_Render();
        device->EndScene();
        if(diagnostics.active.load(std::memory_order_relaxed)) ++diagnostics.rendered;
        diagnostics.write("rendered",S_OK);
    }
    backbuffer->Release();
    shopTintWanted.store(ftools::visitedShopTintWanted(),std::memory_order_relaxed);
    skinWanted.store(ftools::gameSkinWanted(),std::memory_order_relaxed);
    worldWanted.store(ftools::worldBoundaryWanted(),std::memory_order_relaxed);worldPass.frame();
}
HRESULT WINAPI presentHook(IDirect3DDevice9* device,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty) {
    if(diagnostics.active.load(std::memory_order_relaxed)) ++diagnostics.entries;
    if(insidePresent) { if(diagnostics.active.load(std::memory_order_relaxed)) ++diagnostics.nested; diagnostics.write("nested-device",S_FALSE); return presentOriginal(device,src,dst,window,dirty); }
    insidePresent = true;
    try { frame(device,nullptr,0); } catch(...) { result = static_cast<DWORD>(E_FAIL); }
    const auto status = presentOriginal(device,src,dst,window,dirty);
    insidePresent = false;
    return status;
}
HRESULT WINAPI chainHook(IDirect3DSwapChain9* chain,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty,DWORD flags) {
    if(diagnostics.active.load(std::memory_order_relaxed)) ++diagnostics.entries;
    if(insidePresent) { if(diagnostics.active.load(std::memory_order_relaxed)) ++diagnostics.nested; diagnostics.write("nested-chain",S_FALSE); return chainOriginal(chain,src,dst,window,dirty,flags); }
    insidePresent = true;
    IDirect3DDevice9* device = nullptr;
    if(SUCCEEDED(chain->GetDevice(&device))) {
        try { frame(device,chain,flags); } catch(...) { result = static_cast<DWORD>(E_FAIL); }
        device->Release();
    }
    const auto status = chainOriginal(chain,src,dst,window,dirty,flags);
    insidePresent = false;
    return status;
}
HRESULT WINAPI resetHook(IDirect3DDevice9* device,D3DPRESENT_PARAMETERS* params) {
    const auto window=mainWindow.load();
    const bool ours = runtimeReady && window && GetWindowThreadProcessId(window,nullptr)==GetCurrentThreadId() && device == mainDevice;
    if(ours) FTools_BeforeReset();
    const auto status = resetOriginal(device,params);
    if(ours && SUCCEEDED(status)) FTools_AfterReset();
    return status;
}
HRESULT WINAPI devicePresent(IDirect3DDevice9* device,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty) {
    const auto forward=reinterpret_cast<Present>(deviceTable.original(17));
    if(insidePresent) return forward(device,src,dst,window,dirty);
    insidePresent=true;
    try { frame(device,nullptr,0); } catch(...) { result=static_cast<DWORD>(E_FAIL); }
    const auto status=forward(device,src,dst,window,dirty);
    insidePresent=false; return status;
}
HRESULT WINAPI swapPresent(IDirect3DSwapChain9* chain,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty,DWORD flags) {
    const auto forward=reinterpret_cast<ChainPresent>(chainTable.original(3));
    if(insidePresent) return forward(chain,src,dst,window,dirty,flags);
    insidePresent=true;
    IDirect3DDevice9* device=nullptr;
    if(SUCCEEDED(chain->GetDevice(&device))) {
        try { frame(device,chain,flags); } catch(...) { result=static_cast<DWORD>(E_FAIL); }
        device->Release();
    }
    const auto status=forward(chain,src,dst,window,dirty,flags);
    insidePresent=false; return status;
}
HRESULT WINAPI deviceReset(IDirect3DDevice9* device,D3DPRESENT_PARAMETERS* params) {
    const auto forward=reinterpret_cast<Reset>(deviceTable.original(16));
    chainTable.restore(); deviceTable.restore();
    if(mainChain) { mainChain->Release(); mainChain=nullptr; }
    FTools_BeforeReset();
    const auto status=forward(device,params);
    if(SUCCEEDED(status)) {
        if(installPresentation(device)) FTools_AfterReset();
        else { stopping=true; shutdownOnWindowThread(); }
    } else if(!installDevicePresentation(device)) { stopping=true; shutdownOnWindowThread(); }
    return status;
}
HRESULT WINAPI devicePresentEx(IDirect3DDevice9Ex* device,const RECT* src,const RECT* dst,HWND window,const RGNDATA* dirty,DWORD flags) {
    const auto forward=reinterpret_cast<PresentEx>(deviceTable.original(121));
    if(insidePresent) return forward(device,src,dst,window,dirty,flags);
    insidePresent=true;
    try { frame(device,nullptr,flags); } catch(...) { result=static_cast<DWORD>(E_FAIL); }
    const auto status=forward(device,src,dst,window,dirty,flags);
    insidePresent=false; return status;
}
HRESULT WINAPI deviceResetEx(IDirect3DDevice9Ex* device,D3DPRESENT_PARAMETERS* params,D3DDISPLAYMODEEX* mode) {
    const auto forward=reinterpret_cast<ResetEx>(deviceTable.original(132));
    chainTable.restore(); deviceTable.restore();
    if(mainChain) { mainChain->Release(); mainChain=nullptr; }
    FTools_BeforeReset();
    const auto status=forward(device,params,mode);
    if(SUCCEEDED(status)) {
        if(installPresentation(device)) FTools_AfterReset();
        else { stopping=true; shutdownOnWindowThread(); }
    } else if(!installDevicePresentation(device)) { stopping=true; shutdownOnWindowThread(); }
    return status;
}
bool trackWorld() {
    return worldWanted.load(std::memory_order_relaxed) && !insidePresent && !insideWorld && GetCurrentThreadId()==worldThread.load(std::memory_order_relaxed);
}
bool trackSkin() {
    return skinWanted.load(std::memory_order_relaxed) && !insidePresent && !insideWorld && GetCurrentThreadId()==worldThread.load(std::memory_order_relaxed);
}
void worldTransition(IDirect3DDevice9* device) {
    if(!trackWorld() || !worldPass.candidate())return;
    const auto error=GetLastError();D3DMATRIX projection{};++worldPass.attempts;
    insideWorld=true;
    if(SUCCEEDED(device->GetTransform(D3DTS_PROJECTION,&projection)))worldPass.handled=ftools::renderNativeWorldBoundary(device,projection);
    insideWorld=false;SetLastError(error);
}
HRESULT WINAPI worldBegin(IDirect3DDevice9* device) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*);const auto result=reinterpret_cast<Call>(deviceTable.original(41))(device);
    if(SUCCEEDED(result) && trackWorld()) {
        worldPass.begin();D3DMATRIX projection{};std::array<float,16> values{};DWORD depth=0,writes=0;
        if(SUCCEEDED(device->GetTransform(D3DTS_PROJECTION,&projection))){std::memcpy(values.data(),&projection,sizeof projection);worldPass.perspective=ftools::perspectiveProjection(values);}
        worldPass.depth=SUCCEEDED(device->GetRenderState(D3DRS_ZENABLE,&depth)) && depth!=D3DZB_FALSE;
        worldPass.writes=SUCCEEDED(device->GetRenderState(D3DRS_ZWRITEENABLE,&writes)) && writes!=0;
        DWORD fvf=0;worldPass.pretransformed=SUCCEEDED(device->GetFVF(&fvf)) && (fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;
    }
    return result;
}
HRESULT WINAPI worldEnd(IDirect3DDevice9* device) {
    // The preceding opaque draws already populated depth. Translucent world effects
    // can leave depth writes off, which does not prevent the boundary's depth test.
    if(trackWorld() && worldPass.perspective && worldPass.depth && !worldPass.pretransformed)worldTransition(device);
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*);const auto result=reinterpret_cast<Call>(deviceTable.original(42))(device);if(SUCCEEDED(result) && trackWorld())worldPass.end();return result;
}
HRESULT WINAPI worldClear(IDirect3DDevice9* device,DWORD count,const D3DRECT* rects,DWORD flags,D3DCOLOR color,float z,DWORD stencil) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,DWORD,const D3DRECT*,DWORD,D3DCOLOR,float,DWORD);
    if(trackWorld() && (flags&D3DCLEAR_ZBUFFER) && !(flags&D3DCLEAR_TARGET))worldTransition(device);
    const auto result=reinterpret_cast<Call>(deviceTable.original(43))(device,count,rects,flags,color,z,stencil);
    if(SUCCEEDED(result) && trackWorld())worldPass.clear((flags&D3DCLEAR_TARGET)!=0,(flags&D3DCLEAR_ZBUFFER)!=0);return result;
}
HRESULT WINAPI worldTransform(IDirect3DDevice9* device,D3DTRANSFORMSTATETYPE type,const D3DMATRIX* matrix) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE,const D3DMATRIX*);std::array<float,16> values{};
    const bool observe=type==D3DTS_PROJECTION && matrix && trackWorld();if(observe){std::memcpy(values.data(),matrix,sizeof *matrix);if(ftools::orthographicProjection(values))worldTransition(device);}
    const auto result=reinterpret_cast<Call>(deviceTable.original(44))(device,type,matrix);
    if(SUCCEEDED(result) && observe)worldPass.perspective=ftools::perspectiveProjection(values);return result;
}
HRESULT WINAPI worldState(IDirect3DDevice9* device,D3DRENDERSTATETYPE state,DWORD value) {
    if(state==D3DRS_ZENABLE && value==D3DZB_FALSE && trackWorld())worldTransition(device);
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DRENDERSTATETYPE,DWORD);const auto result=reinterpret_cast<Call>(deviceTable.original(57))(device,state,value);
    if(SUCCEEDED(result) && trackWorld()){if(state==D3DRS_ZENABLE)worldPass.depth=value!=D3DZB_FALSE;else if(state==D3DRS_ZWRITEENABLE)worldPass.writes=value!=0;}return result;
}
HRESULT WINAPI worldTarget(IDirect3DDevice9* device,DWORD index,IDirect3DSurface9* target) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,DWORD,IDirect3DSurface9*);
    if(index==0 && trackWorld() && worldPass.candidate()) {IDirect3DSurface9* current=nullptr;if(SUCCEEDED(device->GetRenderTarget(0,&current))){if(current!=target)worldTransition(device);current->Release();}}
    return reinterpret_cast<Call>(deviceTable.original(37))(device,index,target);
}
HRESULT WINAPI worldDepth(IDirect3DDevice9* device,IDirect3DSurface9* depth) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,IDirect3DSurface9*);
    if(trackWorld() && worldPass.candidate()) {IDirect3DSurface9* current=nullptr;if(SUCCEEDED(device->GetDepthStencilSurface(&current))){if(current!=depth)worldTransition(device);current->Release();}}
    return reinterpret_cast<Call>(deviceTable.original(39))(device,depth);
}
HRESULT WINAPI worldFvf(IDirect3DDevice9* device,DWORD fvf) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,DWORD);if(trackWorld() && (fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW)worldTransition(device);
    const auto result=reinterpret_cast<Call>(deviceTable.original(89))(device,fvf);
    if(SUCCEEDED(result) && trackWorld())worldPass.pretransformed=(fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW;return result;
}
#if defined(_MSC_VER) && !defined(__clang__)
#pragma optimize("y", off)
#endif
HRESULT WINAPI worldPrimitive(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT start,UINT count) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT);
    bool tint=false;
    if(shopTintWanted.load(std::memory_order_relaxed) && type==D3DPT_TRIANGLELIST && start==0 &&
       !insidePresent && !insideWorld && GetCurrentThreadId()==worldThread.load(std::memory_order_relaxed)) {
#if defined(_MSC_VER) && !defined(__clang__)
        const auto callerFrame=*(static_cast<const std::uintptr_t*>(_AddressOfReturnAddress())-1);
        const auto returnAddress=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
        const auto callerFrame=*static_cast<const std::uintptr_t*>(__builtin_frame_address(0));
        const auto returnAddress=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
        ftools::source::ShopDrawOrigin origin{returnAddress,callerFrame};
        // The game's 2D font explicitly uses pretransformed, colored,
        // textured vertices. Skip proxy-chain lookup for ordinary geometry.
        DWORD fvf=0;
        if(SUCCEEDED(device->GetFVF(&fvf)) && fvf==(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1)) {
            const auto* stack=reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
            origin.exceptionHead=reinterpret_cast<std::uintptr_t>(stack->ExceptionList);
            origin.stackLimit=reinterpret_cast<std::uintptr_t>(stack->StackLimit);
            origin.stackBase=reinterpret_cast<std::uintptr_t>(stack->StackBase);
            origin.primitiveCount=count;
        }
        tint=ftools::isVisitedShopDraw(origin);
    }
    const unsigned skinVertices=count<=128 ? (type==D3DPT_TRIANGLELIST ? count*3:type==D3DPT_TRIANGLESTRIP ? count+2:type==D3DPT_LINESTRIP ? count+1:type==D3DPT_LINELIST ? count*2:0):0;
    const ftools::GameSkinDraw skin(device,trackSkin(),nullptr,skinVertices,0,start);
    const auto draw=reinterpret_cast<Call>(deviceTable.original(81));
    HRESULT result;
    if(tint) {
        const ftools::ShopNameTint color(device);
        result=draw(device,type,start,count);
    } else result=draw(device,type,start,count);
    if(SUCCEEDED(result) && trackWorld()) worldPass.drawn();
    return result;
}
#if defined(_MSC_VER) && !defined(__clang__)
#pragma optimize("", on)
#endif
HRESULT WINAPI worldIndexed(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,INT base,UINT min,UINT vertices,UINT start,UINT count) {
    const auto first=std::int64_t(base)+min;
    const bool valid=first>=0 && first<=UINT_MAX && vertices<=384;
    const ftools::GameSkinDraw skin(device,trackSkin(),nullptr,valid ? vertices:0,0,valid ? unsigned(first):0);
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,INT,UINT,UINT,UINT,UINT);const auto result=reinterpret_cast<Call>(deviceTable.original(82))(device,type,base,min,vertices,start,count);
    if(SUCCEEDED(result) && trackWorld())worldPass.drawn();return result;
}
HRESULT WINAPI worldPrimitiveUp(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT count,const void* vertices,UINT stride) {
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,const void*,UINT);
    const unsigned skinVertices=count<=128 ? (type==D3DPT_TRIANGLELIST ? count*3:type==D3DPT_TRIANGLESTRIP ? count+2:type==D3DPT_LINESTRIP ? count+1:type==D3DPT_LINELIST ? count*2:0):0;
    const ftools::GameSkinDraw skin(device,trackSkin(),vertices,skinVertices,stride);
    const auto result=reinterpret_cast<Call>(deviceTable.original(83))(device,type,count,skin.vertices(vertices),stride);
    if(SUCCEEDED(result) && trackWorld())worldPass.drawn();return result;
}
HRESULT WINAPI worldIndexedUp(IDirect3DDevice9* device,D3DPRIMITIVETYPE type,UINT min,UINT vertices,UINT count,const void* indices,D3DFORMAT format,const void* data,UINT stride) {
    const ftools::GameSkinDraw skin(device,trackSkin(),data,min ? 0:vertices,stride);
    using Call=HRESULT(WINAPI*)(IDirect3DDevice9*,D3DPRIMITIVETYPE,UINT,UINT,UINT,const void*,D3DFORMAT,const void*,UINT);const auto result=reinterpret_cast<Call>(deviceTable.original(84))(device,type,min,vertices,count,indices,format,skin.vertices(data),stride);
    if(SUCCEEDED(result) && trackWorld())worldPass.drawn();return result;
}
bool installDevicePresentation(IDirect3DDevice9* device) {
    IDirect3DDevice9Ex* extended=nullptr;
    const bool isEx=SUCCEEDED(device->QueryInterface(__uuidof(IDirect3DDevice9Ex),reinterpret_cast<void**>(&extended)));
    const bool same=!isEx || static_cast<IDirect3DDevice9*>(extended)==device;
    if(extended) extended->Release();
    if(!same || !deviceTable.prepare(device,isEx ? 134 : 119)) return false;
    deviceTable.replace(17,reinterpret_cast<void*>(&devicePresent));
    deviceTable.replace(16,reinterpret_cast<void*>(&deviceReset));
    deviceTable.replace(37,reinterpret_cast<void*>(&worldTarget));deviceTable.replace(39,reinterpret_cast<void*>(&worldDepth));
    deviceTable.replace(41,reinterpret_cast<void*>(&worldBegin));deviceTable.replace(42,reinterpret_cast<void*>(&worldEnd));
    deviceTable.replace(43,reinterpret_cast<void*>(&worldClear));deviceTable.replace(44,reinterpret_cast<void*>(&worldTransform));
    deviceTable.replace(57,reinterpret_cast<void*>(&worldState));deviceTable.replace(89,reinterpret_cast<void*>(&worldFvf));
    deviceTable.replace(81,reinterpret_cast<void*>(&worldPrimitive));deviceTable.replace(82,reinterpret_cast<void*>(&worldIndexed));
    deviceTable.replace(83,reinterpret_cast<void*>(&worldPrimitiveUp));deviceTable.replace(84,reinterpret_cast<void*>(&worldIndexedUp));
    if(isEx) {
        deviceTable.replace(121,reinterpret_cast<void*>(&devicePresentEx));
        deviceTable.replace(132,reinterpret_cast<void*>(&deviceResetEx));
    }
    return deviceTable.install();
}
bool installPresentation(IDirect3DDevice9* device) {
    if(!installDevicePresentation(device)) return false;
    if(FAILED(device->GetSwapChain(0,&mainChain))) return false;
    IDirect3DSwapChain9Ex* extendedChain=nullptr;
    const bool chainEx=SUCCEEDED(mainChain->QueryInterface(__uuidof(IDirect3DSwapChain9Ex),reinterpret_cast<void**>(&extendedChain)));
    const bool sameChain=!chainEx || static_cast<IDirect3DSwapChain9*>(extendedChain)==mainChain;
    if(extendedChain) extendedChain->Release();
    if(!sameChain || !chainTable.prepare(mainChain,chainEx ? 13 : 10)) return false;
    chainTable.replace(3,reinterpret_cast<void*>(&swapPresent));
    return chainTable.install();
}
bool nativeTargets(std::array<void*,3>& output) {
    wchar_t system[32768]{};
    if(!GetSystemDirectoryW(system,32768)) return false;
    const auto path = std::filesystem::path(system)/L"d3d9.dll";
    // Resolve the actual system runtime, never a game-directory graphics proxy.
    const auto library = LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!library) return false;
    using Create = IDirect3D9* (WINAPI*)(UINT);
    const auto create = reinterpret_cast<Create>(GetProcAddress(library,"Direct3DCreate9"));
    auto* d3d = create ? create(D3D_SDK_VERSION) : nullptr;
    if(!d3d) return false;
    const wchar_t* name = L"FTools.Native.TargetProbe";
    WNDCLASSW wc{}; wc.lpfnWndProc = DefWindowProcW; wc.hInstance = GetModuleHandleW(nullptr); wc.lpszClassName = name;
    RegisterClassW(&wc);
    const auto window = CreateWindowExW(0,name,L"",WS_POPUP,0,0,16,16,nullptr,nullptr,wc.hInstance,nullptr);
    IDirect3DDevice9* device = nullptr;
    D3DPRESENT_PARAMETERS pp{}; pp.Windowed=TRUE; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=window;
    pp.BackBufferWidth=16; pp.BackBufferHeight=16; pp.BackBufferFormat=D3DFMT_UNKNOWN;
    pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    const auto status = window ? d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,
        D3DCREATE_SOFTWARE_VERTEXPROCESSING|D3DCREATE_MULTITHREADED|D3DCREATE_FPU_PRESERVE|D3DCREATE_NOWINDOWCHANGES,&pp,&device) : E_FAIL;
    bool ok = false;
    if(SUCCEEDED(status)) {
        const auto table = *reinterpret_cast<void***>(device);
        IDirect3DSwapChain9* chain = nullptr;
        if(SUCCEEDED(device->GetSwapChain(0,&chain))) {
            output = {table[17],table[16],(*reinterpret_cast<void***>(chain))[3]};
            ok = true; chain->Release();
        }
        device->Release();
    }
    if(window) DestroyWindow(window);
    UnregisterClassW(name,wc.hInstance);
    d3d->Release();
    // Keep the target runtime loaded while disabled hook trampolines can exist.
    return ok;
}
bool disableHost() {
    bool ok = true;
    for(std::size_t i=0;i<created;++i) {
        const auto status = MH_DisableHook(targets[i]);
        if(status!=MH_OK && status!=MH_ERROR_DISABLED) ok=false;
    }
    return ok;
}
}
DWORD WINAPI FTools_AttachToGame(void* reserved) {
    if(reserved) return static_cast<DWORD>(E_INVALIDARG);
    AcquireSRWLockExclusive(&administration);
    if(installed.load()) { ReleaseSRWLockExclusive(&administration); return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED); }
    ftools::source::Reader guard;
    if(guard.connect(GetCurrentProcessId()) != ftools::source::Status::Ok) {
        ReleaseSRWLockExclusive(&administration); return static_cast<DWORD>(E_ACCESSDENIED);
    }
    ftools::source::Sample startup;
    if(!ftools::startupReady(guard.poll(startup),startup)) {
        ReleaseSRWLockExclusive(&administration); return HRESULT_FROM_WIN32(ERROR_NOT_READY);
    }
    diagnostics.initialize();
    HMODULE pin = nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&FTools_AttachToGame),&pin)) { ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    std::array<void*,3> actual{};
    if(!nativeTargets(actual) || (created && (actual!=targets || created!=targets.size()))) { ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    const auto init = MH_Initialize();
    if(init!=MH_OK && init!=MH_ERROR_ALREADY_INITIALIZED) { ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    if(!created) {
        targets = actual;
        const std::array<void*,3> detours{reinterpret_cast<void*>(&presentHook),reinterpret_cast<void*>(&resetHook),reinterpret_cast<void*>(&chainHook)};
        const std::array<void**,3> originals{reinterpret_cast<void**>(&presentOriginal),reinterpret_cast<void**>(&resetOriginal),reinterpret_cast<void**>(&chainOriginal)};
        for(std::size_t i=0;i<targets.size();++i) {
            if(MH_CreateHook(targets[i],detours[i],originals[i])!=MH_OK) { disableHost(); ReleaseSRWLockExclusive(&administration); return E_FAIL; }
            ++created;
        }
    }
    if(!ready) ready=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!stopped) stopped=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!ready || !stopped) { ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    ResetEvent(ready); ResetEvent(stopped);
    stopping=false; attempted=false; result=static_cast<DWORD>(E_PENDING);
    stopMessage=RegisterWindowMessageW(L"FTools.Native.Stop.v1");
    for(auto target:targets) if(MH_QueueEnableHook(target)!=MH_OK) { disableHost(); ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    installed=true;
    if(MH_ApplyQueued()!=MH_OK) { installed=false; disableHost(); ReleaseSRWLockExclusive(&administration); return E_FAIL; }
    ReleaseSRWLockExclusive(&administration);
    if(WaitForSingleObject(ready,10000)!=WAIT_OBJECT_0) { FTools_DetachFromGame(nullptr); return HRESULT_FROM_WIN32(ERROR_TIMEOUT); }
    return result;
}
DWORD WINAPI FTools_DetachFromGame(void* reserved) {
    if(reserved) return static_cast<DWORD>(E_INVALIDARG);
    AcquireSRWLockExclusive(&administration);
    if(!installed.load()) { ReleaseSRWLockExclusive(&administration); return S_OK; }
    stopping=true;
    const auto window=mainWindow.load();
    if(runtimeReady && window && IsWindow(window)) {
        DWORD_PTR ignored=0;
        if(!SendMessageTimeoutW(window,stopMessage,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,10000,&ignored)) {
            ReleaseSRWLockExclusive(&administration); return HRESULT_FROM_WIN32(ERROR_TIMEOUT);
        }
    }
    const bool ok=disableHost();
    installed=false;
    ReleaseSRWLockExclusive(&administration);
    return ok ? S_OK : E_FAIL;
}
