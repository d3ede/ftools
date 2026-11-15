#include "sources/event_tap.hpp"
#include <windows.h>
#include <cassert>
#include <iostream>
#include <cstring>
#ifdef _MSC_VER
#include <intrin.h>
#endif

namespace {
struct Context { unsigned calls=0, value=0; void* archive=nullptr; };
#ifdef _MSC_VER
#define NOINLINE __declspec(noinline)
#else
#define NOINLINE __attribute__((noinline))
#endif
unsigned screenCalls=0,floatingCalls=0,chatCalls=0;
unsigned routes=5; // Native routing bits: floating text (1), center notice (4).
bool captureReceipt=false;
std::array<std::byte,0x80> receivedItem{};
std::uintptr_t notificationCaller=0;
volatile unsigned walletEmissions=0;
NOINLINE void __stdcall center(const char* text,unsigned color,unsigned notify,unsigned extra) {
    assert(std::strcmp(text,"loot")==0 && color==123 && notify==1 && extra==456);
    ++screenCalls;
}
NOINLINE void __stdcall floating(const char* text,unsigned color,unsigned extra) {
    assert(std::strcmp(text,"loot")==0 && color==123 && extra==456);
    ++floatingCalls;
}
NOINLINE void __thiscall notification(void*,const char* text,unsigned object,unsigned color,unsigned type,unsigned extra) {
#ifdef _MSC_VER
    notificationCaller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    notificationCaller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    assert(object==0 && type==0x600 && extra==456);
    ++chatCalls;
    using Sink=void (__stdcall*)(const char*,unsigned,unsigned,unsigned);
    Sink volatile sink=&center;
    using FloatingSink=void (__stdcall*)(const char*,unsigned,unsigned);
    FloatingSink volatile floatingSink=&floating;
    if(routes&1) floatingSink(text,color,extra);
    if(routes&4) sink(text,color,1,extra);
    assert(GetLastError()==4321);
}
NOINLINE void emit() {
    using Message=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned);
    Message volatile message=&notification;message(nullptr,"loot",0,123,0x600,456);
    assert(GetLastError()==4321);
}
NOINLINE void emitMoney() {
    walletEmissions=walletEmissions+1;
    using Message=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned);
    Message volatile message=&notification;message(nullptr,"loot",0,123,0x600,456);
    assert(GetLastError()==4321);
}
void record(void* pointer,unsigned value,void* archive,unsigned role) {
    auto& context=*static_cast<Context*>(pointer);
    ++context.calls;context.value=value+role;context.archive=archive;
}
NOINLINE void __thiscall hit(void* p,unsigned value,void* archive) {record(p,value,archive,0);}
NOINLINE void __thiscall death(void* p,unsigned value,void* archive) {record(p,value,archive,1);}
NOINLINE void __thiscall deserialize(void* p,void* archive) {if(!captureReceipt) record(p,0,archive,3);}
NOINLINE void __thiscall receipt(void* p,unsigned value,void* archive) {
    record(p,value,archive,2);
    if(captureReceipt) {
        using Method=void (__thiscall*)(void*,void*);
        Method volatile method=&deserialize;method(receivedItem.data(),archive);
    }
    emit();
}
NOINLINE void __thiscall money(void* p,unsigned value,void* archive) {record(p,value,archive,4);emitMoney();}
NOINLINE void __thiscall quantity(void* p,unsigned value,void* archive) {record(p,value,archive,5);}
NOINLINE void __thiscall experience(void* p,unsigned value,void* archive) {record(p,value,archive,6);}
NOINLINE void __thiscall itemUpdate(void* p,unsigned value,void* archive) {record(p,value,archive,7);}
}
int main() {
    using namespace ftools::source;
    std::array<std::byte,0x1200> player{};
    auto put=[&](unsigned at,unsigned value){std::memcpy(player.data()+at,&value,4);};
    put(0x170,5);put(0x2d4,19);put(0x320,7);put(0x11cc,100);
    std::uint32_t noPlayer=0;
    ClientLayout layout;
    layout.base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    layout.player=reinterpret_cast<std::uintptr_t>(&noPlayer);
    layout.handlers={reinterpret_cast<std::uintptr_t>(&hit),reinterpret_cast<std::uintptr_t>(&death),
        reinterpret_cast<std::uintptr_t>(&receipt),reinterpret_cast<std::uintptr_t>(&deserialize),
        reinterpret_cast<std::uintptr_t>(&money),reinterpret_cast<std::uintptr_t>(&quantity),
        reinterpret_cast<std::uintptr_t>(&experience),reinterpret_cast<std::uintptr_t>(&itemUpdate)};
    SetLastError(4321);emit();layout.receiptNotificationReturn=notificationCaller;
    emitMoney();layout.moneyNotificationReturn=notificationCaller;
    layout.notification=reinterpret_cast<std::uintptr_t>(&notification);
    layout.centerText=reinterpret_cast<std::uintptr_t>(&center);
    layout.floatingText=reinterpret_cast<std::uintptr_t>(&floating);
    assert(startEventTap(layout));
    auto invoke=[&]() {
        for(unsigned i=0;i<layout.handlers.size();++i) {
            Context context;
            SetLastError(4321);
            if(i==3) {
                using Method=void (__thiscall*)(void*,void*);
                Method volatile method=reinterpret_cast<Method>(layout.handlers[i]);method(&context,nullptr);
            } else {
                using Method=void (__thiscall*)(void*,unsigned,void*);
                Method volatile method=reinterpret_cast<Method>(layout.handlers[i]);method(&context,19,nullptr);
            }
            assert(context.calls==1 && context.value==(i==3 ? 3 : 19+i) && !context.archive);
            assert(GetLastError()==4321);
        }
    };
    invoke();
    // Reproduce both native routing preferences instead of assuming only the
    // center-notice branch can display loot. Chat must survive either choice.
    for(auto route:{1u,4u,5u}) {
        routes=route;
        const auto centerBefore=screenCalls,floatingBefore=floatingCalls,chatBefore=chatCalls;
        setLootNotificationsHidden(false);emit();
        assert(screenCalls==centerBefore+bool(route&4) && floatingCalls==floatingBefore+bool(route&1));
        setLootNotificationsHidden(true);emit();
        assert(screenCalls==centerBefore+bool(route&4) && floatingCalls==floatingBefore+bool(route&1));
        assert(chatCalls==chatBefore+2);
    }
    routes=5;
    setLootNotificationsHidden(true);
    auto before=screenCalls,chatBefore=chatCalls;
    emit();assert(screenCalls==before && floatingCalls==before && chatCalls==chatBefore+1);
    emitMoney();assert(screenCalls==before+1 && floatingCalls==before+1); // outside a confirmed wallet gain
    center("loot",123,1,456);floating("loot",123,456);assert(screenCalls==before+2 && floatingCalls==before+2); // unrelated on-screen message
    noPlayer=reinterpret_cast<std::uintptr_t>(player.data());
    std::array<unsigned,2> packet{10000,150};
    std::array<std::uintptr_t,4> archive{0,0,reinterpret_cast<std::uintptr_t>(packet.data()),reinterpret_cast<std::uintptr_t>(packet.data()+2)};
    using Method=void (__thiscall*)(void*,unsigned,void*);
    Method volatile wallet=&money;Context context;
    std::array<unsigned,1> destination{0};
    std::array<std::uintptr_t,4> receiptArchive{0,0,reinterpret_cast<std::uintptr_t>(destination.data()),reinterpret_cast<std::uintptr_t>(destination.data()+1)};
    unsigned itemId=42;std::int16_t quantity=3;
    std::memcpy(receivedItem.data()+8,&itemId,4);std::memcpy(receivedItem.data()+0x70,&quantity,2);
    captureReceipt=true;
    Method volatile receive=&receipt;
    before=screenCalls;chatBefore=chatCalls;
    receive(&context,19,receiptArchive.data());
    assert(screenCalls==before && floatingCalls==before && chatCalls==chatBefore+1);
    captureReceipt=false;
    before=screenCalls;chatBefore=chatCalls;
    wallet(&context,19,archive.data());assert(screenCalls==before && floatingCalls==before && chatCalls==chatBefore+1);
    EventTotals totals;assert(drainEventTap(19,7,totals)==Status::Ok && totals.sample().penya==50);
    assert(totals.sample().lootItems==1 && totals.sample().loot[0].itemId==42 && totals.sample().loot[0].quantity==3);
    packet[1]=80;wallet(&context,19,archive.data());assert(screenCalls==before+1 && floatingCalls==before+1); // expenses remain visible
    wallet(&context,20,archive.data());assert(screenCalls==before+2 && floatingCalls==before+2); // another actor
    packet[0]=38;wallet(&context,19,archive.data());assert(screenCalls==before+3 && floatingCalls==before+3); // another stat
    noPlayer=0;
    setLootNotificationsHidden(false);before=screenCalls;emit();assert(screenCalls==before+1 && floatingCalls==before+1);
    setLootNotificationsHidden(true);
    assert(!startEventTap(layout));
    stopEventTap();SetLastError(4321);before=screenCalls;emit();assert(screenCalls==before+1 && floatingCalls==before+1);invoke();
    auto changed=layout;changed.handlers[0]=layout.handlers[1];assert(!startEventTap(changed));
    changed=layout;changed.centerText=layout.notification;assert(!startEventTap(changed));
    changed=layout;changed.floatingText=layout.centerText;assert(!startEventTap(changed));
    before=screenCalls;
    assert(startEventTap(layout));invoke();
    assert(screenCalls==before+2 && floatingCalls==before+2); // detach resets filtering
    stopEventTap();
    std::cout<<"Resolved event targets: event and notification hooks, both native screen routes, selective screen filtering, chat/statistics preservation, thiscall/stdcall forwarding, last-error preservation, stop/restart and changed-binding rejection passed\n";
}
