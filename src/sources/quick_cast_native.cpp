#include "quick_cast_native.hpp"
#include <MinHook.h>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace ftools::source {
namespace {
using Address=std::uint32_t;
using Shortcut=void (__thiscall*)(void*, Address, int);
using PickActors=Address (__stdcall*)(Address,Address,Address,Address,Address,Address,RECT,int,int);
using Lookup=int (__thiscall*)(void*,Address,void**);

constexpr Address ObjectWorld=0x16c, ObjectType=0x170, MoverId=0x2d4;
constexpr Address WorldSelection=0x20, ManagerWorldWindow=0x3e8, PendingSkill=0x166c;
constexpr Address FirstJobSkill=0x3d8, SkillTargetMode=0x1e8, SelectedActorMode=4;
constexpr int JobSkillSlots=51;
constexpr Address ActorMask=1u<<5;

struct Target {
    Address pointer=0,id=0;
};
struct PendingCast {
    Address player=0,world=0,worldWindow=0;
    int slot=-1;
    Target target;
};

ClientLayout binding;
Shortcut originalShortcut=nullptr;
DWORD gameThread=0;
HWND gameWindow=nullptr;
bool enabled=false;
PendingCast pending;

struct ErrorGuard {
    DWORD value=GetLastError();
    ~ErrorGuard(){SetLastError(value);}
};

template<class T> bool read(Address address,T& result) noexcept {
    SIZE_T count=0;
    return address>=0x10000 && std::uint64_t(address)+sizeof(T)<=UINT32_MAX &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),&result,sizeof(result),&count) &&
        count==sizeof(result);
}
template<class T> T value(Address address) noexcept {
    T result{};
    read(address,result);
    return result;
}
template<class T> bool write(Address address,T result) noexcept {
    SIZE_T count=0;
    return WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&result,sizeof(result),&count) &&
        count==sizeof(result);
}

bool targetsActor(Address player,int slot) noexcept {
    if(slot<0 || slot>=JobSkillSlots)return false;
    const auto id=value<Address>(player+FirstJobSkill+slot*8);
    const auto count=value<Address>(binding.quickCast.skillCount);
    const auto table=value<Address>(binding.quickCast.skillProperties);
    if(!id || id>=count || count>1000000 || table<0x10000 || std::uint64_t(table)+count*4ull>UINT32_MAX)return false;
    const auto property=value<Address>(table+id*4);
    return property && value<Address>(property+SkillTargetMode)==SelectedActorMode;
}

Target actor(Address pointer,Address world) noexcept {
    if(pointer<0x10000 || pointer>UINT32_MAX-0xf7c ||
       value<Address>(pointer+ObjectType)!=5 || value<Address>(pointer+ObjectWorld)!=world)return {};
    Address flags=0;
    if(!read(pointer+4,flags) || (flags&1) ||
       !read(pointer+0x32c,flags) || (flags&0x80002) ||
       !read(pointer+0xf78,flags) || (flags&0x400))return {};
    const auto id=value<Address>(pointer+MoverId);
    return id && id!=UINT32_MAX ? Target{pointer,id}:Target{};
}

Target hoveredActor(Address world,Address worldWindow) noexcept {
    if(!gameWindow || GetForegroundWindow()!=gameWindow || value<Address>(binding.quickCast.mouseWindow)!=worldWindow)return {};
    POINT cursor{},origin{};
    RECT rect{};
    if(!GetCursorPos(&cursor) || WindowFromPoint(cursor)!=gameWindow || !ScreenToClient(gameWindow,&cursor) ||
       !read(worldWindow+0x68,origin) || !read(worldWindow+0x88,rect))return {};
    cursor.x-=origin.x;
    cursor.y-=origin.y;
    if(!OffsetRect(&rect,-rect.left,-rect.top) || !PtInRect(&rect,cursor))return {};
    const auto pick=reinterpret_cast<PickActors>(binding.camera.pickActors);
    // The actor mask includes players and monsters even when the game shows no attack cursor.
    const auto pointer=pick(binding.camera.projection,binding.camera.object+0x10,ActorMask,
        value<Address>(binding.quickCast.activeMover),0,0,rect,cursor.x,cursor.y);
    return actor(pointer,world);
}

bool stillPresent(const Target& target,Address world) noexcept {
    const auto lookup=reinterpret_cast<Lookup>(binding.lookup);
    void* current=nullptr;
    return lookup(reinterpret_cast<void*>(binding.objects),target.id,&current) &&
        reinterpret_cast<Address>(current)==target.pointer && actor(target.pointer,world).id==target.id;
}

void __fastcall shortcutHook(void* self,void*,Address type,int slot) {
    const ErrorGuard error;
#ifdef _MSC_VER
    const auto caller=reinterpret_cast<Address>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<Address>(__builtin_return_address(0));
#endif
    const auto& abi=binding.quickCast;
    if(!enabled || GetCurrentThreadId()!=gameThread || reinterpret_cast<Address>(self)!=abi.manager ||
       (caller!=abi.inputReturn && caller!=abi.retryReturn)) {
        originalShortcut(self,type,slot);
        return;
    }

    const bool retry=caller==abi.retryReturn;
    const auto previous=pending;
    pending={};
    const auto player=value<Address>(binding.player);
    const auto world=value<Address>(abi.world);
    const auto worldWindow=value<Address>(abi.manager+ManagerWorldWindow);
    if(!player || !world || !worldWindow || value<Address>(player+ObjectWorld)!=world || !targetsActor(player,slot)) {
        originalShortcut(self,type,slot);
        return;
    }

    Target target;
    if(retry) {
        if(previous.slot==slot && previous.player==player && previous.world==world && previous.worldWindow==worldWindow) {
            if(!stillPresent(previous.target,world)) {
                write(worldWindow+PendingSkill,-1);
                return;
            }
            target=previous.target;
        }
    } else {
        target=hoveredActor(world,worldWindow);
    }

    Address selected=0;
    const auto selection=world+WorldSelection;
    const bool substitute=target.pointer && read(selection,selected) && write(selection,target.pointer);
    originalShortcut(self,type,slot);
    if(!substitute || value<Address>(abi.world)!=world)return;

    // Both native layers read this slot. Restore it after the synchronous call.
    if(value<Address>(selection)==target.pointer)write(selection,selected);
    if(value<Address>(binding.player)!=player || value<Address>(abi.manager+ManagerWorldWindow)!=worldWindow)return;
    int deferred=-1;
    if(read(worldWindow+PendingSkill,deferred) && deferred==slot)
        pending={player,world,worldWindow,slot,target};
}
}

bool updateNativeQuickCast(const ClientLayout& layout,bool wanted,HWND window) noexcept {
    const ErrorGuard error;
    if(!wanted){stopNativeQuickCast();return true;}
    if(!layout.quickCast.shortcut || (originalShortcut && binding.quickCast!=layout.quickCast))return false;
    if(!originalShortcut) {
        const auto status=MH_Initialize();
        if(status!=MH_OK && status!=MH_ERROR_ALREADY_INITIALIZED)return false;
        HMODULE module=nullptr;
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&updateNativeQuickCast),&module))return false;
        binding=layout;
        if(MH_CreateHook(reinterpret_cast<void*>(layout.quickCast.shortcut),reinterpret_cast<void*>(&shortcutHook),
            reinterpret_cast<void**>(&originalShortcut))!=MH_OK)return false;
    }
    gameThread=GetCurrentThreadId();
    gameWindow=window;
    if(!enabled)enabled=MH_EnableHook(reinterpret_cast<void*>(layout.quickCast.shortcut))==MH_OK;
    return enabled;
}

void stopNativeQuickCast() noexcept {
    if(!enabled)return;
    const ErrorGuard error;
    enabled=false;
    if(pending.target.pointer && value<Address>(binding.quickCast.world)==pending.world &&
       value<Address>(binding.player)==pending.player &&
       value<Address>(binding.quickCast.manager+ManagerWorldWindow)==pending.worldWindow) {
        int deferred=-1;
        if(read(pending.worldWindow+PendingSkill,deferred) && deferred==pending.slot)
            write(pending.worldWindow+PendingSkill,-1);
    }
    pending={};
    MH_DisableHook(reinterpret_cast<void*>(binding.quickCast.shortcut));
}
}
