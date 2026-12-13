#include "appearance_weapon.hpp"
#include "appearance_inventory.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <algorithm>
#include <cstring>

namespace ftools::source {
namespace {
using Load=int (__thiscall*)(void*,const char*,int);
Load original=nullptr;
ClientLayout::AppearanceWeapon binding;
SRWLOCK hookLock=SRWLOCK_INIT;
thread_local WeaponAppearanceScope* scope=nullptr;
std::atomic<std::uint32_t> watched{0};
std::atomic<std::uint64_t> revision{0};
using Motion=int (__thiscall*)(void*,void*,unsigned,unsigned,unsigned);
Motion originalMotion=nullptr;
std::uint32_t motionTarget=0;
bool motionEnabled=false;
using Draw=int (__thiscall*)(void*,void*,const void*);
using Effects=void (__thiscall*)(void*,void*,const void*,unsigned,unsigned,int,int);
using Wings=void (__thiscall*)(void*,void*,void*,const void*);
using WeaponEffect=void (__thiscall*)(void*,int,unsigned,const void*,int,int,int);
using EffectCreate=void (__thiscall*)(void*,void*,const float*,unsigned);
using ModelElement=void* (__thiscall*)(void*,unsigned,unsigned);
using ModelName=void (__thiscall*)(void*,char*,unsigned,unsigned);
Draw originalDraw=nullptr;Effects originalEffects=nullptr;
Wings originalWings=nullptr;
WeaponEffect originalWeaponEffect=nullptr;EffectCreate originalEffectCreate=nullptr;
ModelElement originalModelElement=nullptr;ModelName originalModelName=nullptr;
std::uint32_t modelNameTarget=0;
ClientLayout::AppearancePose poseBinding;
thread_local void* visualModel=nullptr;
thread_local bool drawing=false,crossbowEffect=false;
thread_local bool crossbowEffectLoading=false;
struct Pose {
    const Memory* memory=nullptr;
    ClientLayout layout;
    std::uint32_t player=0,model=0,character=0,world=0,modelId=0;
    std::uint32_t item=0;
    AppearanceGlow glow;
    unsigned natural=0;
    std::uint32_t naturalPointer=0,owned=0,ownedDestroy=0;
    unsigned loaded=UINT_MAX;
    std::vector<AppearanceMotionName> motions;
    std::array<std::byte,128*64> visualBones{};
    std::uint32_t cachedMotion=0,cachedBones=0;
    float cachedFrame=-1;
} pose;
std::atomic<DWORD> poseThread{0};
SRWLOCK poseLock=SRWLOCK_INIT;
struct PoseRead {PoseRead(){AcquireSRWLockShared(&poseLock);}~PoseRead(){ReleaseSRWLockShared(&poseLock);}};
struct PoseWrite {PoseWrite(){AcquireSRWLockExclusive(&poseLock);}~PoseWrite(){ReleaseSRWLockExclusive(&poseLock);}};
struct ErrorGuard {DWORD value=GetLastError();~ErrorGuard(){SetLastError(value);}};
template<class T> bool poseRead(std::uint32_t at,T& value) {
    return pose.memory && AppearanceInventory::get(*pose.memory,at,value);
}
bool samePoseOwner() {
    std::uint32_t player=0,model=0,id=0,world=0,flags=0,type=0,modelId=0;
    return poseRead(pose.layout.player,player) && player==pose.player &&
        poseRead(player+4,flags) && !(flags&1) && poseRead(player+0x170,type) && type==5 &&
        poseRead(player+0x178,model) && model==pose.model &&
        poseRead(player+0x174,modelId) && modelId==pose.modelId &&
        poseRead(player+0x320,id) && id==pose.character &&
        poseRead(player+0x16c,world) && world==pose.world;
}
bool equippedPoseHand() {
    std::array<std::uint32_t,4> refs{};std::uint32_t index=0,item=0;
    return poseRead(pose.player+0xa20,refs) && refs[1]<=refs[2] && refs[2]<=1024 && refs[2]-refs[1]>=32 &&
        refs[0]>=0x10000 && std::uint64_t(refs[0])+4096<=UINT32_MAX && refs[3]>=0x10000 &&
        std::uint64_t(refs[3])+1024*200<=UINT32_MAX && poseRead(refs[0]+(refs[1]+10)*4,index) &&
        index<refs[2] && poseRead(refs[3]+index*200+8,item) && item && item!=UINT32_MAX;
}
bool groundedPose() {
    std::uint32_t action=0,flags=0;
    return poseRead(pose.player+0x324,action) && action>=0x10000 && action<=UINT32_MAX-12 &&
        poseRead(action+8,flags) && !(flags&0x100);
}
#include "appearance_visual.inc"
void stopPoseLocked() {
    const auto thread=poseThread.exchange(0,std::memory_order_acq_rel);
    if(!thread)return;
    // Disconnect can run off-thread. Quiesce rendering before its Memory
    // provider disappears; release the owned skeleton on the next render update.
    if(thread!=GetCurrentThreadId()){pose.memory=nullptr;return;}
    releaseVisualModel();pose={};
}
bool weaponPart(int part){return part==10 || part==9;}
int __fastcall load(void* model,void*,const char* filename,int part) {
    const auto error=GetLastError();
    auto* active=scope;
    if(active && active->ready && active->filename[0] && filename && filename[0] &&
       reinterpret_cast<std::uintptr_t>(model)==active->model && weaponPart(part)) {
        SetLastError(error);
        const auto result=original(model,active->filename.data(),part);
        if(result!=-1)return result;
        active->failed=true;SetLastError(error);
        return original(model,filename,part); // A missing mesh preserves the real weapon.
    }
    SetLastError(error);const auto result=original(model,filename,part);
    if(weaponPart(part) && reinterpret_cast<std::uintptr_t>(model)==watched.load(std::memory_order_relaxed))
        revision.fetch_add(1,std::memory_order_relaxed);
    return result;
}
bool enable(const ClientLayout::AppearanceWeapon& api) noexcept {
    AcquireSRWLockExclusive(&hookLock);
    struct Unlock {~Unlock(){ReleaseSRWLockExclusive(&hookLock);}} unlock;
    if(original) {
        if(binding!=api)return false;
        const auto status=MH_EnableHook(reinterpret_cast<void*>(api.load));
        return status==MH_OK || status==MH_ERROR_ENABLED;
    }
    const auto initialized=MH_Initialize();
    if(initialized!=MH_OK && initialized!=MH_ERROR_ALREADY_INITIALIZED)return false;
    HMODULE module=nullptr;
    if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
        reinterpret_cast<LPCWSTR>(&watchWeaponAppearanceModel),&module))return false;
    Load trampoline=nullptr;
    if(MH_CreateHook(reinterpret_cast<void*>(api.load),reinterpret_cast<void*>(&load),reinterpret_cast<void**>(&trampoline))!=MH_OK)return false;
    original=trampoline;binding=api;
    const auto status=MH_EnableHook(reinterpret_cast<void*>(api.load));
    if(status==MH_OK || status==MH_ERROR_ENABLED)return true;
    // This hook has never run; retaining an inactive trampoline is safe.
    return false;
}
}
WeaponAppearanceScope::WeaponAppearanceScope(const Memory& memory,const ClientLayout& layout,std::uint32_t target,std::uint32_t item) noexcept {
    const ErrorGuard error;previous=scope;scope=this;model=target;
    if(!item)return;
    ready=false;const auto& api=layout.appearanceWeapon;
    std::uint32_t count=0,table=0,entry=0;std::array<char,56> name{};
    // Reject absent model entries rather than invoking the game's dummy fallback.
    if(!target || !api.load || !api.name || api.models<0x10000 || api.models>UINT32_MAX-0xb4 ||
       !AppearanceInventory::get(memory,api.models+0xb0,count) || !count || count>1000000 || item>=count ||
       !AppearanceInventory::get(memory,api.models+0xa0,table) || table<0x10000 || std::uint64_t(table)+count*4ull>UINT32_MAX ||
       !AppearanceInventory::get(memory,table+item*4,entry) || entry<0x10000 || entry>UINT32_MAX-0x44 ||
       !AppearanceInventory::get(memory,entry+8,name) || !name[0] || std::ranges::find(name,'\0')==name.end())return;
    using Name=void (__thiscall*)(void*,char*,unsigned,unsigned);
    reinterpret_cast<Name>(api.name)(reinterpret_cast<void*>(api.models),filename.data(),4,item);
    if(!filename[0] || std::ranges::find(filename,'\0')==filename.end() || !enable(api)){filename={};return;}
    ready=true;
}
WeaponAppearanceScope::~WeaponAppearanceScope(){scope=previous;}
void watchWeaponAppearanceModel(std::uint32_t model) noexcept {watched.store(model,std::memory_order_relaxed);}
std::uint64_t weaponAppearanceRevision() noexcept {return revision.load(std::memory_order_relaxed);}
bool updateWeaponAppearancePose(const Memory& memory,const ClientLayout& layout,std::uint32_t player,std::uint32_t item,const AppearanceGlow& glow) noexcept {
    const ErrorGuard error;
    if(drawing)return true;
    const PoseWrite lock;
    if(!pose.memory && pose.owned){releaseVisualModel();pose={};}
    if(item!=AppearanceCrossbowItem && !glow.active()) {stopPoseLocked();return true;}
    if(player<0x10000 || player>UINT32_MAX-0x1400)return false;
    const auto& api=layout.appearancePose;
    if(!api.hand || !api.dual || !api.render || !api.effects || !api.parts || !api.parent || !api.animate || !api.wings ||
       !api.weaponEffect || !api.effectCreate || !api.modelElement || !layout.appearanceWeapon.name ||
       !layout.appearancePreview.create || !layout.appearancePreview.motion || !layout.appearancePreview.models)return false;
    Pose next;next.memory=&memory;next.layout=layout;next.player=player;
    if(!AppearanceInventory::get(memory,player+0x178,next.model) || !next.model ||
       !AppearanceInventory::get(memory,player+0x174,next.modelId) || !next.modelId ||
       !AppearanceInventory::get(memory,player+0x320,next.character) || !next.character ||
       !AppearanceInventory::get(memory,player+0x16c,next.world) || !next.world)return false;
    if(!enableMotion(layout.appearancePreview.motion,layout.appearanceWeapon.name,api))return false;
    const bool same=poseThread.load()==GetCurrentThreadId() && pose.player==player && pose.model==next.model &&
        pose.character==next.character && pose.world==next.world && pose.modelId==next.modelId && pose.layout==layout;
    if(!same) {stopPoseLocked();if(pose.owned){releaseVisualModel();pose={};}pose=std::move(next);poseThread.store(GetCurrentThreadId(),std::memory_order_release);}
    pose.item=item;pose.glow=glow;
    if(!equippedPoseHand()) {stopPoseLocked();return true;}
    if(item!=AppearanceCrossbowItem){releaseVisualModel();pose.motions.clear();return true;}
    const auto id=visualField<unsigned>(pose.player,0x174);
    if(id!=11 && id!=12)return true;
    if(createVisualModel())return true;
    releaseVisualModel();pose.motions.clear();return false;
}
void stopWeaponAppearancePose() noexcept {
    const ErrorGuard error;
    if(drawing)return;
    const PoseWrite lock;stopPoseLocked();
}
bool prepareWeaponAppearanceGrip(const Memory& memory,const ClientLayout& layout,std::uint32_t model,std::uint32_t item) noexcept {
    const ErrorGuard error;
    if(item!=AppearanceCrossbowItem)return true;
    if(!layout.appearancePose.parent || model<0x10000 || model>UINT32_MAX-0x15c)return false;
    std::uint32_t bone=0,count=0,index=0;
    if(!AppearanceInventory::get(memory,model+0x100,bone) || bone<0x10000 || bone>UINT32_MAX-0x154 ||
       !AppearanceInventory::get(memory,bone+0x44,count) || !count || count>128 ||
       !AppearanceInventory::get(memory,bone+0x150,index) || index>=count)return false;
    using Parent=void (__thiscall*)(void*,int,int);
    reinterpret_cast<Parent>(layout.appearancePose.parent)(reinterpret_cast<void*>(model),10,index);
    return true;
}
}
