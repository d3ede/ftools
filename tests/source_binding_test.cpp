#include "sources/event_tap.hpp"
#include "touch_store.hpp"
#include <windows.h>
#include <cassert>
#include <iostream>
#include <cstring>
#include <fstream>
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
bool captureReceipt=false,expandedNotifications=false;
std::array<std::byte,0x80> receivedItem{};
std::uintptr_t notificationCaller=0;
volatile unsigned walletEmissions=0;
void* lookupPlayer=nullptr;
void* lookupMob=nullptr;
NOINLINE int __thiscall lookup(void*,unsigned id,void** output) {
    *output=id==19 ? lookupPlayer : id==20 ? lookupMob : nullptr;
    return *output!=nullptr;
}
NOINLINE void __stdcall center(const char* text,unsigned color,unsigned notify,unsigned extra) {
    assert(std::strcmp(text,"loot")==0 && color==123 && notify==1 && extra==456);
    ++screenCalls;
}
NOINLINE void __stdcall floating(const char* text,unsigned color,unsigned extra) {
    assert(std::strcmp(text,"loot")==0 && color==123 && extra==456);
    ++floatingCalls;
}
void notificationBody(const char* text,unsigned object,unsigned color,unsigned type,unsigned extra) {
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
NOINLINE void __thiscall notification(void*,const char* text,unsigned object,unsigned color,unsigned type,unsigned extra) {
#ifdef _MSC_VER
    notificationCaller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    notificationCaller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    notificationBody(text,object,color,type,extra);
}
NOINLINE void __thiscall notificationExpanded(void*,const char* text,unsigned object,unsigned color,unsigned type,unsigned extra,unsigned context) {
#ifdef _MSC_VER
    notificationCaller=reinterpret_cast<std::uintptr_t>(_ReturnAddress());
#else
    notificationCaller=reinterpret_cast<std::uintptr_t>(__builtin_return_address(0));
#endif
    assert(context==789);
    notificationBody(text,object,color,type,extra);
}

NOINLINE void emit() {
    using Message=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned);
    if(expandedNotifications) {
        using Expanded=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned,unsigned);
        Expanded volatile message=&notificationExpanded;message(nullptr,"loot",0,123,0x600,456,789);
    } else {Message volatile message=&notification;message(nullptr,"loot",0,123,0x600,456);}
    assert(GetLastError()==4321);
}
NOINLINE void emitMoney() {
    walletEmissions=walletEmissions+1;
    using Message=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned);
    if(expandedNotifications) {
        using Expanded=void (__thiscall*)(void*,const char*,unsigned,unsigned,unsigned,unsigned,unsigned);
        Expanded volatile message=&notificationExpanded;message(nullptr,"loot",0,123,0x600,456,789);
    } else {Message volatile message=&notification;message(nullptr,"loot",0,123,0x600,456);}
    assert(GetLastError()==4321);
}
void record(void* pointer,unsigned value,void* archive,unsigned role) {
    auto& context=*static_cast<Context*>(pointer);
    ++context.calls;context.value=value+role;context.archive=archive;
}
NOINLINE void __thiscall hit(void* p,unsigned value,void* archive) {record(p,value,archive,0);}
NOINLINE void __thiscall death(void* p,unsigned value,void* archive) {record(p,value,archive,1);}
NOINLINE void __thiscall deserialize(void* p,void* archive) {if(!captureReceipt) record(p,0,archive,3);}
NOINLINE void __thiscall tradeResponse(void* p,void* archive) {
    assert(GetLastError()==4321);record(p,0,archive,3);SetLastError(9876);
}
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
std::array<std::byte,0xc8> touchedItem{};
NOINLINE void __thiscall randomOption(void* p,unsigned value,void* archive) {
    assert(GetLastError()==4321);
    record(p,value,archive,8);
    const auto* range=static_cast<std::uintptr_t*>(archive);
    if(value==19 && range && range[3]-range[2]>=10) {
        const auto* update=reinterpret_cast<const std::byte*>(range[2]);
        if(update[0]==std::byte{0} && update[1]==std::byte{10}) std::memcpy(touchedItem.data()+0x80,update+2,8);
    }
    SetLastError(9876);
}
NOINLINE void __thiscall closeShop(void* p,unsigned actor,void* archive) {
    assert(GetLastError()==4321);
    record(p,actor,archive,9);
    const auto* range=static_cast<const std::uintptr_t*>(archive);
    if(actor==20 && lookupMob && range && range[3]>range[2] && *reinterpret_cast<const std::uint8_t*>(range[2])) {
        const std::uint32_t empty=0;
        std::memcpy(static_cast<std::byte*>(lookupMob)+0xc48,&empty,sizeof empty);
    }
    SetLastError(9876);
}
}
int main(int argc, char** argv) {
    using namespace ftools::source;
    assert(argc==2 || (argc==3 && std::strcmp(argv[2],"--expanded")==0));
    expandedNotifications=argc==3;
    const auto directory=std::filesystem::path(argv[1])/
        (std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64()));
    assert(std::filesystem::create_directories(directory));
    std::array<std::byte,0x1200> player{};
    auto put=[&](unsigned at,unsigned value){std::memcpy(player.data()+at,&value,4);};
    put(0x170,5);put(0x2d4,19);put(0x320,7);put(0x11cc,100);
    std::uint32_t noPlayer=0;
    ClientLayout layout;
    layout.base=reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    layout.player=reinterpret_cast<std::uintptr_t>(&noPlayer);
    layout.lookup=reinterpret_cast<std::uintptr_t>(&lookup);
    layout.handlers={reinterpret_cast<std::uintptr_t>(&hit),reinterpret_cast<std::uintptr_t>(&death),
        reinterpret_cast<std::uintptr_t>(&receipt),reinterpret_cast<std::uintptr_t>(&deserialize),
        reinterpret_cast<std::uintptr_t>(&money),reinterpret_cast<std::uintptr_t>(&quantity),
        reinterpret_cast<std::uintptr_t>(&experience),reinterpret_cast<std::uintptr_t>(&itemUpdate)};
    SetLastError(4321);emit();layout.receiptNotificationReturn=notificationCaller;
    emitMoney();layout.moneyNotificationReturn=notificationCaller;
    layout.notification=expandedNotifications ? reinterpret_cast<std::uintptr_t>(&notificationExpanded):reinterpret_cast<std::uintptr_t>(&notification);
    layout.expandedWindows=expandedNotifications;
    layout.centerText=reinterpret_cast<std::uintptr_t>(&center);
    layout.floatingText=reinterpret_cast<std::uintptr_t>(&floating);
    layout.randomOptionUpdate=reinterpret_cast<std::uintptr_t>(&randomOption);
    layout.shops.closeHandler=reinterpret_cast<std::uintptr_t>(&closeShop);
    layout.trade.receive=reinterpret_cast<std::uintptr_t>(&tradeResponse);
    std::array<std::byte,0xac> property{};
    const unsigned costumeId=42, costumePart=26;
    std::memcpy(touchedItem.data()+8,&costumeId,4);
    std::memcpy(property.data(),&costumeId,4);
    std::memcpy(property.data()+0xa8,&costumePart,4);
    std::array<std::uintptr_t,43> properties{};
    properties[costumeId]=reinterpret_cast<std::uintptr_t>(property.data());
    auto table=reinterpret_cast<std::uintptr_t>(properties.data());
    std::uint32_t propertyCount=properties.size();
    layout.items=reinterpret_cast<std::uintptr_t>(&table);
    layout.itemCount=reinterpret_cast<std::uintptr_t>(&propertyCount);
    put(0xa28,1);put(0xa2c,reinterpret_cast<std::uintptr_t>(touchedItem.data()));
    assert(startEventTap(layout,directory));
    {
        Context c;using Response=void (__thiscall*)(void*,void*);Response volatile response=&tradeResponse;
        const auto before=tradeGeneration();SetLastError(4321);response(&c,&c);
        assert(c.calls==1 && c.archive==&c && tradeGeneration()==before+1 && GetLastError()==9876);
    }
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
    Method volatile touch=&randomOption;
    std::array<std::byte,10> touchPacket{std::byte{0},std::byte{10}};
    std::array<std::uintptr_t,4> touchArchive{0,0,reinterpret_cast<std::uintptr_t>(touchPacket.data()),
        reinterpret_cast<std::uintptr_t>(touchPacket.data()+touchPacket.size())};
    const auto rollTouch=[&](std::uint64_t packed,unsigned receiver=19) {
        std::memcpy(touchPacket.data()+2,&packed,sizeof packed);
        SetLastError(4321);
        const auto calls=context.calls;
        touch(&context,receiver,touchArchive.data());
        assert(context.calls==calls+1 && context.value==receiver+8 && context.archive==touchArchive.data());
        assert(GetLastError()==9876);
        SetLastError(4321);
    };
    using ftools::TouchProperty;
    const auto pve=static_cast<std::size_t>(TouchProperty::MonsterDamage);
    const auto attackSpeed=static_cast<std::size_t>(TouchProperty::AttackSpeed);
    ftools::TouchStatistics touches;
    bool storageError=false;
    using namespace std::chrono_literals;
    const auto flushOptions=[] {
        const auto error=GetLastError();
        assert(flushOptionStatistics(3s));
        SetLastError(error);
    };
    const auto readTouches=[&] {
        if(!readEventTouches(touches,storageError)) flushOptions();
        return readEventTouches(touches,storageError) && !storageError;
    };
    assert(readTouches() && !touches.total);
    constexpr std::uint64_t pve2=((79<<10)|2)<<8;
    rollTouch(pve2);rollTouch(pve2);
    assert(readTouches() && touches.total==2 && touches.itemCount==1);
    assert(touches.items[0].id==costumeId && touches.items[0].count==2 && touches.rolls[pve][1]==2);
    ftools::TouchNotices notices;
    drainEventTouchNotices(notices);
    assert(notices.character()==7 && notices.entries().size()==2);
    for(const auto& notice:notices.entries()) assert(notice.roll.property==TouchProperty::MonsterDamage && notice.roll.tier==1);
    drainEventTouchNotices(notices);
    assert(notices.entries().size()==2);
    const auto expiration=notices.entries().back().atMs+ftools::TouchNotices::LifetimeMs;
    notices.advance(expiration-100);
    assert(notices.alpha(notices.entries().back(),true)<1 && notices.alpha(notices.entries().back(),false)==1);
    notices.advance(expiration);
    assert(notices.entries().empty());
    rollTouch(pve2,20);
    rollTouch(0); // removal
    rollTouch(pve2|(pve2<<18)); // multiple options
    rollTouch(pve2|(UINT64_C(1)<<61)); // disabled options
    rollTouch(pve2|(UINT64_C(0x200)<<8)); // negative
    rollTouch(((79<<10)|4)<<8); // unavailable tier
    rollTouch(((24<<10)|60)<<8);
    assert(readTouches() && touches.total==3 && touches.rolls[attackSpeed][1]==1);
    drainEventTouchNotices(notices);
    assert(notices.entries().size()==1 && notices.entries().front().roll.property==TouchProperty::AttackSpeed);
    notices={};
    const unsigned armorPart=10;
    std::memcpy(property.data()+0xa8,&armorPart,4);
    rollTouch(pve2);
    assert(readTouches() && touches.total==3);
    std::memcpy(property.data()+0xa8,&costumePart,4);
    put(0x320,8);
    const auto lockPath=directory/L"touches-8.tsv.lock";
    const auto lock=CreateFileW(lockPath.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(lock!=INVALID_HANDLE_VALUE);
    rollTouch(pve2); // count the first event even before a poll for the new character
    assert(readEventTouches(touches,storageError) && touches.total==1);
    flushOptions();
    assert(readEventTouches(touches,storageError) && storageError && touches.total==1);
    for(unsigned i=0;i<64;++i) rollTouch(pve2);
    assert(readEventTouches(touches,storageError) && storageError && touches.total==65);
    assert(!std::filesystem::exists(directory/L"touches-8.tsv"));
    drainEventTouchNotices(notices);
    assert(notices.character()==8 && notices.entries().size()==3);
    rollTouch(((1<<10)|20)<<8);
    put(0x320,7);
    notices.keepCharacter(7);
    drainEventTouchNotices(notices);
    assert(notices.entries().empty());
    assert(readTouches() && touches.total==3 && touches.rolls[pve][1]==2);
    assert(CloseHandle(lock));
    const auto retryDeadline=GetTickCount64()+3000;
    // The worker retries without a render poll or a new event for character 8.
    while(!std::filesystem::exists(directory/L"touches-8.tsv") && GetTickCount64()<retryDeadline) Sleep(10);
    assert(std::filesystem::exists(directory/L"touches-8.tsv"));
    flushOptions();
    assert(readTouches() && touches.total==3);
    ftools::OptionStorage disk;
    disk.setDirectory(directory);
    disk.read(8,touches);
    disk.read(7,touches);
    assert(disk.flush(3s));
    assert(disk.read(8,touches)==ftools::OptionRead::Ready && touches.total==66 && touches.rolls[pve][1]==65);
    assert(disk.read(7,touches)==ftools::OptionRead::Ready && touches.total==3 && touches.items[0].count==3);
    disk.record(7,costumeId,{TouchProperty::MonsterDamage,1}); // independent writer, same character
    assert(disk.flush(3s));

    using ftools::AwakeningProperty;
    const auto strength=static_cast<std::size_t>(AwakeningProperty::Strength);
    const auto defense=static_cast<std::size_t>(AwakeningProperty::Defense);
    const auto awakeningSpeed=static_cast<std::size_t>(AwakeningProperty::AttackSpeed);
    ftools::AwakeningStatistics awakenings;
    const auto readAwakenings=[&] {
        if(!readEventAwakenings(awakenings,storageError)) flushOptions();
        return readEventAwakenings(awakenings,storageError) && !storageError;
    };
    assert(readAwakenings() && !awakenings.total);
    constexpr std::uint64_t str10=((1<<10)|10)<<8, def5=((26<<10)|5)<<8, speed19=((24<<10)|380)<<8;
    constexpr auto triple=str10|(str10<<18)|(def5<<36);
    rollTouch(triple); // costumes cannot receive an equipment awakening
    assert(readAwakenings() && !awakenings.total);
    std::memcpy(property.data()+0xa8,&armorPart,4);
    rollTouch(speed19);
    rollTouch(str10|(def5<<18));
    rollTouch(triple);
    rollTouch(triple); // an identical confirmed update is another application
    rollTouch(triple,20);
    rollTouch(0);
    rollTouch(str10|(def5<<36)); // gap in the slots
    rollTouch(str10|((def5|(UINT64_C(0x200)<<8))<<18)); // reject the entire result
    rollTouch(str10|(pve2<<18)); // a Touch-only property
    rollTouch(triple|(UINT64_C(1)<<61));
    assert(readAwakenings() && awakenings.total==4 && awakenings.bonusTotal==9);
    assert(awakenings.itemCount==1 && awakenings.items[0].id==costumeId && awakenings.items[0].count==4);
    assert(awakenings.rolls[strength][3]==5 && awakenings.rolls[defense][0]==3 && awakenings.rolls[awakeningSpeed][9]==1);
    drainEventTouchNotices(notices);
    assert(notices.entries().empty());
    assert(readTouches() && touches.total==3); // awakenings do not modify the cached Touch totals
    put(0x320,8);
    assert(readAwakenings() && !awakenings.total);
    const auto awakeningLockPath=directory/L"awakenings-8.tsv.lock";
    const auto awakeningLock=CreateFileW(awakeningLockPath.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
    assert(awakeningLock!=INVALID_HANDLE_VALUE);
    rollTouch(triple);
    flushOptions();
    assert(readEventAwakenings(awakenings,storageError) && storageError && awakenings.total==1 && awakenings.bonusTotal==3);
    assert(CloseHandle(awakeningLock));
    put(0x320,7);
    assert(readAwakenings() && awakenings.total==4 && awakenings.bonusTotal==9);
    std::memcpy(property.data()+0xa8,&costumePart,4);
    SetLastError(4321);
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
    // Pulling uses a separate opt-in queue; losing contacts must not poison statistics.
    std::array<std::byte,0x1200> mob{};
    auto mobPut=[&](unsigned at,const auto& value){std::memcpy(mob.data()+at,&value,sizeof value);};
    mobPut(0x170,5u);mobPut(0x16c,123u);mobPut(0x2d4,20u);mobPut(0x67c,500);
    mobPut(0x1094,INT32_MAX);mobPut(0x160,std::array<float,3>{11,2,33});
    lookupPlayer=player.data();lookupMob=mob.data();
    std::array<unsigned,3> hitPacket{19,25,0};
    archive[2]=reinterpret_cast<std::uintptr_t>(hitPacket.data());archive[3]=archive[2]+sizeof hitPacket;
    Method volatile hitMethod=&hit;
    std::array<LeashContact,256> contacts{};std::size_t contactCount=0;
    hitMethod(&context,20,archive.data());assert(drainLeashContacts(contacts,contactCount) && !contactCount);
    setLeashCapture(true);SetLastError(4321);hitMethod(&context,20,archive.data());assert(GetLastError()==4321);
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1);
    assert(contacts[0].character==7 && contacts[0].world==123 && contacts[0].id==20 && !contacts[0].dead);
    assert(contacts[0].point.x==11 && contacts[0].point.z==33);
    mobPut(0x160,std::array<float,3>{44,2,55});hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1 && contacts[0].point.x==44);
    hitPacket[0]=20;hitMethod(&context,19,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1 && contacts[0].incoming && contacts[0].id==20);
    hitPacket[0]=19;
    hitPacket[1]=0;hitMethod(&context,20,archive.data());
    hitPacket[2]=AttackMiss;hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==2 && !contacts[0].damaging && !contacts[1].damaging);
    hitPacket[1]=25;hitPacket[2]=AttackParry|AttackMiss;hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1);
    hitPacket[2]=0x400|AttackMiss;hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1);hitPacket[2]=0;
    hitPacket[1]=250;hitPacket[2]=0x50c1;hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1 && contacts[0].damaging);
    hitPacket[1]=0;hitPacket[2]=0x1002;hitMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1 && !contacts[0].damaging);
    hitPacket[1]=25;hitPacket[2]=0;
    for(unsigned i=0;i<257;++i) hitMethod(&context,20,archive.data());
    assert(!drainLeashContacts(contacts,contactCount) && contactCount==256);
    assert(drainEventTap(19,7,totals)==Status::Ok);
    assert((totals.sample().known&OutgoingOutcomes) && totals.sample().blockedHits==2 && totals.sample().criticalHits>=1 && totals.sample().unknownOutcomeHits==0);
    assert(totals.sample().lastHitKnown && totals.sample().lastHitDamage==25); // Latest event, not the 250 peak or queued sum.
    std::array<unsigned,6> bossWorld{1,1,1,0,0,4};
    mobPut(0x16c,static_cast<unsigned>(reinterpret_cast<std::uintptr_t>(bossWorld.data())));mobPut(0x174,23u);
    Method volatile deathMethod=&death;archive[3]=archive[2]+sizeof(unsigned);deathMethod(&context,20,archive.data());
    assert(drainLeashContacts(contacts,contactCount) && contactCount==1 && contacts[0].dead);
    assert(drainEventTap(19,7,totals)==Status::Ok && totals.sample().unknownOutcomeHits==1);
    assert(totals.sample().monsterDeathCount==1);
    const auto& bossDeath=totals.sample().monsterDeaths[0];
    assert(bossDeath.actor==20 && bossDeath.monster==23 && bossDeath.world==1 && bossDeath.x==44 && bossDeath.z==55 && bossDeath.atMs);
    totals.clearMonsterDeaths();assert(totals.sample().monsterDeathCount==0);
    mobPut(0x16c,123u);
    assert(!(totals.sample().known&Criticals) && (totals.sample().known&OutgoingOutcomes));
    hitMethod(&context,20,nullptr);
    assert(drainEventTap(19,7,totals)==Status::InvalidData);
    rollTouch(pve2);
    flushOptions();
    assert(readTouches() && touches.total==5 && touches.rolls[pve][1]==4);
    setLeashCapture(false);noPlayer=0;
    setLootNotificationsHidden(false);before=screenCalls;emit();assert(screenCalls==before+1 && floatingCalls==before+1);
    setLootNotificationsHidden(true);
    assert(!startEventTap(layout,directory));
    stopEventTap();SetLastError(4321);before=screenCalls;emit();assert(screenCalls==before+1 && floatingCalls==before+1);invoke();
    assert(!readEventTouches(touches,storageError));
    auto changed=layout;changed.handlers[0]=layout.handlers[1];assert(!startEventTap(changed,directory));
    changed=layout;changed.centerText=layout.notification;assert(!startEventTap(changed,directory));
    changed=layout;changed.expandedWindows=!layout.expandedWindows;assert(!startEventTap(changed,directory));
    changed=layout;changed.floatingText=layout.centerText;assert(!startEventTap(changed,directory));
    before=screenCalls;
    assert(startEventTap(layout,directory));invoke();
    assert(screenCalls==before+2 && floatingCalls==before+2); // detach resets filtering
    noPlayer=reinterpret_cast<std::uintptr_t>(player.data());
    assert(readTouches() && touches.total==5 && touches.items[0].count==5);
    assert(readAwakenings() && awakenings.total==4 && awakenings.bonusTotal==9 && awakenings.rolls[strength][3]==5);
    put(0x320,8);
    assert(readTouches() && touches.total==66);
    assert(readAwakenings() && awakenings.total==1 && awakenings.bonusTotal==3 && awakenings.rolls[strength][3]==2);
    put(0x320,9);
    const auto unreadable=directory/L"touches-9.tsv";
    std::ofstream(unreadable)<<"unsupported version\n";
    rollTouch(pve2);
    flushOptions();
    assert(readEventTouches(touches,storageError) && storageError && touches.total==1);
    std::string header;
    assert(std::getline(std::ifstream(unreadable),header) && header=="unsupported version");

    constexpr unsigned shopWorld=123,shopSeller=85;
    put(0x16c,shopWorld);
    mobPut(0x320,shopSeller);
    mobPut(0xc38,std::array<char,16>{"Shop"});
    mobPut(0xc48,std::array{4u,15u});
    ftools::ShopVisits shops;
    const ftools::ShopSign sign{shopSeller,shopWorld,{"Shop"}};
    shops.update(100,1,false,{9,shopWorld,1,20,sign});
    setShopClosureCapture(true);
    std::uint8_t closing=0;
    const auto closePayload=reinterpret_cast<std::uintptr_t>(&closing);
    std::array closeArchive{std::uintptr_t{0},std::uintptr_t{0},closePayload,closePayload+1};
    Method volatile close=&closeShop;
    const auto closeVendor=[&] {
        const auto calls=context.calls;
        SetLastError(4321);
        close(&context,20,closeArchive.data());
        assert(context.calls==calls+1 && context.archive==closeArchive.data() && GetLastError()==9876);
        drainShopClosures(shops);
    };
    closeVendor();
    assert(shops.contains(sign)); // Closing a browsing window does not close the seller's shop.
    closing=1;
    closeVendor();
    assert(!shops.contains(sign));
    shops.update(101,1,false,{9,shopWorld,1,20,sign});
    assert(shops.contains(sign));
    mobPut(0x31c,0u);mobPut(0x320,UINT32_MAX);
    mobPut(0xc38,std::array<char,16>{"Shop"});mobPut(0xc48,std::array{4u,15u});
    const ftools::ShopSign offline{ftools::ShopActorSellerTag|20,shopWorld,{"Shop"}};
    shops.update(102,1,false,{9,shopWorld,2,20,offline});
    assert(shops.contains(offline));
    closeVendor();
    assert(!shops.contains(offline) && shops.contains(sign)); // Offline close cannot erase an online identity.
    stopEventTap();
    std::cout<<"Event forwarding, separate persistent Touch and awakening rolls, storage retry, pulling capture, notification filtering, last-error preservation and changed-binding rejection passed\n";
}
