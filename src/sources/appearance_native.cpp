#include "appearance_native.hpp"
#include "appearance_inventory.hpp"
#include "appearance_weapon.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>

namespace ftools::source {
namespace {
using Build=void (__thiscall*)(void*,int,int,int,void*,bool);
Build original=nullptr;
std::uint32_t target=0;
const Memory* memory=nullptr;
ClientLayout binding;
AppearanceOptions selected;
std::uint32_t owner=0,character=0,world=0,model=0;
DWORD renderThread=0;
std::uint64_t weaponRevision=0;
SRWLOCK stateLock=SRWLOCK_INIT;
std::atomic<bool> running{false},rebuild{false},failed{false};
thread_local bool building=false;
struct Lock {Lock(){AcquireSRWLockExclusive(&stateLock);}~Lock(){ReleaseSRWLockExclusive(&stateLock);}};
template<class T> bool get(std::uint32_t address,T& value) {return memory && AppearanceInventory::get(*memory,address,value);}
bool local(std::uint32_t& player,int& gender) {
    std::uint32_t flags=0,type=0;std::uint8_t sex=0;
    return get(binding.player,player) && player>=0x10000 && player<UINT32_MAX-0x1300 &&
        get(player+4,flags) && !(flags&1) && get(player+0x170,type) && type==5 &&
        get(player+0x69c,sex) && (gender=sex ? 1:0,true);
}
void __fastcall hook(void* actor,void*,int sex,int hair,int head,void* nativeModel,bool force) {
    if(building || !running.load(std::memory_order_acquire)) {original(actor,sex,hair,head,nativeModel,force);return;}
    AppearanceOptions options;bool use=false;
    {
        const Lock lock;
        use=reinterpret_cast<std::uintptr_t>(actor)==owner && reinterpret_cast<std::uintptr_t>(nativeModel)==model;
        if(use && GetCurrentThreadId()!=renderThread) {rebuild.store(true);use=false;}
        options=selected;
    }
    if(!use) {original(actor,sex,hair,head,nativeModel,force);return;}
    AppearanceInventory inventory;
    if(!memory || !inventory.prepare(*memory,owner,options)) {
        failed.store(true);original(actor,sex,hair,head,nativeModel,force);return;
    }
    struct Guard {Guard(){building=true;}~Guard(){building=false;}} guard;
    WeaponAppearanceScope weapon(*memory,binding,reinterpret_cast<std::uintptr_t>(nativeModel),options.items[AppearanceWeaponSlot]);
    if(!weapon.ready)failed.store(true);
    inventory.withView(static_cast<std::byte*>(actor),[&]{original(actor,sex,hair,head,nativeModel,force);});
    if(weapon.failed)failed.store(true);
}
bool buildCurrent() {
    std::uint32_t player=0,currentModel=0;int gender=-1,hair=0,head=0;std::uint8_t sex=0;
    if(!local(player,gender) || player!=owner || !get(player+0x178,currentModel) || !currentModel ||
       !get(player+0x6a8,hair) || !get(player+0x6b0,head) || !get(player+0x69c,sex)) return false;
    model=currentModel;failed.store(false);
    hook(reinterpret_cast<void*>(player),nullptr,sex,hair,head,reinterpret_cast<void*>(currentModel),false);
    return !failed.load();
}
}
AppearanceApply updateNativeAppearance(const Memory& input,const ClientLayout& layout,const AppearanceOptions& options,int& gender) {
    gender=-1;
    if(!options.enabled || (!options.weaponGlow.active() && std::ranges::none_of(options.items,[](auto id){return id!=0;}))) {
        stopNativeAppearance();return AppearanceApply::Off;
    }
    if(!layout.appearanceBuild || !layout.appearanceActive) {stopNativeAppearance();return AppearanceApply::Unsupported;}
    if(options.items[AppearanceWeaponSlot] && (!layout.appearanceWeapon.load || !layout.appearanceWeapon.name || !layout.appearanceWeapon.models)) {
        stopNativeAppearance();return AppearanceApply::Unsupported;
    }
    if((options.items[AppearanceWeaponSlot]==AppearanceCrossbowItem || options.weaponGlow.active()) &&
       (!layout.appearancePose.render || !layout.appearancePose.effectCreate || !layout.appearancePose.wings || !layout.appearancePreview.motion)) {
        stopNativeAppearance();return AppearanceApply::Unsupported;
    }
    if(options.items[AppearanceWeaponSlot]!=AppearanceCrossbowItem && !options.weaponGlow.active())stopWeaponAppearancePose();
    memory=&input;binding=layout;
    std::uint32_t player=0,id=0,currentWorld=0,currentModel=0,active=0;
    if(!local(player,gender) || !get(player+0x320,id) || !id || !get(player+0x16c,currentWorld) || !currentWorld ||
       !get(player+0x178,currentModel) || !currentModel || !get(layout.appearanceActive,active) || active!=player) {stopNativeAppearance();return AppearanceApply::Waiting;}
    auto oldSelection=selected,newSelection=options;
    oldSelection.weaponGlow={};newSelection.weaponGlow={};
    const bool sameSelection=oldSelection==newSelection;
    const bool same=running.load() && sameSelection && owner==player && character==id && world==currentWorld && model==currentModel;
    // Wing attachments can be replaced separately after movement, combat or a
    // world refresh, without rebuilding the main character model.
    std::uint32_t wing=0,wingItem=0;
    const bool wingChanged=same && options.items[2] &&
        (!get(player+0x12ac,wing) || !wing || !get(player+0x12b0,wingItem) || wingItem!=options.items[2]);
    const bool weaponChanged=same && options.items[AppearanceWeaponSlot] && weaponAppearanceRevision()!=weaponRevision;
    const auto applyPose=[&] {
        if(failed.load()) {stopWeaponAppearancePose();return AppearanceApply::Error;}
        if(!updateWeaponAppearancePose(input,layout,player,options.items[AppearanceWeaponSlot],options.weaponGlow)) {stopWeaponAppearancePose();return AppearanceApply::Error;}
        return AppearanceApply::Applied;
    };
    if(same && !wingChanged && !weaponChanged && !rebuild.load())return applyPose();
    auto checked=options;
    for(std::size_t slot=0;slot<options.items.size();++slot) if(options.items[slot]) {
        AppearanceItem item;
        if(!readAppearanceItem(input,layout,options.items[slot],item) || item.slot!=static_cast<int>(slot) ||
           (item.gender>=0 && item.gender!=gender)) {stopNativeAppearance();return AppearanceApply::Error;}
    }
    if(target && target!=layout.appearanceBuild) return AppearanceApply::Unsupported;
    if(!target) {
        Build next=nullptr;
        if(MH_CreateHook(reinterpret_cast<void*>(layout.appearanceBuild),reinterpret_cast<void*>(&hook),reinterpret_cast<void**>(&next))!=MH_OK)
            return AppearanceApply::Error;
        original=next;target=layout.appearanceBuild;
    }
    const bool changed=!running.load() || !sameSelection || owner!=player || character!=id || world!=currentWorld || model!=currentModel || wingChanged || weaponChanged;
    {
        const Lock lock;selected=checked;owner=player;character=id;world=currentWorld;model=currentModel;renderThread=GetCurrentThreadId();
    }
    if(!running.exchange(true)) {
        const auto status=MH_EnableHook(reinterpret_cast<void*>(target));
        if(status!=MH_OK && status!=MH_ERROR_ENABLED) {running.store(false);return AppearanceApply::Error;}
    }
    watchWeaponAppearanceModel(options.items[AppearanceWeaponSlot] ? currentModel:0);
    if(changed || rebuild.exchange(false)) {
        if(!buildCurrent()) {stopWeaponAppearancePose();return AppearanceApply::Error;}
        weaponRevision=weaponAppearanceRevision();
    }
    return applyPose();
}
void stopNativeAppearance() noexcept {
    stopWeaponAppearancePose();
    watchWeaponAppearanceModel(0);
    if(!running.exchange(false)) return;
    // Restore from the live inventory only while the same character/model exists.
    std::uint32_t player=0,id=0,currentWorld=0,currentModel=0;int gender=-1;
    if(GetCurrentThreadId()==renderThread && local(player,gender) && player==owner &&
       get(player+0x320,id) && id==character && get(player+0x16c,currentWorld) && currentWorld==world &&
       get(player+0x178,currentModel) && currentModel==model) buildCurrent();
    MH_DisableHook(reinterpret_cast<void*>(target));
    // Keep the trampoline mapped, as with the event tap; never unmap an in-flight callback.
    selected={};owner=character=world=model=0;rebuild.store(false);failed.store(false);memory=nullptr;
}
}
