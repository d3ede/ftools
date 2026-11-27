#include "camera.hpp"
#include "settings.hpp"
#include "sources/camera_native.hpp"
#include <windows.h>
#include <d3d9.h>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
using namespace ftools;
using namespace ftools::source;
namespace {
bool close(float a,float b){return std::abs(a-b)<.00005f;}
CameraPose pose{{0,6,-8},{0,0,0},6,1,2};
void math() {
    CameraController a,b;
    auto p=pose;a.update(p,1);b.update(p,1);
    for(int i=1;i<=30;++i)a.update(p,1+i/30.);
    for(int i=1;i<=144;++i)b.update(p,1+i/144.);
    assert(close(a.shift,b.shift) && a.shift>.17f);
    p.eye={0,1.2f,-1.6f};auto eye=a.update(p,2.01);
    assert(close(cameraDistance(eye,p.target),2)); // immediate contraction
    p.eye=pose.eye;eye=a.update(p,2.02);
    assert(cameraDistance(eye,p.target)>2 && cameraDistance(eye,p.target)<10);
    assert(close(eye[1]/eye[2],p.eye[1]/p.eye[2])); // unchanged pitch
    b=a;
    for(int i=1;i<=30;++i)a.update(p,2.02+i/30.);
    for(int i=1;i<=144;++i)b.update(p,2.02+i/144.);
    assert(close(a.radius,b.radius));
    p.zoom=7;eye=a.update(p,3.03);assert(close(cameraDistance(eye,p.target),10));
    p.eye={0,0.3f,-.4f};a.update(p,3.04);
    for(int i=1;i<=60;++i)a.update(p,3.04+i/60.);
    assert(a.shift<.001f);
    p.eye={0,10,0};for(int i=1;i<=60;++i)a.update(p,4.04+i/60.);assert(a.shift<.001f);
    p=pose;p.world=4;a.update(p,5.05);assert(close(a.radius,10) && a.shift<.03f);
    p.eye={0,0.6f,-.8f};a.update(p,5.06);p=pose;a.update(p,6);assert(close(a.radius,10));
    p.eye[0]=std::numeric_limits<float>::quiet_NaN();a.update(p,6.1);assert(!a.ready);
    auto projection=std::array<float,16>{1.2f,0,0,0,0,2,0,0,0,0,1.01f,1,0,0,-.5f,0};
    auto shifted=projection;assert(offsetCameraProjection(shifted,.18f));
    for(unsigned i=0;i<16;++i)assert(i==9 ? close(shifted[i],-.18f):shifted[i]==projection[i]);
    for(int height:{480,1080,2160})for(int y:{50,240,400}) {
        const int rendered=y+static_cast<int>(std::lround(.09f*height));
        assert(std::abs(cameraPickY(rendered,height,-.18f)-y)<=1);
    }
    shifted[15]=1;const auto before=shifted;assert(!offsetCameraProjection(shifted,.18f) && shifted==before);
    assert(cameraPickY(123,0,-.18f)==123);
}
template<class T> std::uint32_t address(T* p){return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));}
std::array<std::byte,0x110> camera{};
std::array<float,16> matrix{};
std::uint32_t player=1,world=2;
unsigned updates=0,projections=0,objectCalls=0,groundCalls=0;
int pickedX=0,pickedY=0;
bool expectRestore=false;
D3DMATRIX deviceMatrix{};
HRESULT WINAPI transform(IDirect3DDevice9*,D3DTRANSFORMSTATETYPE type,const D3DMATRIX* value) {
    assert(type==D3DTS_PROJECTION);deviceMatrix=*value;return S_OK;
}
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
NOINLINE void __fastcall nativeUpdate(void* self,void*,IDirect3DDevice9* device,float factor) {
    assert(self==camera.data() && device && factor==15);
    if(expectRestore){CameraPoint current;std::memcpy(&current,camera.data()+4,sizeof current);assert(current==pose.eye);}
    ++updates;std::memcpy(camera.data()+4,&pose.eye,sizeof pose.eye);
    std::memcpy(camera.data()+0x90,&pose.target,sizeof pose.target);std::memcpy(camera.data()+0xfc,&pose.zoom,4);
}
NOINLINE HRESULT __fastcall nativeProjection(void* self,void*,IDirect3DDevice9* device) {
    assert(self==camera.data());++projections;
    matrix={1.2f,0,0,0,0,2,0,0,0,0,1.01f,1,0,0,-.5f,0};
    D3DMATRIX m;std::memcpy(&m,matrix.data(),sizeof m);return device->SetTransform(D3DTS_PROJECTION,&m);
}
NOINLINE std::uintptr_t __stdcall objects(void* p,void* view,std::uint32_t mask,void* ignore,
    std::uint32_t a,std::uint32_t b,std::uint32_t c,RECT r,int x,int y) {
    assert(p==matrix.data() && view && mask==52 && ignore==camera.data() && a==3 && b==4 && c==5 && r.bottom==1080);
    pickedX=x;pickedY=y;++objectCalls;return 0x12345678;
}
NOINLINE int __fastcall ground(void* self,void*,void* out,RECT r,int x,int y,void* p,void* view,void* normal,int flags) {
    assert(self==camera.data() && out==&world && r.bottom==1080 && p==matrix.data() && view && normal==&player && flags==1);
    pickedX=x;pickedY=y;++groundCalls;return 42;
}
NOINLINE std::uintptr_t __stdcall actors(void* p,void* view,std::uint32_t mask,void* ignore,
    std::uint32_t a,std::uint32_t b,RECT r,int x,int y) {
    assert(p==matrix.data() && view && mask==52 && ignore==camera.data() && a==3 && b==4 && r.bottom==1080);
    pickedX=x;pickedY=y;return 0x87654321;
}
void native() {
    // The supported client sets its follow-heading flag to one on foot.
    // This is a normal world camera, not a loading/cinematic state.
    const std::uint32_t followHeading=1;std::memcpy(camera.data()+0xe8,&followHeading,4);
    std::array<void*,45> vtable{};vtable[44]=reinterpret_cast<void*>(&transform);
    auto* methods=vtable.data();auto* device=reinterpret_cast<IDirect3DDevice9*>(&methods);
    ClientLayout l;l.camera={address(camera.data()),address(&nativeUpdate),address(&nativeProjection),address(matrix.data()),address(&player),address(&world),address(&objects),address(&ground),address(&actors)};
    using U=void (__thiscall*)(void*,IDirect3DDevice9*,float);
    using P=HRESULT (__thiscall*)(void*,IDirect3DDevice9*);
    using G=int (__thiscall*)(void*,void*,RECT,int,int,void*,void*,void*,int);
    auto volatile update=reinterpret_cast<U>(static_cast<std::uintptr_t>(address(&nativeUpdate)));
    auto volatile projection=reinterpret_cast<P>(static_cast<std::uintptr_t>(address(&nativeProjection)));
    auto volatile pick=&objects;auto volatile pickGround=reinterpret_cast<G>(static_cast<std::uintptr_t>(address(&ground)));
    auto volatile pickActors=&actors;
    const RECT rect{0,0,1920,1080};
    assert(updateNativeCamera(l,false)==CameraStatus::Off);
    assert(updateNativeCamera({},true)==CameraStatus::Unsupported);
    assert(updateNativeCamera(l,true)==CameraStatus::Initializing);
    SetLastError(123);update(camera.data(),device,15);assert(GetLastError()==123);
    assert(projection(camera.data(),device)==S_OK);
    assert(matrix[9]<0 && deviceMatrix._32==matrix[9]);
    assert(updateNativeCamera(l,true)==CameraStatus::Active);
    const int expected=cameraPickY(600,1080,matrix[9]);
    assert(pick(matrix.data(),camera.data()+16,52,camera.data(),3,4,5,rect,900,600)==0x12345678);
    assert(pickedX==900 && pickedY==expected && objectCalls==1);
    assert(pickGround(camera.data(),&world,rect,900,600,matrix.data(),camera.data()+16,&player,1)==42);
    assert(pickedY==expected && groundCalls==1);
    assert(pickActors(matrix.data(),camera.data()+16,52,camera.data(),3,4,rect,900,600)==0x87654321 && pickedY==expected);
    pick(matrix.data(),camera.data()+32,52,camera.data(),3,4,5,rect,900,600);assert(pickedY==600);
    expectRestore=true;update(camera.data(),device,15);expectRestore=false;
    projection(camera.data(),device);assert(projections==2 && matrix[9]>-.18f); // no accumulated offset
    for(std::uint32_t follow:{0u,1u}) {
        std::memcpy(camera.data()+0xe8,&follow,4);update(camera.data(),device,15);projection(camera.data(),device);
        assert(updateNativeCamera(l,true)==CameraStatus::Active && matrix[9]<0);
    }
    stopNativeCamera();CameraPoint eye{};std::memcpy(&eye,camera.data()+4,sizeof eye);assert(eye==pose.eye && matrix[9]==0);
    projection(camera.data(),device);assert(matrix[9]==0);
    assert(updateNativeCamera(l,true)==CameraStatus::Initializing);
    world=0;update(camera.data(),device,15);projection(camera.data(),device);
    assert(matrix[9]==0 && updateNativeCamera(l,true)==CameraStatus::Waiting);
    world=2;update(camera.data(),device,15);projection(camera.data(),device);assert(matrix[9]<0);
    auto changed=l;changed.camera.object+=4;assert(updateNativeCamera(changed,true)==CameraStatus::Unsupported && matrix[9]==0);
    assert(updates==6);stopNativeCamera();
}
void settings(const char* root) {
    const auto file=std::filesystem::path(root)/"settings.ini";
    Settings s;assert(!s.alternativeCamera);s.language=Language::Russian;s.alternativeCamera=true;
    assert(saveSettings(file,s));auto saved=loadSettings(file);assert(saved.alternativeCamera && saved.language==Language::Russian);
    for(auto value:{"0","1","2","-1","garbage"}) {
        {std::ofstream out(file);out<<"language=ru\nalternativeCamera="<<value<<'\n';}
        saved=loadSettings(file);assert(saved.alternativeCamera==(std::string_view(value)=="1") && saved.language==Language::Russian);
    }
}
}
int main(int argc,char** argv){assert(argc==2);math();native();settings(argv[1]);std::cout<<"Camera math, recovery bounds, picking, native hooks, restoration and settings passed\n";}
