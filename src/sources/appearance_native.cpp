#include "appearance_native.hpp"
#include "appearance_inventory.hpp"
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
    inventory.withView(static_cast<std::byte*>(actor),[&]{original(actor,sex,hair,head,nativeModel,force);});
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
    if(!options.enabled || std::ranges::none_of(options.items,[](auto id){return id!=0;})) {
        stopNativeAppearance();return AppearanceApply::Off;
    }
    if(!layout.appearanceBuild || !layout.appearanceActive) {stopNativeAppearance();return AppearanceApply::Unsupported;}
    memory=&input;binding=layout;
    std::uint32_t player=0,id=0,currentWorld=0,currentModel=0,active=0;
    if(!local(player,gender) || !get(player+0x320,id) || !id || !get(player+0x16c,currentWorld) || !currentWorld ||
       !get(player+0x178,currentModel) || !currentModel || !get(layout.appearanceActive,active) || active!=player) {stopNativeAppearance();return AppearanceApply::Waiting;}
    const bool same=running.load() && selected==options && owner==player && character==id && world==currentWorld && model==currentModel;
    // Wing attachments can be replaced separately after movement, combat or a
    // world refresh, without rebuilding the main character model.
    std::uint32_t wing=0,wingItem=0;
    const bool wingChanged=same && options.items[2] &&
        (!get(player+0x12ac,wing) || !wing || !get(player+0x12b0,wingItem) || wingItem!=options.items[2]);
    if(same && !wingChanged && !rebuild.load())
        return failed.load() ? AppearanceApply::Error:AppearanceApply::Applied;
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
    const bool changed=!running.load() || selected!=checked || owner!=player || character!=id || world!=currentWorld || model!=currentModel || wingChanged;
    {
        const Lock lock;selected=checked;owner=player;character=id;world=currentWorld;model=currentModel;renderThread=GetCurrentThreadId();
    }
    if(!running.exchange(true)) {
        const auto status=MH_EnableHook(reinterpret_cast<void*>(target));
        if(status!=MH_OK && status!=MH_ERROR_ENABLED) {running.store(false);return AppearanceApply::Error;}
    }
    if(changed || rebuild.exchange(false)) {
        if(!buildCurrent()) return AppearanceApply::Error;
    }
    return failed.load() ? AppearanceApply::Error:AppearanceApply::Applied;
}
void stopNativeAppearance() noexcept {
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
