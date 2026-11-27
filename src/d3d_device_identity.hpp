#pragma once
#include <d3d9.h>
#include <array>
#include <cstdint>
namespace ftools {
// A proxy and its native device have different COM identities. Resource private
// data passes through ordinary wrappers and identifies their shared back buffer
// without changing pixels, render targets or device state.
inline bool sharedD3dBackBuffer(IDirect3DDevice9* a,IDirect3DDevice9* b) {
    if(!a || !b)return false;
    if(a==b)return true;
    IDirect3DSurface9 *first=nullptr,*second=nullptr;
    const auto one=a->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&first);
    const auto two=b->GetBackBuffer(0,0,D3DBACKBUFFER_TYPE_MONO,&second);
    bool same=false;
    if(SUCCEEDED(one) && SUCCEEDED(two) && first && second) {
        constexpr GUID key={0x44e1b5f1,0xe18d,0x41c5,{0x92,0x11,0x94,0x31,0x8c,0xd4,0x2f,0xd2}};
        const std::array<std::uintptr_t,2> marker={reinterpret_cast<std::uintptr_t>(a),reinterpret_cast<std::uintptr_t>(b)};
        if(SUCCEEDED(first->SetPrivateData(key,marker.data(),sizeof marker,0))) {
            std::array<std::uintptr_t,2> found{};DWORD size=sizeof found;
            same=SUCCEEDED(second->GetPrivateData(key,found.data(),&size)) && size==sizeof found && found==marker;
            first->FreePrivateData(key);
        }
    }
    if(first)first->Release();if(second)second->Release();
    return same;
}
}
