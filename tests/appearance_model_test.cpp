#include "sources/appearance_model.hpp"
#include "sources/appearance_weapon.hpp"
#include "d3d_device_identity.hpp"
#include <windows.h>
#include <d3d9.h>
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ftools;
using namespace ftools::source;
template<class T> std::uint32_t addr(T* p){return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));}
template<class T> void put(std::byte* data,unsigned offset,const T& value){std::memcpy(data+offset,&value,sizeof value);}
template<class T> T get(const void* data,unsigned offset){T v;std::memcpy(&v,static_cast<const std::byte*>(data)+offset,sizeof v);return v;}
struct LocalMemory:Memory {bool read(std::uint32_t at,std::span<std::byte> output)const noexcept override {SIZE_T n=0;return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(at),output.data(),output.size(),&n)&&n==output.size();}};
struct SurfaceProxy {
 std::array<void*,17> methods{};void** table=methods.data();IDirect3DSurface9* real=nullptr;
 struct Object {void** table;SurfaceProxy* owner;} object{methods.data(),this};
 static HRESULT WINAPI set(Object* p,REFGUID key,const void* data,DWORD size,DWORD flags){return p->owner->real->SetPrivateData(key,data,size,flags);}
 static HRESULT WINAPI get(Object* p,REFGUID key,void* data,DWORD* size){return p->owner->real->GetPrivateData(key,data,size);}
 static HRESULT WINAPI free(Object* p,REFGUID key){return p->owner->real->FreePrivateData(key);}
 static ULONG WINAPI release(Object* p){return p->owner->real->Release();}
 SurfaceProxy(){methods[2]=reinterpret_cast<void*>(&release);methods[4]=reinterpret_cast<void*>(&set);methods[5]=reinterpret_cast<void*>(&get);methods[6]=reinterpret_cast<void*>(&free);}
};
struct DeviceProxy {
 std::array<void*,119> methods{};IDirect3DDevice9* real;SurfaceProxy surface;
 struct Object {void** table;DeviceProxy* owner;} object{methods.data(),this};
 IDirect3DDevice9* get(){return reinterpret_cast<IDirect3DDevice9*>(&object);}
 static ULONG WINAPI add(Object* p){return p->owner->real->AddRef();}
 static ULONG WINAPI release(Object* p){return p->owner->real->Release();}
 static HRESULT WINAPI back(Object* p,UINT chain,UINT index,D3DBACKBUFFER_TYPE type,IDirect3DSurface9** out){
  auto& s=p->owner->surface;const auto result=p->owner->real->GetBackBuffer(chain,index,type,&s.real);
  *out=SUCCEEDED(result) ? reinterpret_cast<IDirect3DSurface9*>(&s.object):nullptr;return result;
 }
 static HRESULT WINAPI viewport(Object* p,D3DVIEWPORT9* out){return p->owner->real->GetViewport(out);}
 static HRESULT WINAPI state(Object* p,D3DRENDERSTATETYPE type,DWORD value){return p->owner->real->SetRenderState(type,value);}
 static HRESULT WINAPI transform(Object* p,D3DTRANSFORMSTATETYPE type,const D3DMATRIX* matrix){return p->owner->real->SetTransform(type,matrix);}
 static HRESULT WINAPI clear(Object* p,DWORD count,const D3DRECT* rects,DWORD flags,D3DCOLOR color,float z,DWORD stencil){return p->owner->real->Clear(count,rects,flags,color,z,stencil);}
 explicit DeviceProxy(IDirect3DDevice9* d):real(d){
  methods[1]=reinterpret_cast<void*>(&add);methods[2]=reinterpret_cast<void*>(&release);methods[18]=reinterpret_cast<void*>(&back);
  methods[48]=reinterpret_cast<void*>(&viewport);methods[57]=reinterpret_cast<void*>(&state);methods[44]=reinterpret_cast<void*>(&transform);methods[43]=reinterpret_cast<void*>(&clear);
 }
};
std::array<std::uint32_t,32> methods{};
std::array<std::byte,0x154> skeleton{};
struct Model {std::uint32_t table=addr(methods.data()),reserved=0,type=2;std::array<std::byte,0xf4> padding{};std::uint32_t bone=addr(skeleton.data());};
static_assert(offsetof(Model,bone)==0x100);
unsigned grips=0;
void __thiscall parent(void*,int part,int index){assert(part==10&&index==2);++grips;}
unsigned created=0,destroyed=0,built=0,frames=0,draws=0;std::uint32_t lastHat=0;bool initialized=false;
unsigned lastAnimation=UINT_MAX;
std::string lastWeapon;
#ifdef _MSC_VER
__declspec(noinline)
#else
__attribute__((noinline))
#endif
int __thiscall loadWeapon(void*,const char* file,int part){assert(part==10);lastWeapon=file;return 1;}
using LoadWeapon=int (__thiscall*)(void*,const char*,int);
LoadWeapon volatile weaponMesh=&loadWeapon;
void __thiscall weaponName(void*,char* file,unsigned kind,unsigned id){assert(kind==4 && (id==2 || id==AppearanceCrossbowItem));std::strcpy(file,"Model/preview-weapon.o3d");}
std::byte* realPlayer=nullptr;std::array<std::byte,128> globals{};
void __thiscall destroy(void* p,unsigned flag){assert(flag==1);++destroyed;delete static_cast<Model*>(p);}
void* __thiscall create(void*,IDirect3DDevice9*,unsigned type,unsigned id,bool own){assert(type==5&&(id==11||id==12)&&own);++created;return new Model;}
void __thiscall motion(void*,void* model,unsigned type,unsigned id,unsigned animation){assert(model&&type==5&&(id==11||id==12)&&(animation==0 || animation==AppearanceCrossbowStand));lastAnimation=animation;}
void __thiscall build(void* actor,int,int,int,void* model,bool force){
 assert(actor!=realPlayer && get<std::uint32_t>(actor,0x178)==addr(model) && !force);
 assert(get<std::uint32_t>(actor,0x1378)==0 && get<std::uint32_t>(actor,0xa20)==0);
 ++built;lastHat=get<std::uint32_t>(actor,0xa30+26*12);
 if(get<std::uint32_t>(actor,0xa30+10*12)!=UINT32_MAX)weaponMesh(model,"Model/real-weapon.o3d",10);
 // Preview-only attached models must be released along with the preview.
 put(static_cast<std::byte*>(actor),0x12ac,addr(new Model));++created;
 put(static_cast<std::byte*>(actor),0x12b4,addr(new Model));++created;
}
void __thiscall restore(void*,IDirect3DDevice9*){}
void __thiscall frame(void*,unsigned start,float speed,bool loop){assert(!start&&speed>0&&!loop);++frames;}
void __thiscall initialize(void* p){std::memset(p,0,0x38);initialized=true;}
void __thiscall draw(void*,void* context,void*,void* actor,void* control,void* settings,unsigned app){
 assert(actor!=realPlayer && initialized && app!=0x259 && app!=0x25b);++draws;
 auto* d=reinterpret_cast<IDirect3DDevice9*>(get<std::uint32_t>(context,0x1c));D3DVIEWPORT9 viewport{};assert(SUCCEEDED(d->GetViewport(&viewport)));
 assert(viewport.Width==get<unsigned>(control,0x28)&&viewport.Height==get<unsigned>(control,0x2c));
 assert(get<float>(settings,0x28)==-.6f);globals.fill(std::byte{0x55});
 d->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
 D3DMATRIX dirty{};dirty._11=123;d->SetTransform(D3DTS_VIEW,&dirty);
 assert(SUCCEEDED(d->Clear(0,nullptr,D3DCLEAR_TARGET,0xff123456,1,0)));
}
int main(){
 HINSTANCE module=GetModuleHandleW(nullptr);WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=module;wc.lpszClassName=L"FToolsAppearanceModelFixture";RegisterClassW(&wc);
 HWND window=CreateWindowW(wc.lpszClassName,L"",WS_POPUP,0,0,320,240,nullptr,nullptr,module,nullptr);assert(window);
 auto* d3d=Direct3DCreate9(D3D_SDK_VERSION);assert(d3d);D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;pp.BackBufferWidth=320;pp.BackBufferHeight=240;pp.BackBufferFormat=D3DFMT_A8R8G8B8;pp.EnableAutoDepthStencil=TRUE;pp.AutoDepthStencilFormat=D3DFMT_D16;
 IDirect3DDevice9* device=nullptr;assert(SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
 methods[0]=addr(&destroy);methods[0x54/4]=addr(&frame);methods[0x58/4]=addr(&restore);
 LocalMemory memory;ClientLayout layout;std::array<std::byte,0x1400> player{};realPlayer=player.data();std::uint32_t self=addr(player.data()),nativeDevice=addr(device);
 put(skeleton.data(),0x44,unsigned{3});put(skeleton.data(),0x150,unsigned{2});layout.appearancePose.parent=addr(&parent);
 layout.player=addr(&self);put(player.data(),0x170,std::uint32_t{5});put(player.data(),0x320,std::uint32_t{11});put(player.data(),0x16c,std::uint32_t{1});
 std::array<std::uint32_t,33> indices;indices.fill(UINT32_MAX);indices[27]=0;
 std::array<std::byte,200> record{};put(record.data(),8,std::uint32_t{1});
 const std::array<std::uint32_t,4> inventory={addr(indices.data()),1,33,addr(record.data())};put(player.data(),0xa20,inventory);
 Model liveModel,liveWings,liveCape;put(player.data(),0x178,addr(&liveModel));put(player.data(),0x12ac,addr(&liveWings));put(player.data(),0x12b4,addr(&liveCape));
 std::array<std::uint32_t,12> looks;looks.fill(UINT32_MAX);put(player.data(),0x127c,looks);
 std::array<std::byte,0x300> property{};put(property.data(),0,std::uint32_t{2});std::memcpy(property.data()+4,"Hat",4);put(property.data(),0xa8,std::uint32_t{26});
 std::array<std::uint32_t,3> table={0,0,addr(property.data())};std::uint32_t tablePointer=addr(table.data()),count=table.size();layout.items=addr(&tablePointer);layout.itemCount=addr(&count);
 std::array<std::byte,16> camera{};auto& api=layout.appearancePreview;api={addr(&create),addr(&motion),addr(&draw),addr(&initialize),1,1,addr(&nativeDevice),addr(globals.data()),addr(camera.data())};layout.appearanceBuild=addr(&build);
 AppearanceOptions options;options.items[3]=2; // Preview works while world overrides are disabled.
 AppearancePreviewStatus status;AppearanceModel preview;const auto original=player;const auto originalGlobals=globals;
 D3DMATRIX view{};view._11=view._22=view._33=view._44=1;device->SetTransform(D3DTS_VIEW,&view);device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
 IDirect3DSurface9* back=nullptr;device->GetRenderTarget(0,&back);D3DVIEWPORT9 before{};device->GetViewport(&before);
 assert(SUCCEEDED(device->BeginScene()));auto* texture=preview.render(memory,layout,device,options,220,210,0,status);
 assert(texture&&status==AppearancePreviewStatus::Ready&&built==1&&draws==1&&lastHat==2&&created==3&&!destroyed);
 assert(player==original && globals==originalGlobals);
 assert(SUCCEEDED(device->EndScene()));
 IDirect3DSurface9 *rendered=nullptr,*readback=nullptr;assert(SUCCEEDED(texture->GetSurfaceLevel(0,&rendered)));
 assert(SUCCEEDED(device->CreateOffscreenPlainSurface(220,210,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,nullptr)));
 assert(SUCCEEDED(device->GetRenderTargetData(rendered,readback)));D3DLOCKED_RECT pixels{};
 assert(SUCCEEDED(readback->LockRect(&pixels,nullptr,D3DLOCK_READONLY)));assert(*static_cast<const DWORD*>(pixels.pBits)==0xff123456);
 readback->UnlockRect();readback->Release();rendered->Release();assert(SUCCEEDED(device->BeginScene()));
 IDirect3DSurface9* after=nullptr;device->GetRenderTarget(0,&after);assert(back==after);after->Release();
 D3DVIEWPORT9 viewport{};device->GetViewport(&viewport);assert(std::memcmp(&before,&viewport,sizeof before)==0);
 D3DMATRIX matrix{};device->GetTransform(D3DTS_VIEW,&matrix);assert(std::memcmp(&view,&matrix,sizeof view)==0);
 DWORD blend=TRUE;device->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend);assert(blend==FALSE);
 auto* same=preview.render(memory,layout,device,options,220,210,0,status);assert(same==texture&&built==1);
 assert(preview.render(memory,layout,device,options,256,256,45,status)&&built==1&&draws>=2);
 options.items[3]=0;assert(preview.render(memory,layout,device,options,220,210,0,status)&&built==2&&lastHat==1&&destroyed==3);
 options.items[3]=2;put(property.data(),0x88,int{1});assert(!preview.render(memory,layout,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Error);
 put(property.data(),0x88,int{0});options.items[3]=0;
 preview.clear();assert(created==destroyed&&player==original&&globals==originalGlobals);
 // The independent preview uses the same mesh-only substitution. Its cached
 // equipment remains real, and the world model/inventory never participates.
 indices[11]=0;put(property.data(),0xa8,std::uint32_t{10});
 std::array<std::byte,0xb4> modelManager{};std::array<std::byte,0x44> modelEntry{};
 std::memcpy(modelEntry.data()+8,"PreviewWeapon",14);std::array<std::uint32_t,3> modelTable={0,0,addr(modelEntry.data())};
 put(modelManager.data(),0xa0,addr(modelTable.data()));put(modelManager.data(),0xb0,std::uint32_t{3});
 layout.appearanceWeapon={addr(&loadWeapon),addr(&weaponName),addr(modelManager.data())};
 options.items[AppearanceWeaponSlot]=2;
 assert(preview.render(memory,layout,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Ready&&lastWeapon=="Model/preview-weapon.o3d");
 assert(player==original && get<std::uint32_t>(record.data(),8)==1);
 // The crossbow preview owns its pose and never changes the real model.
 auto crossbowProperty=property;put(crossbowProperty.data(),0,std::uint32_t{AppearanceCrossbowItem});
 std::vector<std::uint32_t> crossbowItems(AppearanceCrossbowItem+1);crossbowItems[AppearanceCrossbowItem]=addr(crossbowProperty.data());
 std::uint32_t crossbowItemsPointer=addr(crossbowItems.data()),crossbowCount=crossbowItems.size();
 layout.items=addr(&crossbowItemsPointer);layout.itemCount=addr(&crossbowCount);
 std::vector<std::uint32_t> crossbowModels(AppearanceCrossbowItem+1);crossbowModels[AppearanceCrossbowItem]=addr(modelEntry.data());
 put(modelManager.data(),0xa0,addr(crossbowModels.data()));put(modelManager.data(),0xb0,crossbowCount);
 options.items[AppearanceWeaponSlot]=AppearanceCrossbowItem;
 assert(preview.render(memory,layout,device,options,220,210,0,status) && lastAnimation==AppearanceCrossbowStand);
 assert(grips==1);
 assert(player==original && get<std::uint32_t>(record.data(),8)==1);
 layout.items=addr(&tablePointer);layout.itemCount=addr(&count);
 options.items[AppearanceWeaponSlot]=0;
 assert(preview.render(memory,layout,device,options,220,210,0,status)&&lastWeapon=="Model/real-weapon.o3d");
 preview.clear();indices[11]=UINT32_MAX;put(property.data(),0xa8,std::uint32_t{26});
 // The game may hold a proxy while Present exposes the real device. Native
 // model calls use the proxy; the UI texture must still belong to the real one.
 DeviceProxy wrapped(device);assert(sharedD3dBackBuffer(device,wrapped.get()));
 nativeDevice=addr(wrapped.get());assert(preview.render(memory,layout,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Ready);
 preview.clear();nativeDevice=addr(device);assert(created==destroyed&&player==original&&globals==originalGlobals);
 IDirect3DDevice9* unrelated=nullptr;assert(SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&unrelated)));
 assert(!sharedD3dBackBuffer(device,unrelated));nativeDevice=addr(unrelated);
 assert(!preview.render(memory,layout,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Unsupported);
 unrelated->Release();nativeDevice=addr(device);
 auto missing=layout;missing.appearancePreview={};assert(!preview.render(memory,missing,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Unsupported);
 assert(SUCCEEDED(device->EndScene()));back->Release();
 assert(SUCCEEDED(device->Reset(&pp)));assert(SUCCEEDED(device->BeginScene()));
 assert(preview.render(memory,layout,device,options,220,210,0,status)&&status==AppearancePreviewStatus::Ready);
 preview.clear();assert(created==destroyed);assert(SUCCEEDED(device->EndScene()));device->Release();d3d->Release();DestroyWindow(window);
 std::cout<<"Independent character model, DX9 device/surface proxies, unrelated-device rejection, selected/real equipment, rotation, target resize, device-state/global restoration and owned-model cleanup passed\n";
}
