#include "appearance_model.hpp"
#include "appearance_inventory.hpp"
#include "appearance_weapon.hpp"
#include "d3d_device_identity.hpp"
#include <windows.h>
#include <d3d9.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace ftools::source {
namespace {
template<class T> std::uint32_t address(T* p) {return static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(p));}
template<class T> T field(const std::byte* data,unsigned offset) {T result;std::memcpy(&result,data+offset,sizeof result);return result;}
template<class T> void set(std::byte* data,unsigned offset,const T& value) {std::memcpy(data+offset,&value,sizeof value);}
template<class T> bool read(const Memory& m,std::uint32_t at,T& value) {return AppearanceInventory::get(m,at,value);}
// The native inventory renderer changes device state and the model's static matrices.
// All of them belong to the game; restore them even after an aborted preview draw.
struct RenderState {
    IDirect3DDevice9* device;
    IDirect3DStateBlock9* block=nullptr;
    std::array<IDirect3DSurface9*,4> targets{};
    IDirect3DSurface9* depth=nullptr;
    IDirect3DVertexBuffer9* stream=nullptr;
    UINT offset=0,stride=0,frequency=0,count=0;
    D3DMATRIX world{},view{},projection{};D3DVIEWPORT9 viewport{};RECT scissor{};
    std::array<std::byte,128> matrices{};std::uint32_t globals=0;
    bool valid=false;
    RenderState(IDirect3DDevice9* d,const Memory& m,std::uint32_t at):device(d),globals(at) {
        D3DCAPS9 caps{};
        if(!d || FAILED(d->GetDeviceCaps(&caps)) || !caps.NumSimultaneousRTs || caps.NumSimultaneousRTs>targets.size()) return;
        count=caps.NumSimultaneousRTs;
        for(UINT i=0;i<count;++i) {const auto status=d->GetRenderTarget(i,&targets[i]);if(FAILED(status) && (i==0 || status!=D3DERR_NOTFOUND))return;}
        const auto z=d->GetDepthStencilSurface(&depth);
        if((FAILED(z) && z!=D3DERR_NOTFOUND) || !read(m,globals,matrices) ||
           FAILED(d->GetTransform(D3DTS_WORLD,&world)) || FAILED(d->GetTransform(D3DTS_VIEW,&view)) || FAILED(d->GetTransform(D3DTS_PROJECTION,&projection)) ||
           FAILED(d->GetViewport(&viewport)) || FAILED(d->GetScissorRect(&scissor)) ||
           FAILED(d->GetStreamSource(0,&stream,&offset,&stride)) || FAILED(d->GetStreamSourceFreq(0,&frequency)) ||
           FAILED(d->CreateStateBlock(D3DSBT_ALL,&block)) || FAILED(block->Capture()))return;
        valid=true;
    }
    ~RenderState() {
        if(valid) {
            for(UINT i=1;i<count;++i)device->SetRenderTarget(i,nullptr);
            device->SetDepthStencilSurface(nullptr);device->SetRenderTarget(0,targets[0]);
            for(UINT i=1;i<count;++i)device->SetRenderTarget(i,targets[i]);
            device->SetDepthStencilSurface(depth);block->Apply();
            device->SetTransform(D3DTS_WORLD,&world);device->SetTransform(D3DTS_VIEW,&view);device->SetTransform(D3DTS_PROJECTION,&projection);
            device->SetViewport(&viewport);device->SetScissorRect(&scissor);
            device->SetStreamSource(0,stream,offset,stride);device->SetStreamSourceFreq(0,frequency);
            std::memcpy(reinterpret_cast<void*>(globals),matrices.data(),matrices.size());
        }
        for(auto* target:targets)if(target)target->Release();
        if(depth)depth->Release();if(stream)stream->Release();if(block)block->Release();
    }
};
void releaseModel(std::uint32_t& pointer,bool auxiliary=false) noexcept {
    if(!pointer)return;
    auto* object=reinterpret_cast<std::byte*>(pointer);const auto type=field<std::uint32_t>(object,8);
    if(!auxiliary || (type!=1 && type!=3)) {
        using Destroy=void (__thiscall*)(void*,unsigned);
        auto* table=*reinterpret_cast<std::uint32_t**>(object);reinterpret_cast<Destroy>(table[0])(object,1);
    }
    pointer=0;
}
}
struct AppearanceModel::Impl {
    IDirect3DDevice9 *device=nullptr,*gameDevice=nullptr;IDirect3DTexture9* texture=nullptr;IDirect3DSurface9* depth=nullptr;
    unsigned width=0,height=0;std::uint32_t model=0,character=0,world=0,player=0;
    alignas(16) std::array<std::byte,0x1400> actor{};
    AppearanceInventory previous;
    std::array<std::uint32_t,64> equipment{};
    std::array<std::byte,0x24> face{};
    bool built=false;
    std::array<std::uint32_t,AppearanceParts.size()> selection{};
    float angle=0;ULONGLONG nextFrame=0,nextPoll=0;
    void models() noexcept {
        auto wings=field<std::uint32_t>(actor.data(),0x12ac),cape=field<std::uint32_t>(actor.data(),0x12b4);
        releaseModel(wings,true);releaseModel(cape,true);releaseModel(model);actor={};built=false;
    }
    void surface() noexcept {if(texture)texture->Release();if(depth)depth->Release();texture=nullptr;depth=nullptr;width=height=0;}
    ~Impl() {models();surface();if(gameDevice)gameDevice->Release();if(device)device->Release();}
};
AppearanceModel::AppearanceModel()=default;
AppearanceModel::~AppearanceModel()=default;
void AppearanceModel::clear() noexcept {impl_.reset();}
IDirect3DTexture9* AppearanceModel::render(const Memory& memory,const ClientLayout& layout,IDirect3DDevice9* device,const AppearanceOptions& options,
    unsigned width,unsigned height,float rotation,AppearancePreviewStatus& status) {
    status=AppearancePreviewStatus::Unsupported;const auto& api=layout.appearancePreview;
    if(!device || !api.create || !api.motion || !api.render || !api.initialize || !api.models || !api.manager || !api.matrices || !api.camera || !layout.appearanceBuild) {clear();return nullptr;}
    if(options.items[AppearanceWeaponSlot] && (!layout.appearanceWeapon.load || !layout.appearanceWeapon.name || !layout.appearanceWeapon.models)) {clear();return nullptr;}
    std::uint32_t nativeDevice=0,self=0,flags=0,type=0,id=0,world=0;
    if(!read(memory,api.device,nativeDevice) || nativeDevice<0x10000) {clear();return nullptr;}
    auto* gameDevice=reinterpret_cast<IDirect3DDevice9*>(nativeDevice);
    if(!impl_ || impl_->device!=device || impl_->gameDevice!=gameDevice) {
        clear();
        if(!sharedD3dBackBuffer(device,gameDevice))return nullptr;
        impl_=std::make_unique<Impl>();impl_->device=device;device->AddRef();impl_->gameDevice=gameDevice;gameDevice->AddRef();
    }
    status=AppearancePreviewStatus::Waiting;
    if(!read(memory,layout.player,self) || self<0x10000 || self>UINT32_MAX-0x1400 || !read(memory,self+4,flags) || (flags&1) ||
       !read(memory,self+0x170,type) || type!=5 || !read(memory,self+0x320,id) || !id || !read(memory,self+0x16c,world) || !world) {clear();return nullptr;}
    status=AppearancePreviewStatus::Error;
    width=std::clamp(width,64u,512u);height=std::clamp(height,64u,512u);
    rotation=std::isfinite(rotation) ? std::remainder(rotation,360.f):0;
    auto& s=*impl_;const auto now=GetTickCount64();
    const bool identity=s.character!=id || s.world!=world || s.player!=self;
    if(identity)s.models();
    bool changed=identity || !s.built;
    AppearanceInventory inventory;alignas(16) std::array<std::byte,0x1400> copy{};
    const bool poll=changed || now>=s.nextPoll;
    const bool selectionChanged=s.selection!=options.items;
    if(poll || selectionChanged) {
        if(!read(memory,self,copy) || !inventory.prepare(memory,self,options))return nullptr;
        const int gender=field<std::uint8_t>(copy.data(),0x69c) ? 1:0;
        for(std::size_t slot=0;slot<options.items.size();++slot) if(options.items[slot]) {
            AppearanceItem item;
            if(!readAppearanceItem(memory,layout,options.items[slot],item) || item.slot!=static_cast<int>(slot) || (item.gender>=0 && item.gender!=gender))return nullptr;
        }
        std::array<std::byte,0x24> face{};std::copy_n(copy.data()+0x69c,face.size(),face.begin());
        std::array<std::uint32_t,64> equipment{};
        for(unsigned part=0;part<32;++part) {
            equipment[part*2]=inventory.indices[part+1]==UINT32_MAX ? UINT32_MAX:field<std::uint32_t>(inventory.records[part].data(),8);
            equipment[part*2+1]=field<std::uint32_t>(inventory.records[part].data(),0x72)&1u;
        }
        changed|=s.equipment!=equipment || s.previous.looks!=inventory.looks || s.face!=face || s.selection[AppearanceWeaponSlot]!=options.items[AppearanceWeaponSlot];
        if(changed) {
            s.models();s.actor=copy;
            // Keep every writable preview object independent of the real actor.
            std::fill_n(s.actor.data()+0xa1c,20,std::byte{}); // no inventory container
            std::fill_n(s.actor.data()+0x1378,12,std::byte{}); // no shared visual-effect list
            for(auto at:{0x12acu,0x12b4u})set(s.actor.data(),at,std::uint32_t{0});
            for(auto at:{0x12b0u,0x12b8u,0x12bcu})set(s.actor.data(),at,UINT32_MAX);
            for(unsigned part=0;part<32;++part) {
                const auto& record=inventory.records[part];
                const auto item=inventory.indices[part+1]==UINT32_MAX ? UINT32_MAX:field<std::uint32_t>(record.data(),8);
                set(s.actor.data(),0xa30+part*12,item);
                set(s.actor.data(),0xa38+part*12,field<std::uint32_t>(record.data(),0x72)&1u);
            }
            set(s.actor.data(),0x127c,inventory.looks);
            for(auto at:{0x11d4u,0x1230u,0x1228u,0x32cu})set(s.actor.data(),at,std::uint32_t{0});
            set(s.actor.data(),0xf78,field<std::uint32_t>(s.actor.data(),0xf78)&~0x400u);
            s.previous=inventory;s.equipment=equipment;s.face=face;s.character=id;s.world=world;s.player=self;
        }
        s.selection=options.items;s.nextPoll=now+100;
    }
    if(s.texture && !changed && s.width==width && s.height==height && s.angle==rotation && now<s.nextFrame) {status=AppearancePreviewStatus::Ready;return s.texture;}
    RenderState state(device,memory,api.matrices);if(!state.valid)return nullptr;
    if(changed) {
        const unsigned modelId=field<std::uint8_t>(s.actor.data(),0x69c) ? 12:11;
        using Create=void* (__thiscall*)(void*,IDirect3DDevice9*,unsigned,unsigned,bool);
        s.model=address(reinterpret_cast<Create>(api.create)(reinterpret_cast<void*>(api.models),s.gameDevice,5,modelId,true));
        if(!s.model)return nullptr;
        set(s.actor.data(),0x178,s.model);set(s.actor.data(),0x174,modelId);
        using Motion=void (__thiscall*)(void*,void*,unsigned,unsigned,unsigned);
        reinterpret_cast<Motion>(api.motion)(reinterpret_cast<void*>(api.models),reinterpret_cast<void*>(s.model),5,modelId,0);
        using Build=void (__thiscall*)(void*,int,int,int,void*,bool);
        WeaponAppearanceScope weapon(memory,layout,s.model,options.items[AppearanceWeaponSlot]);
        if(!weapon.ready)return nullptr;
        reinterpret_cast<Build>(layout.appearanceBuild)(s.actor.data(),field<std::uint8_t>(s.actor.data(),0x69c),field<int>(s.actor.data(),0x6a8),field<int>(s.actor.data(),0x6b0),reinterpret_cast<void*>(s.model),false);
        if(weapon.failed)return nullptr;
        if(!prepareWeaponAppearanceGrip(memory,layout,s.model,options.items[AppearanceWeaponSlot]))return nullptr;
        if(options.items[AppearanceWeaponSlot]==AppearanceCrossbowItem && inventory.indices[11]!=UINT32_MAX)
            reinterpret_cast<Motion>(api.motion)(reinterpret_cast<void*>(api.models),reinterpret_cast<void*>(s.model),5,modelId,AppearanceCrossbowStand);
        auto* table=*reinterpret_cast<std::uint32_t**>(s.model);
        using Restore=void (__thiscall*)(void*,IDirect3DDevice9*);
        reinterpret_cast<Restore>(table[0x58/4])(reinterpret_cast<void*>(s.model),s.gameDevice);s.built=true;
    }
    if(!s.texture || s.width!=width || s.height!=height) {
        s.surface();
        if(FAILED(device->CreateTexture(width,height,1,D3DUSAGE_RENDERTARGET,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&s.texture,nullptr)) ||
           FAILED(device->CreateDepthStencilSurface(width,height,D3DFMT_D16,D3DMULTISAMPLE_NONE,0,TRUE,&s.depth,nullptr))) {s.surface();return nullptr;}
        s.width=width;s.height=height;
    }
    IDirect3DSurface9* target=nullptr;if(FAILED(s.texture->GetSurfaceLevel(0,&target)))return nullptr;
    for(UINT i=1;i<state.count;++i)device->SetRenderTarget(i,nullptr);
    const auto switched=device->SetDepthStencilSurface(nullptr)==D3D_OK && SUCCEEDED(device->SetRenderTarget(0,target)) && SUCCEEDED(device->SetDepthStencilSurface(s.depth));target->Release();
    if(!switched)return nullptr;
    const D3DVIEWPORT9 viewport{0,0,width,height,0,1};device->SetViewport(&viewport);
    if(FAILED(device->Clear(0,nullptr,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,0,1,0)))return nullptr;
    alignas(16) std::array<std::byte,0x80> context{},control{},settings{};
    set(context.data(),0x1c,address(s.gameDevice));set(control.data(),0x28,width);set(control.data(),0x2c,height);
    using Initialize=void (__thiscall*)(void*);reinterpret_cast<Initialize>(api.initialize)(settings.data());
    std::array<std::byte,16> camera{};if(!read(memory,api.camera,camera))return nullptr;
    set(settings.data(),0x18,camera);set(settings.data(),0x28,-.6f);set(settings.data(),0x30,rotation);
    auto* table=*reinterpret_cast<std::uint32_t**>(s.model);
    using Frame=void (__thiscall*)(void*,unsigned,float,bool);
    reinterpret_cast<Frame>(table[0x54/4])(reinterpret_cast<void*>(s.model),0,1.f,false);
    using Draw=void (__thiscall*)(void*,void*,void*,void*,void*,void*,unsigned);
    reinterpret_cast<Draw>(api.render)(reinterpret_cast<void*>(api.manager),context.data(),reinterpret_cast<void*>(s.model),s.actor.data(),control.data(),settings.data(),0);
    s.nextFrame=now+33;s.angle=rotation;status=AppearancePreviewStatus::Ready;return s.texture;
}
}
