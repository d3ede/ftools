#include "presentation_hook.hpp"
#include <d3d9.h>
#include <cassert>
#include <iostream>

namespace {
int first(){return 7;}
int replacement(){return 11;}
}
int main(){
    std::array<void*,513> storage{};
    for(auto& method:storage) method=reinterpret_cast<void*>(&first);
    auto* methods=storage.data()+1;
    struct Object{void** table;} object{methods};
    ftools::PresentationTable hook;
    assert(!hook.prepare(nullptr,119) && !hook.prepare(&object,513));
    assert(hook.prepare(&object,134));
    assert(hook.replace(17,reinterpret_cast<void*>(&replacement)));
    assert(hook.replace(121,reinterpret_cast<void*>(&replacement)));
    assert(!hook.replace(134,reinterpret_cast<void*>(&replacement)));
    assert(hook.install() && object.table!=methods);
    using Call=int(*)();
    assert(reinterpret_cast<Call>(object.table[17])()==11);
    assert(reinterpret_cast<Call>(object.table[121])()==11);
    assert(reinterpret_cast<Call>(object.table[133])()==7);
    assert(reinterpret_cast<Call>(object.table[156])()==7);
    assert(object.table[-1]==methods[-1]);
    assert(reinterpret_cast<Call>(hook.original(17))()==7);
    hook.restore(); assert(object.table==methods);
    assert(hook.prepare(&object,119));
    auto other=storage;
    object.table=other.data()+1;
    assert(!hook.install()); // Do not overwrite a concurrent owner.
    hook.restore(); assert(object.table==other.data()+1);
    assert(hook.prepare(&object,119) && hook.install());
    object.table=methods;
    hook.restore(); assert(object.table==methods);
    WNDCLASSW cls{}; cls.lpfnWndProc=DefWindowProcW; cls.hInstance=GetModuleHandleW(nullptr); cls.lpszClassName=L"FTools.Presentation.Test";
    assert(RegisterClassW(&cls));
    const auto window=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,32,32,nullptr,nullptr,cls.hInstance,nullptr);
    assert(window);
    auto* d3d=Direct3DCreate9(D3D_SDK_VERSION); assert(d3d);
    D3DPRESENT_PARAMETERS pp{}; pp.Windowed=TRUE; pp.SwapEffect=D3DSWAPEFFECT_DISCARD; pp.hDeviceWindow=window;
    pp.BackBufferWidth=32;pp.BackBufferHeight=32;pp.BackBufferFormat=D3DFMT_UNKNOWN;
    IDirect3DDevice9* device=nullptr;
    assert(SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    ftools::PresentationTable native;
    assert(native.prepare(device,119) && native.install());
    IDirect3DSurface9* target=nullptr;
    assert(SUCCEEDED(device->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&target)));
    assert(SUCCEEDED(device->SetRenderTarget(0,target))); // exercises native private virtual methods
    assert(SUCCEEDED(device->BeginScene()) && SUCCEEDED(device->EndScene()));
    target->Release(); native.restore(); device->Release(); d3d->Release(); DestroyWindow(window);
    UnregisterClassW(cls.lpszClassName,cls.hInstance);
    std::cout<<"Per-device method forwarding, Ex slots, restoration and foreign ownership passed\n";
}
