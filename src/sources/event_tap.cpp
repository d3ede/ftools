#include "event_tap.hpp"
#include "touch_store.hpp"
#include "chat_timestamps_native.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <algorithm>
#include <cstring>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace ftools::source {
namespace {
constexpr std::size_t Capacity = 4096;
struct Record {
    std::uint32_t owner = 0, itemId = 0, quantity = 0;
    std::uint32_t character = 0;
    Attack attack{};
    bool receipt = false;
    bool money = false;
    bool inventory=false,experience=false;
    std::uint32_t previousQuantity=0;
    Change xp{};
};
SRWLOCK queueLock = SRWLOCK_INIT;
SRWLOCK touchLock = SRWLOCK_INIT;
// The event module is pinned. Keep the worker alive until process exit so DLL
// teardown never joins a thread under the Windows loader lock.
OptionStorage* optionStorage=nullptr;
TouchNotices touchNotices;
std::atomic<bool> touchNoticesPending{false};
struct TouchLock {
    TouchLock() { AcquireSRWLockExclusive(&touchLock); }
    ~TouchLock() { ReleaseSRWLockExclusive(&touchLock); }
};
std::array<Record, Capacity> queue{};
std::size_t queued = 0;
Status queueStatus = Status::Ok;
std::atomic<bool> enabled{false}, hideLootNotifications{false};
std::atomic<bool> leashCapture{false};
std::atomic<bool> shopClosureCapture{false};
struct ShopClosure { std::uint32_t character,world; std::uint64_t seller; std::uint32_t actor; };
std::array<ShopClosure,256> shopClosures{};
std::size_t shopClosureCount=0;
std::array<LeashContact,256> leashContacts{};
std::size_t leashCount=0;
bool leashOverflow=false;
thread_local bool moneyGain=false, lootNotification=false;
ClientLayout clientLayout;
std::uint32_t totalsOwner = 0;
HMODULE moduleReference = nullptr;
bool initialized = false, parked = false;
using Handler = void (__thiscall*)(void*, std::uint32_t, void*);
using Deserialize = void (__thiscall*)(void*, void*);
Handler originalHit = nullptr, originalDeath = nullptr, originalReceipt = nullptr;
Handler originalStat = nullptr;
Handler originalQuantity=nullptr,originalExperience=nullptr,originalItemUpdate=nullptr;
Handler originalRandomOption=nullptr,originalShopClose=nullptr;
Deserialize originalDeserialize = nullptr;
Deserialize originalTrade=nullptr;
std::atomic<std::uint64_t> tradeRevision{0};
void __fastcall tradeHook(void* self,void*,void* archive) {
    originalTrade(self,archive);
    const auto error=GetLastError();
    if(enabled.load(std::memory_order_acquire)) tradeRevision.fetch_add(1,std::memory_order_release);
    SetLastError(error);
}
using Notification = void (__thiscall*)(void*,const char*,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t);
using ExpandedNotification = void (__thiscall*)(void*,const char*,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t,std::uint32_t);
using FloatingText = void (__stdcall*)(const char*,std::uint32_t,std::uint32_t);
using CenterText = void (__stdcall*)(const char*,std::uint32_t,std::uint32_t,std::uint32_t);
Notification originalNotification=nullptr;
ExpandedNotification originalExpandedNotification=nullptr;
CenterText originalCenterText=nullptr;
FloatingText originalFloatingText=nullptr;
constexpr std::size_t RequiredTargets=ClientHandlerCount+3;
std::array<void*,RequiredTargets+3> targets{};
struct ScopedFlag {
    bool& flag; bool previous;
    ScopedFlag(bool& target,bool value) : flag(target),previous(target) {flag=value;}
    ~ScopedFlag() {flag=previous;}
};
void __fastcall notificationHook(void* self,void*,const char* text,std::uint32_t object,std::uint32_t color,std::uint32_t type,std::uint32_t extra) {
    ChatTimestampNotification timestamp(self,type);
#ifdef _MSC_VER
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    ScopedFlag scope(lootNotification,caller==clientLayout.receiptNotificationReturn ||
        (caller==clientLayout.moneyNotificationReturn && moneyGain));
    originalNotification(self,text,object,color,type,extra);
}
void __fastcall expandedNotificationHook(void* self,void*,const char* text,std::uint32_t object,
    std::uint32_t color,std::uint32_t type,std::uint32_t extra,std::uint32_t context) {
    ChatTimestampNotification timestamp(self,type);
#ifdef _MSC_VER
    const auto caller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    const auto caller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    ScopedFlag scope(lootNotification,caller==clientLayout.receiptNotificationReturn ||
        (caller==clientLayout.moneyNotificationReturn && moneyGain));
    originalExpandedNotification(self,text,object,color,type,extra,context);
}
bool hideLootPopup() noexcept {
    return enabled.load(std::memory_order_acquire) && hideLootNotifications.load(std::memory_order_relaxed) && lootNotification;
}
void __stdcall floatingTextHook(const char* text,std::uint32_t color,std::uint32_t extra) {
    if(hideLootPopup()) return;
    originalFloatingText(text,color,extra);
}
void __stdcall centerTextHook(const char* text,std::uint32_t color,std::uint32_t notify,std::uint32_t extra) {
    if(hideLootPopup()) return;
    originalCenterText(text,color,notify,extra);
}
std::size_t created = 0;
struct ReceiptContext {
    ReceiptContext* previous = nullptr;
    std::uint32_t owner = 0, character = 0, itemId = 0, quantity = 0, destination = UINT32_MAX;
    bool parsed = false;
};
thread_local ReceiptContext* receiptContext = nullptr;
bool bytes(std::uintptr_t ptr, void* output, std::size_t count) noexcept {
    if(ptr < 0x10000 || ptr > UINT32_MAX || count > 256 || std::uint64_t(ptr) + count > 0x100000000ull) return false;
    SIZE_T read = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(ptr), output, count, &read) && read == count;
}
template<class T> bool read(std::uintptr_t ptr, T& value) noexcept { return bytes(ptr, &value, sizeof value); }
struct LocalMemory final : Memory {
    bool read(std::uint32_t ptr,std::span<std::byte> output) const noexcept override { return bytes(ptr,output.data(),output.size()); }
};
void fault(Status status) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    queueStatus = status;
    ReleaseSRWLockExclusive(&queueLock);
}
void push(const Record& record) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    if(enabled.load(std::memory_order_relaxed)) {
        if(queued < queue.size()) queue[queued++] = record;
        else queueStatus = Status::Overflow;
    }
    ReleaseSRWLockExclusive(&queueLock);
}
bool player(std::uint32_t& pointer, std::uint32_t& id, std::uint32_t& character) noexcept {
    if(!read(clientLayout.player, pointer) || !pointer) return false;
    std::uint32_t type = 0, flags = 0;
    return read(pointer + 4, flags) && !(flags & 1) && read(pointer + 0x170, type) && type == 5 &&
        read(pointer + 0x2d4, id) && id && read(pointer + 0x320, character) && character;
}
bool payload(void* archive, void* output, std::size_t size) noexcept {
    std::array<std::uint32_t, 2> range{};
    if(!read(reinterpret_cast<std::uintptr_t>(archive) + 8, range) || range[1] < range[0] ||
       range[1] - range[0] < size || range[1] - range[0] > 1024 * 1024) return false;
    return bytes(range[0], output, size);
}
std::uint32_t object(std::uint32_t id) noexcept {
    using Lookup = int (__thiscall*)(void*, std::uint32_t, void**);
    auto lookup = reinterpret_cast<Lookup>(clientLayout.lookup);
    void* result = nullptr;
    if(!lookup(reinterpret_cast<void*>(clientLayout.objects), id, &result)) return 0;
    const auto ptr = reinterpret_cast<std::uintptr_t>(result);
    std::uint32_t type = 0, flags = 0;
    if(!read(ptr + 4, flags) || (flags & 1) || !read(ptr + 0x170, type) || type != 5) return 0;
    return static_cast<std::uint32_t>(ptr);
}
void captureLeash(std::uint32_t target,std::uint32_t id,std::uint32_t character,bool dead,bool incoming=false,bool damaging=true) noexcept {
    if(!leashCapture.load(std::memory_order_relaxed)) return;
    std::uint32_t marker=0,world=0;
    std::array<float,3> position{};
    if(!read(target+0x31c,marker) || marker || !read(target+0x16c,world) || !world ||
       !read(target+0x160,position) || !std::isfinite(position[1]) || !valid(LeashPoint{position[0],position[2]})) return;
    LeashContact contact{character,world,id,target,{position[0],position[2]},GetTickCount64()/1000.,dead,incoming,damaging};
    AcquireSRWLockExclusive(&queueLock);
    if(leashCapture.load(std::memory_order_relaxed)) {
        if(leashCount<leashContacts.size()) leashContacts[leashCount++]=contact;
        else leashOverflow=true;
    }
    ReleaseSRWLockExclusive(&queueLock);
}
void captureHit(std::uint32_t victim, void* archive) noexcept {
    std::uint32_t self = 0, id = 0, character = 0;
    if(!player(self, id, character)) return;
    struct Hit { std::uint32_t attacker; std::int32_t damage; std::uint32_t flags; } hit{};
    if(!payload(archive, &hit, sizeof hit)) { fault(Status::InvalidData); return; }
    if(victim != id && hit.attacker != id) return;
    const auto target=object(victim);
    if(!target || !object(hit.attacker)) return; // Match the native handler's validity checks.
    Record event; event.owner = id; event.character = character;
    event.attack = {victim, hit.attacker, hit.damage, hit.flags, false, true};
    std::uint32_t playerMarker=0;
    event.attack.victimKindKnown=read(target+0x31c,playerMarker);
    event.attack.victimIsNpc=playerMarker==0;
    const bool damaging=hit.damage>0 && ((hit.flags&AttackParry) || (hit.flags&0x400) || !(hit.flags&AttackMiss));
    if(hit.attacker==id) captureLeash(target,victim,character,false,false,damaging);
    if(victim==id && hit.attacker!=id) captureLeash(object(hit.attacker),hit.attacker,character,false,true);
    push(event);
}
void captureDeath(std::uint32_t victim, void* archive) noexcept {
    std::uint32_t self = 0, id = 0, character = 0;
    if(!player(self, id, character)) return;
    std::uint32_t attacker = 0;
    if(!payload(archive, &attacker, sizeof attacker)) { fault(Status::InvalidData); return; }
    if(victim != id && attacker != id) return;
    const auto target = object(victim);
    if(!target || !object(attacker)) return;
    std::int32_t hp = 0, displayed = 0, adjustment = 0;
    std::uint32_t characterId = 0;
    if(!read(target + 0x67c, hp) || !read(target + 0x1094, displayed) || !read(target + 0xf10, adjustment) ||
       !read(target + 0x31c, characterId)) { fault(Status::ReadError); return; }
    // This packet does not carry the last hit's critical flag. Match the native
    // final-damage display without inventing a noncritical outcome or overkill.
    const auto amount = displayed != INT32_MAX ? std::int64_t(displayed) : std::int64_t(hp) + adjustment;
    if(amount < 0 || amount > INT32_MAX) { fault(Status::InvalidData); return; }
    Record event; event.owner = id; event.character = character;
    event.attack = {victim, attacker, static_cast<std::int32_t>(amount), 0, characterId == 0, false,true,characterId==0};
    if(attacker==id && characterId==0) {
        std::uint32_t monster=0,worldPointer=0,worldId=0;std::array<float,3> position{};
        // Native GetProp indexes the mover catalog with CObj + 0x174.
        if(read(target+0x174,monster) && monster && monster<1000000 && read(target+0x16c,worldPointer) &&
           read(worldPointer,worldId) && worldId && worldId<1000000 && read(target+0x160,position) &&
           std::isfinite(position[0]) && std::isfinite(position[2]))
        {
            event.attack.death={victim,monster,worldId,position[0],position[2],GetTickCount64()};
            event.attack.death.channel=readServerChannel(LocalMemory{},clientLayout);
        }
    }
    if(attacker==id) captureLeash(target,victim,character,true);
    push(event);
}
void __fastcall hitHook(void* self, void*, std::uint32_t victim, void* archive) {
    const auto error = GetLastError();
    if(enabled.load(std::memory_order_acquire)) captureHit(victim, archive);
    SetLastError(error);
    originalHit(self, victim, archive);
}
void __fastcall deathHook(void* self, void*, std::uint32_t victim, void* archive) {
    const auto error = GetLastError();
    if(enabled.load(std::memory_order_acquire)) captureDeath(victim, archive);
    SetLastError(error);
    originalDeath(self, victim, archive);
}
void __fastcall deserializeHook(void* item, void*, void* archive) {
    originalDeserialize(item, archive);
    const auto error = GetLastError();
    auto* context = receiptContext;
    if(enabled.load(std::memory_order_acquire) && context && !context->parsed) {
        std::int16_t quantity = 0;
        if(!read(reinterpret_cast<std::uintptr_t>(item) + 8, context->itemId) ||
           !read(reinterpret_cast<std::uintptr_t>(item) + 0x70, quantity) ||
           !payload(archive, &context->destination, sizeof context->destination) || quantity <= 0) {
            fault(Status::InvalidData);
        } else { context->quantity = quantity; context->parsed = true; }
    }
    SetLastError(error);
}
void __fastcall receiptHook(void* self, void*, std::uint32_t receiver, void* archive) {
    ReceiptContext context;
    context.previous = receiptContext;
    const auto before = GetLastError();
    std::uint32_t pointer = 0;
    if(enabled.load(std::memory_order_acquire)) player(pointer, context.owner, context.character);
    receiptContext = &context;
    SetLastError(before);
    originalReceipt(self, receiver, archive);
    const auto after = GetLastError();
    receiptContext = context.previous;
    if(context.owner && context.parsed && context.destination == 0) {
        Record event; event.owner = context.owner; event.character = context.character; event.receipt = true;
        event.itemId = context.itemId; event.quantity = context.quantity;
        push(event);
    }
    SetLastError(after);
}
void __fastcall statHook(void* self, void*, std::uint32_t receiver, void* archive) {
    const auto error = GetLastError();
    ScopedFlag gainScope(moneyGain,false);
    if(enabled.load(std::memory_order_acquire)) {
        std::uint32_t pointer = 0, id = 0, character = 0;
        std::array<std::uint32_t, 2> update{};
        if(player(pointer, id, character) && receiver == id && payload(archive, update.data(), sizeof update) && update[0] == 10000) {
            Record event; event.owner = id; event.character = character; event.money = true;
            if(read(pointer + 0x11cc, event.itemId)) {
                event.quantity = static_cast<std::int32_t>(update[1]) < 0 ? 0 : update[1];
                moneyGain=event.quantity>event.itemId;
                push(event);
            } else fault(Status::ReadError);
        }
    }
    SetLastError(error);
    originalStat(self, receiver, archive);
}
void __fastcall quantityHook(void* self,void*,std::uint32_t receiver,void* archive) {
    const auto beforeError=GetLastError();
    struct Quantity {std::uint8_t bag,slot;std::uint16_t count;} update{};
    const LocalMemory memory; InventorySlot before;
    const bool capture=enabled.load(std::memory_order_acquire) && payload(archive,&update,sizeof update) && update.bag==0 &&
        readMainInventorySlot(memory,clientLayout,update.slot,before) && before.owner==receiver && before.itemId && before.quantity;
    SetLastError(beforeError); originalQuantity(self,receiver,archive);
    const auto afterError=GetLastError();
    if(capture) {
        InventorySlot after; Change change;
        if(readMainInventorySlot(memory,clientLayout,update.slot,after) && confirmedInventoryChange(before,after,change)) {
            Record event;event.owner=before.owner;event.character=before.character;event.inventory=true;
            event.itemId=before.itemId;event.quantity=after.quantity;event.previousQuantity=before.quantity;push(event);
        }
    }
    SetLastError(afterError);
}
void __fastcall itemUpdateHook(void* self,void*,std::uint32_t receiver,void* archive) {
    const auto beforeError=GetLastError();
    std::array<std::byte,15> packet{}; std::uint32_t slot=0;
    const LocalMemory memory; InventorySlot before;
    const bool capture=enabled.load(std::memory_order_acquire) && payload(archive,packet.data(),packet.size()) &&
        decodeMainInventoryUpdate(packet,slot) && readMainInventorySlot(memory,clientLayout,slot,before) &&
        before.owner==receiver && before.itemId && before.quantity;
    SetLastError(beforeError); originalItemUpdate(self,receiver,archive);
    const auto afterError=GetLastError();
    if(capture) {
        InventorySlot after; Change change;
        if(readMainInventorySlot(memory,clientLayout,slot,after) && confirmedInventoryChange(before,after,change)) {
            Record event;event.owner=before.owner;event.character=before.character;event.inventory=true;
            event.itemId=before.itemId;event.quantity=after.quantity;event.previousQuantity=before.quantity;push(event);
        }
    }
    SetLastError(afterError);
}
void __fastcall randomOptionHook(void* self,void*,std::uint32_t receiver,void* archive) {
    const auto beforeError=GetLastError();
    const LocalMemory memory;
    std::array<std::byte,10> packet{};
    RandomOptionUpdate update;
    TouchTarget before;
    std::uint32_t pointer=0,id=0,character=0;
    const bool capture=enabled.load(std::memory_order_acquire) && payload(archive,packet.data(),packet.size()) &&
        decodeRandomOptionUpdate(packet,update) && player(pointer,id,character) && id==receiver &&
        readTouchTarget(memory,clientLayout,pointer,character,update.slot,before);
    SetLastError(beforeError);
    originalRandomOption(self,receiver,archive);
    const auto afterError=GetLastError();
    TouchTarget after;
    std::uint32_t part=0;
    TouchRoll roll;
    AwakeningResult awakening;
    if(capture && player(pointer,id,character) && id==receiver &&
       readTouchTarget(memory,clientLayout,pointer,character,update.slot,after) && before==after &&
       readAppliedOptionPart(memory,clientLayout,after,update.option,part)) {
        const bool touch=decodeTouch(part,update.option,roll);
        if(touch || decodeAwakening(part,update.option,awakening)) {
            // Each accepted update counts once, including repeated results.
            const TouchLock lock;
            if(enabled.load(std::memory_order_relaxed) && player(pointer,id,character) && id==receiver &&
               pointer==after.player && character==after.character) {
                if(touch) {
                    touchNotices.push(character,{roll,GetTickCount64()});
                    touchNoticesPending.store(true,std::memory_order_release);
                }
                try {
                    if(touch) optionStorage->record(character,after.itemId,roll);
                    else optionStorage->record(character,after.itemId,awakening.bonuses());
                } catch(...) {}
            }
        }
    }
    SetLastError(afterError);
}
void __fastcall experienceHook(void* self,void*,std::uint32_t receiver,void* archive) {
    const auto beforeError=GetLastError();
    std::uint32_t pointer=0,id=0,character=0;
    std::array<std::uint32_t,3> before{},after{};
    const bool capture=enabled.load(std::memory_order_acquire) && player(pointer,id,character) && receiver==id && read(pointer+0x64c,before);
    SetLastError(beforeError);originalExperience(self,receiver,archive);
    const auto afterError=GetLastError();
    if(capture && read(pointer+0x64c,after)) {
        Record event;event.owner=id;event.character=character;event.experience=true;
        const auto beforeXp=std::uint64_t(before[1])|(std::uint64_t(before[2])<<32);
        const auto afterXp=std::uint64_t(after[1])|(std::uint64_t(after[2])<<32);
        const LocalMemory memory;
        if(experienceDifference(memory,clientLayout,before[0],beforeXp,after[0],afterXp,event.xp)) {
            if(event.xp.amount) push(event);
        } else fault(Status::InvalidData);
    }
    SetLastError(afterError);
}
void __fastcall shopCloseHook(void* self,void*,std::uint32_t actor,void* archive) {
    const auto beforeError=GetLastError();
    const LocalMemory memory;
    std::uint32_t selfPointer=0,selfActor=0,character=0,world=0,sellerPointer=0;
    std::uint8_t closing=0;
    ShopSign sign;
    if(shopClosureCapture.load(std::memory_order_relaxed) && payload(archive,&closing,sizeof closing) && closing &&
       player(selfPointer,selfActor,character) && actor!=selfActor && read(selfPointer+0x16c,world)) {
        sellerPointer=object(actor);
        sign=readShopSign(memory,sellerPointer);
    }
    SetLastError(beforeError);
    originalShopClose(self,actor,archive);
    const auto afterError=GetLastError();
    std::uint32_t titleLength=0;
    if(sign && sign.world==world && shopSellerIdentity(memory,sellerPointer)==sign.seller &&
       read(sellerPointer+0xc48,titleLength) && !titleLength) {
        AcquireSRWLockExclusive(&queueLock);
        if(shopClosureCapture.load(std::memory_order_relaxed) && shopClosureCount<shopClosures.size())
            shopClosures[shopClosureCount++]={character,world,sign.seller,actor};
        ReleaseSRWLockExclusive(&queueLock);
    }
    SetLastError(afterError);
}
bool cleanup() noexcept {
    enabled.store(false, std::memory_order_release);
    setLeashCapture(false);
    setShopClosureCapture(false);
    hideLootNotifications.store(false,std::memory_order_relaxed);
    bool ok = true;
    for(std::size_t i = 0; i < created; ++i) {
        const auto status = MH_DisableHook(targets[i]);
        if(status != MH_OK && status != MH_ERROR_DISABLED) ok = false;
    }
    // Keep disabled trampolines and the pinned module until process exit: a
    // native callback can already be forwarding while another thread stops us.
    // No callback, trampoline or return address can then become unmapped.
    if(!ok) parked = true;
    return ok;
}
}
std::uint64_t tradeGeneration() noexcept {return tradeRevision.load(std::memory_order_acquire);}
bool startEventTap(const ClientLayout& layout, const std::filesystem::path& touchDirectory) {
    const auto targetCount=RequiredTargets+(layout.randomOptionUpdate!=0)+(layout.shops.closeHandler!=0)+(layout.trade.receive!=0);
    if(enabled.load() || parked || (initialized && (clientLayout != layout || created != targetCount))) return false;
    if(!initialized) {
        clientLayout = layout; // Immutable once native callbacks can read the binding.
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&startEventTap), &moduleReference)) return false;
        const auto init = MH_Initialize();
        if(init != MH_OK && init != MH_ERROR_ALREADY_INITIALIZED) return false;
        initialized = true;
        for(std::size_t i=0;i<ClientHandlerCount;++i) targets[i]=reinterpret_cast<void*>(clientLayout.handlers[i]);
        targets[ClientHandlerCount]=reinterpret_cast<void*>(clientLayout.notification);
        targets[ClientHandlerCount+1]=reinterpret_cast<void*>(clientLayout.centerText);
        targets[ClientHandlerCount+2]=reinterpret_cast<void*>(clientLayout.floatingText);
        std::array<void*,RequiredTargets+3> detours{reinterpret_cast<void*>(&hitHook), reinterpret_cast<void*>(&deathHook),
            reinterpret_cast<void*>(&receiptHook), reinterpret_cast<void*>(&deserializeHook), reinterpret_cast<void*>(&statHook),
            reinterpret_cast<void*>(&quantityHook),reinterpret_cast<void*>(&experienceHook),reinterpret_cast<void*>(&itemUpdateHook),
            reinterpret_cast<void*>(&notificationHook),reinterpret_cast<void*>(&centerTextHook),reinterpret_cast<void*>(&floatingTextHook)};
        std::array<void**,RequiredTargets+3> originals{reinterpret_cast<void**>(&originalHit), reinterpret_cast<void**>(&originalDeath),
            reinterpret_cast<void**>(&originalReceipt), reinterpret_cast<void**>(&originalDeserialize), reinterpret_cast<void**>(&originalStat),
            reinterpret_cast<void**>(&originalQuantity),reinterpret_cast<void**>(&originalExperience),reinterpret_cast<void**>(&originalItemUpdate),
            reinterpret_cast<void**>(&originalNotification),reinterpret_cast<void**>(&originalCenterText),reinterpret_cast<void**>(&originalFloatingText)};
        if(layout.expandedWindows) {
            detours[ClientHandlerCount]=reinterpret_cast<void*>(&expandedNotificationHook);
            originals[ClientHandlerCount]=reinterpret_cast<void**>(&originalExpandedNotification);
        }
        auto optionalTarget=RequiredTargets;
        if(layout.randomOptionUpdate) {
            targets[optionalTarget]=reinterpret_cast<void*>(layout.randomOptionUpdate);
            detours[optionalTarget]=reinterpret_cast<void*>(&randomOptionHook);
            originals[optionalTarget++]=reinterpret_cast<void**>(&originalRandomOption);
        }
        if(layout.shops.closeHandler) {
            targets[optionalTarget]=reinterpret_cast<void*>(layout.shops.closeHandler);
            detours[optionalTarget]=reinterpret_cast<void*>(&shopCloseHook);
            originals[optionalTarget++]=reinterpret_cast<void**>(&originalShopClose);
        }
        if(layout.trade.receive) {
            targets[optionalTarget]=reinterpret_cast<void*>(layout.trade.receive);
            detours[optionalTarget]=reinterpret_cast<void*>(&tradeHook);
            originals[optionalTarget]=reinterpret_cast<void**>(&originalTrade);
        }
        for(std::size_t i = 0; i < targetCount; ++i) {
            if(MH_CreateHook(targets[i], detours[i], originals[i]) != MH_OK) { cleanup(); return false; }
            ++created;
        }
    }
    if(layout.randomOptionUpdate) {
        const TouchLock lock;
        if(!optionStorage) optionStorage=new OptionStorage;
        optionStorage->setDirectory(touchDirectory);
        touchNotices={};
        touchNoticesPending.store(false,std::memory_order_relaxed);
    }
    for(std::size_t i=0;i<created;++i) if(MH_QueueEnableHook(targets[i]) != MH_OK) { cleanup(); return false; }
    AcquireSRWLockExclusive(&queueLock); queued = 0; queueStatus = Status::Ok; totalsOwner = 0; ReleaseSRWLockExclusive(&queueLock);
    enabled.store(true, std::memory_order_release);
    if(MH_ApplyQueued() != MH_OK) { cleanup(); return false; }
    return true;
}
namespace {
template<class Statistics> bool readOptions(Statistics& output,bool& storageError) noexcept {
    output={};
    storageError=false;
    if(!enabled.load(std::memory_order_acquire) || !clientLayout.randomOptionUpdate) return false;
    const TouchLock lock;
    std::uint32_t pointer=0,id=0,character=0;
    if(!player(pointer,id,character)) return false;
    try {
        const auto state=optionStorage->read(character,output);
        storageError=state==OptionRead::Error;
        return state!=OptionRead::Loading;
    } catch(...) {
        storageError=true;
        return true;
    }
}
}
bool readEventTouches(TouchStatistics& output, bool& storageError) noexcept {
    return readOptions(output,storageError);
}
void drainEventTouchNotices(TouchNotices& output) noexcept {
    if(!touchNoticesPending.load(std::memory_order_acquire)) return;
    const TouchLock lock;
    std::uint32_t pointer=0,id=0,character=0;
    if(enabled.load(std::memory_order_relaxed) && player(pointer,id,character) && character==touchNotices.character())
        for(const auto& notice:touchNotices.entries()) output.push(character,notice);
    touchNotices={};
    touchNoticesPending.store(false,std::memory_order_relaxed);
}
bool readEventAwakenings(AwakeningStatistics& output, bool& storageError) noexcept {
    return readOptions(output,storageError);
}
void setLootNotificationsHidden(bool hidden) noexcept {hideLootNotifications.store(hidden,std::memory_order_relaxed);}
void setShopClosureCapture(bool active) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    shopClosureCapture.store(active,std::memory_order_relaxed);
    if(!active) shopClosureCount=0;
    ReleaseSRWLockExclusive(&queueLock);
}
void drainShopClosures(ShopVisits& visits) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    for(std::size_t i=0;i<shopClosureCount;++i) {
        const auto& event=shopClosures[i];
        visits.close(event.character,event.world,event.seller,event.actor);
    }
    shopClosureCount=0;
    ReleaseSRWLockExclusive(&queueLock);
}
void setLeashCapture(bool active) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    if(leashCapture.load(std::memory_order_relaxed)!=active || !active) {leashCount=0;leashOverflow=false;}
    leashCapture.store(active,std::memory_order_relaxed);
    ReleaseSRWLockExclusive(&queueLock);
}
bool drainLeashContacts(std::span<LeashContact> output,std::size_t& count) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    const bool complete=!leashOverflow && leashCount<=output.size();
    count=std::min(leashCount,output.size());
    std::copy_n(leashContacts.begin(),count,output.begin());
    leashCount=0;leashOverflow=false;
    ReleaseSRWLockExclusive(&queueLock);
    return complete;
}
void stopEventTap() noexcept {
    if(initialized && !parked) cleanup();
}
bool flushOptionStatistics(std::chrono::milliseconds timeout) noexcept {
    OptionStorage* storage=nullptr;
    {
        const TouchLock lock;
        storage=optionStorage;
    }
    try { return !storage || storage->flush(timeout); }
    catch(...) { return false; }
}
Status drainEventTap(std::uint32_t playerId, std::uint32_t characterId, EventTotals& totals) noexcept {
    AcquireSRWLockExclusive(&queueLock);
    auto result = queueStatus;
    if(result == Status::Ok) {
        if(totalsOwner != characterId) { totals.reset(playerId); totalsOwner = characterId; }
        for(std::size_t i = 0; i < queued; ++i) {
            const auto& event = queue[i];
            if(event.character != characterId) continue;
            totals.switchObjectId(event.owner);
            const bool ok = event.receipt ? totals.receipt(event.itemId, event.quantity) :
                event.money ? totals.money(event.itemId,event.quantity) :
                event.inventory ? totals.inventory(event.itemId,event.previousQuantity,event.quantity) :
                event.experience ? totals.experience(event.xp.amount,event.xp.gain,event.xp.percent) : totals.attack(event.attack);
            if(!ok) { result = queueStatus = Status::Overflow; break; }
        }
        totals.switchObjectId(playerId);
    }
    queued = 0;
    ReleaseSRWLockExclusive(&queueLock);
    return result;
}
}
