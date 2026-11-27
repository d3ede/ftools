#include "camera_native.hpp"
#include <windows.h>
#include <d3d9.h>
#include <MinHook.h>
#include <chrono>
#include <cstring>

namespace ftools::source {
namespace {
using Update=void (__thiscall*)(void*,IDirect3DDevice9*,float);
using Projection=HRESULT (__thiscall*)(void*,IDirect3DDevice9*);
using PickObjects=std::uintptr_t (__stdcall*)(void*,void*,std::uint32_t,void*,std::uint32_t,std::uint32_t,std::uint32_t,RECT,int,int);
using PickGround=int (__thiscall*)(void*,void*,RECT,int,int,void*,void*,void*,int);
using PickActors=std::uintptr_t (__stdcall*)(void*,void*,std::uint32_t,void*,std::uint32_t,std::uint32_t,RECT,int,int);
Update originalUpdate=nullptr;
Projection originalProjection=nullptr;
PickObjects originalPickObjects=nullptr;
PickGround originalPickGround=nullptr;
PickActors originalPickActors=nullptr;
ClientLayout::Camera binding{};
CameraController controller;
bool enabled=false,created=false,observedUpdate=false,observedProjection=false,fault=false;
DWORD thread=0;
CameraPoint rawEye{},writtenEye{};
bool eyeWritten=false,projectionWritten=false;
float rawOffset=0,writtenOffset=0;
thread_local unsigned pickDepth=0;
struct ErrorGuard {DWORD value=GetLastError();~ErrorGuard(){SetLastError(value);}};
template<class T> bool read(std::uint32_t at,T& value) noexcept {
    SIZE_T count=0;
    return at>=0x10000 && std::uint64_t(at)+sizeof(T)<=UINT32_MAX &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),&value,sizeof value,&count) && count==sizeof value;
}
template<class T> bool write(std::uint32_t at,const T& value) noexcept {
    SIZE_T count=0;
    return at>=0x10000 && std::uint64_t(at)+sizeof(T)<=UINT32_MAX &&
        WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),&value,sizeof value,&count) && count==sizeof value;
}
void restoreEye() noexcept {
    CameraPoint current{};
    if(eyeWritten && read(binding.object+4,current) && current==writtenEye)write(binding.object+4,rawEye);
    eyeWritten=false;
}
void restoreProjection() noexcept {
    float current=0;
    if(projectionWritten && read(binding.projection+9*4,current) && current==writtenOffset)write(binding.projection+9*4,rawOffset);
    projectionWritten=false;
}
bool playing(CameraPose& pose) noexcept {
    // The camera's +0xe8 flag controls heading follow. Both values are used by
    // ordinary gameplay; it is not a world-readiness or cinematic-state flag.
    return read(binding.player,pose.player) && read(binding.world,pose.world) && pose.player && pose.world;
}
void __fastcall updateHook(void* self,void*,IDirect3DDevice9* device,float factor) {
    const ErrorGuard error;
    const bool ours=GetCurrentThreadId()==thread && enabled && reinterpret_cast<std::uintptr_t>(self)==binding.object;
    if(ours)restoreEye();
    originalUpdate(self,device,factor);
    if(!ours)return;
    CameraPose pose;
    if(!playing(pose)){controller.reset();observedUpdate=false;return;}
    if(!read(binding.object+4,pose.eye) || !read(binding.object+0x90,pose.target) || !read(binding.object+0xfc,pose.zoom) || !validCameraPose(pose)) {
        controller.reset();observedUpdate=false;return;
    }
    const double now=std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    rawEye=pose.eye;writtenEye=controller.update(pose,now);
    eyeWritten=write(binding.object+4,writtenEye);
    observedUpdate=eyeWritten;fault|=!eyeWritten;
}
HRESULT __fastcall projectionHook(void* self,void*,IDirect3DDevice9* device) {
    const ErrorGuard error;
    const auto result=originalProjection(self,device);
    if(GetCurrentThreadId()!=thread || !enabled)return result;
    projectionWritten=observedProjection=false;
    CameraPose pose;
    if(!observedUpdate || !playing(pose))return result;
    if(FAILED(result) || !device){fault=true;return result;}
    std::array<float,16> projection{};
    if(!read(binding.projection,projection)){fault=true;return result;}
    rawOffset=projection[9];
    if(!offsetCameraProjection(projection,controller.shift)){fault=true;return result;}
    D3DMATRIX matrix{};std::memcpy(&matrix,projection.data(),sizeof matrix);
    if(FAILED(device->SetTransform(D3DTS_PROJECTION,&matrix))){fault=true;return result;}
    writtenOffset=projection[9];projectionWritten=write(binding.projection+9*4,writtenOffset);
    if(!projectionWritten) {
        projection[9]=rawOffset;std::memcpy(&matrix,projection.data(),sizeof matrix);device->SetTransform(D3DTS_PROJECTION,&matrix);fault=true;
    }
    observedProjection=projectionWritten;
    return result;
}
int pickY(void* view,RECT rect,int y) noexcept {
    if(GetCurrentThreadId()==thread && enabled && !pickDepth && projectionWritten &&
       reinterpret_cast<std::uintptr_t>(view)==binding.object+0x10)
        return cameraPickY(y,rect.bottom-rect.top,writtenOffset-rawOffset);
    return y;
}
struct Picking {Picking(){++pickDepth;}~Picking(){--pickDepth;}};
std::uintptr_t __stdcall pickObjectsHook(void* projection,void* view,std::uint32_t mask,void* ignore,
    std::uint32_t a,std::uint32_t b,std::uint32_t c,RECT rect,int x,int y) {
    const ErrorGuard error;y=pickY(view,rect,y);const Picking guard;
    return originalPickObjects(projection,view,mask,ignore,a,b,c,rect,x,y);
}
int __fastcall pickGroundHook(void* world,void*,void* out,RECT rect,int x,int y,void* projection,void* view,void* normal,int flags) {
    const ErrorGuard error;
    if(reinterpret_cast<std::uintptr_t>(projection)==binding.projection)y=pickY(view,rect,y);
    const Picking guard;
    return originalPickGround(world,out,rect,x,y,projection,view,normal,flags);
}
std::uintptr_t __stdcall pickActorsHook(void* projection,void* view,std::uint32_t mask,void* ignore,
    std::uint32_t a,std::uint32_t b,RECT rect,int x,int y) {
    const ErrorGuard error;
    if(reinterpret_cast<std::uintptr_t>(projection)==binding.projection)y=pickY(view,rect,y);
    const Picking guard;return originalPickActors(projection,view,mask,ignore,a,b,rect,x,y);
}
std::array<std::uint32_t,5> targets(){return {binding.update,binding.setupProjection,binding.pickObjects,binding.pickGround,binding.pickActors};}
}
CameraStatus updateNativeCamera(const ClientLayout& layout,bool wanted) noexcept {
    const ErrorGuard error;
    if(!wanted){stopNativeCamera();return CameraStatus::Off;}
    const auto& candidate=layout.camera;
    if(!candidate.object || !candidate.update || !candidate.setupProjection || !candidate.projection || !candidate.player || !candidate.world || !candidate.pickObjects || !candidate.pickGround || !candidate.pickActors) {
        stopNativeCamera();return CameraStatus::Unsupported;
    }
    if(created && binding!=candidate){stopNativeCamera();return CameraStatus::Unsupported;}
    if(!created) {
        const auto status=MH_Initialize();
        if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return CameraStatus::Error;
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&updateNativeCamera),&module))return CameraStatus::Error;
        binding=candidate;thread=GetCurrentThreadId();
        const std::array<void*,5> hooks={reinterpret_cast<void*>(&updateHook),reinterpret_cast<void*>(&projectionHook),reinterpret_cast<void*>(&pickObjectsHook),reinterpret_cast<void*>(&pickGroundHook),reinterpret_cast<void*>(&pickActorsHook)};
        const std::array<void**,5> originals={reinterpret_cast<void**>(&originalUpdate),reinterpret_cast<void**>(&originalProjection),reinterpret_cast<void**>(&originalPickObjects),reinterpret_cast<void**>(&originalPickGround),reinterpret_cast<void**>(&originalPickActors)};
        const auto addresses=targets();
        for(unsigned i=0;i<addresses.size();++i)if(MH_CreateHook(reinterpret_cast<void*>(addresses[i]),hooks[i],originals[i])!=MH_OK) {
            for(unsigned j=0;j<i;++j)MH_RemoveHook(reinterpret_cast<void*>(addresses[j]));return CameraStatus::Error;
        }
        created=true;
    }
    if(!enabled) {
        controller.reset();fault=observedUpdate=observedProjection=false;
        const auto addresses=targets();
        for(unsigned i=0;i<addresses.size();++i)if(MH_EnableHook(reinterpret_cast<void*>(addresses[i]))!=MH_OK) {
            for(unsigned j=0;j<i;++j)MH_DisableHook(reinterpret_cast<void*>(addresses[j]));return CameraStatus::Error;
        }
        enabled=true;
    }
    if(fault)return CameraStatus::Error;
    CameraPose pose;
    if(!playing(pose))return CameraStatus::Waiting;
    return observedUpdate && observedProjection ? CameraStatus::Active:CameraStatus::Initializing;
}
void stopNativeCamera() noexcept {
    const ErrorGuard error;
    if(!enabled)return;
    enabled=false;
    for(auto at:targets())MH_DisableHook(reinterpret_cast<void*>(at));
    restoreEye();restoreProjection();controller.reset();observedUpdate=observedProjection=fault=false;
}
}
