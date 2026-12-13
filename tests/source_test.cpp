#include "sources/source_core.hpp"
#include <cassert>
#include <cstring>
#include <map>
#include <iostream>

using namespace ftools::source;
namespace {
const ClientLayout TestLayout{0x400000,0xb04000,{},0xc41ccc,0xc6f860,0xd1d364,0xba4e44,0xc6c314,0xc6c324,0xc6c12c,0x6d7180};
struct MemoryImage final : Memory {
    std::map<std::uint32_t, std::byte> bytes;
    std::uint32_t unstableAt = 0;
    mutable unsigned unstableReads = 0;
    template<class T> void put(std::uint32_t address, const T& value) {
        auto view = std::as_bytes(std::span<T const>(&value, 1));
        for(std::size_t i = 0; i < view.size(); ++i) bytes[address + static_cast<std::uint32_t>(i)] = view[i];
    }
    bool read(std::uint32_t address, std::span<std::byte> output) const noexcept override {
        for(std::size_t i = 0; i < output.size(); ++i) {
            const auto it = bytes.find(address + static_cast<std::uint32_t>(i));
            if(it == bytes.end()) return false;
            output[i] = it->second;
        }
        if(address == unstableAt && ++unstableReads == 2 && !output.empty()) output[0] ^= std::byte{1};
        return true;
    }
};
struct Fixture {
    MemoryImage memory;
    static constexpr std::uint32_t Player = 0x100000, Farm = 0x200000, Windows = 0x300000;
    Fixture() {
        memory.put(0xc41ccc, Player);
        memory.put(Player + 4, std::uint32_t{0}); memory.put(Player + 0x170, std::uint32_t{5});
        memory.put(Player + 0x2d4, std::uint32_t{77});
        memory.put(Player + 0x320, std::uint32_t{1234});
        memory.put(Player + 0x64c, std::array<std::uint32_t, 3>{66, 25, 0});
        memory.put(0xc6f860 + 66 * 32, std::int64_t{100});
        memory.put(0xc6f860 + 67 * 32, std::int64_t{200});
        memory.put(0xc6f860 + 68 * 32, std::int64_t{400});
        memory.put(0xd1d364, std::array<std::uint32_t, 2>{Windows, 0});
    }
    void farm() {
        memory.put(0xd1d364, std::array<std::uint32_t, 2>{Windows, 1}); memory.put(Windows, Farm);
        memory.put(Farm, std::uint32_t{0xba4e44}); memory.put(Farm + 0x30, std::uint32_t{0x3de});
        memory.put(Farm + 0x1080, std::array<std::uint32_t, 10>{1, 7, 999, 0, 100, 0, 888, 0, 500, 0});
    }
};
void rawReads() {
    Fixture f;
    RawSample raw;
    assert(readRaw(f.memory, TestLayout, raw) == Status::Ok);
    assert(raw.playerId == 77 && raw.level == 66 && raw.xp == 25 && raw.requiredXp == 100 && !raw.farmKnown);
    f.farm();
    assert(readRaw(f.memory, TestLayout, raw) == Status::Ok);
    assert(raw.farmKnown && raw.kills == 7 && raw.damage == 100 && raw.penya == 500); // raw, never smoothed 999/888
    f.memory.put(Fixture::Farm + 0x1080, std::uint32_t{2});
    assert(readRaw(f.memory, TestLayout, raw) == Status::Ok && !raw.farmKnown);
    f.memory.put(Fixture::Farm, std::uint32_t{0x1234});
    assert(readRaw(f.memory, TestLayout, raw) == Status::Unsupported);
    f.memory.put(Fixture::Farm, std::uint32_t{0xba4e44});
    f.memory.unstableAt = Fixture::Player + 0x64c;
    const auto previous = raw.xp;
    assert(readRaw(f.memory, TestLayout, raw) == Status::Unstable && raw.xp == previous);
    f.memory.unstableAt = 0;
    f.memory.put(Fixture::Player + 0x64c, std::array<std::uint32_t, 3>{66, 100, 0});
    assert(readRaw(f.memory, TestLayout, raw) == Status::InvalidData);
    f.memory.put(0xc41ccc, std::uint32_t{0});
    assert(readRaw(f.memory, TestLayout, raw) == Status::Waiting);
    f.memory.put(0xc41ccc, std::uint32_t{0x777777});
    assert(readRaw(f.memory, TestLayout, raw) == Status::ReadError);
    assert(readRaw(f.memory, ClientLayout{}, raw) == Status::Unsupported);
    Fixture tooMany; tooMany.memory.put(0xd1d368, std::int32_t{257});
    assert(readRaw(tooMany.memory, TestLayout, raw) == Status::InvalidData);
}
void expandedRawReads() {
    Fixture f;f.farm();auto layout=TestLayout;layout.expandedWindows=true;
    f.memory.put(Fixture::Farm+0x10a0,std::array<std::uint32_t,10>{1,9,888,0,234,0,777,0,678,0});
    RawSample raw;
    assert(readRaw(f.memory,layout,raw)==Status::Ok && raw.farmKnown && raw.kills==9 && raw.damage==234 && raw.penya==678);
    f.memory.unstableAt=Fixture::Farm+0x10a0;
    assert(readRaw(f.memory,layout,raw)==Status::Unstable);
}
void viewedShops(bool expanded=false) {
    using namespace ftools;
    Fixture f;
    auto layout=TestLayout;layout.expandedWindows=expanded;
    constexpr std::uint32_t vendor=0x210000,owner=0x110000,world=0x120000,board=0x220000;
    constexpr std::uint32_t boards=0x230000,active=0x240000,vtable=0xbb0000,actor=83,seller=84;
    layout.shops={boards,vtable,active,0x700001,0x700002,{0x700003,0x700004}};
    f.memory.put(active,Fixture::Player);
    f.memory.put(Fixture::Player+0x16c,world);
    f.memory.put(layout.windows,std::array{Fixture::Windows,1u});
    f.memory.put(Fixture::Windows,vendor);
    f.memory.put(vendor,vtable);
    f.memory.put(vendor+0x30,0x24fu);
    f.memory.put(vendor+0x34,std::uint8_t{1});
    f.memory.put(vendor+(expanded ? 0x11c4:0x11a4),owner);
    f.memory.put(owner+4,0u);
    f.memory.put(owner+0x16c,world);
    f.memory.put(owner+0x170,5u);
    f.memory.put(owner+0x2d4,actor);
    f.memory.put(owner+0x320,seller);
    std::array<char,16> title{"Shop"};
    f.memory.put(owner+0xc38,title);
    f.memory.put(owner+0xc48,std::array{4u,15u});
    f.memory.put(board+0x78,owner);

    ShopVisits visits;
    visits.update(1000,1,false,readShopBrowse(f.memory,layout));
    assert(visits.empty()); // The vendor window alone does not confirm an opening.
    f.memory.put(Fixture::Player+0xc2c,actor);
    const ShopSign original{seller,world,ShopTitle{"Shop"}};
    const auto browsing=readShopBrowse(f.memory,layout);
    assert(browsing.character==1234 && browsing.world==world && browsing.window==vendor && browsing.sign==original);
    visits.update(1001,1,false,browsing);
    assert(visits.contains(readShopBoard(f.memory,board,&visits)));
    f.memory.put(vendor+0x34,std::uint8_t{0});
    f.memory.put(Fixture::Player+0x320,UINT32_MAX);
    visits.update(1002,1,false,readShopBrowse(f.memory,layout));
    assert(!visits.empty() && !visits.tintWanted() && !visits.contains(original));
    f.memory.put(Fixture::Player+0x320,1234u);
    constexpr std::uint32_t recreatedBoard=board+0x100,recreatedOwner=owner+0x4000;
    f.memory.put(recreatedBoard+0x78,recreatedOwner);
    f.memory.put(recreatedOwner+4,0u);
    f.memory.put(recreatedOwner+0x170,5u);
    f.memory.put(recreatedOwner+0x16c,world);
    f.memory.put(recreatedOwner+0x320,seller);
    f.memory.put(recreatedOwner+0xc38,title);
    f.memory.put(recreatedOwner+0xc48,std::array{4u,15u});
    visits.update(1003,1,false,readShopBrowse(f.memory,layout));
    assert(visits.contains(readShopBoard(f.memory,recreatedBoard,&visits)));
    f.memory.put(recreatedOwner+0x320,seller+1);
    assert(!readShopBoard(f.memory,recreatedBoard,&visits)); // Reused address and same title, different seller.
    f.memory.put(recreatedOwner+0x320,seller);
    f.memory.put(recreatedOwner+0xc38,std::array<char,16>{"Sale"});
    assert(!visits.contains(readShopBoard(f.memory,recreatedBoard,&visits)));
    constexpr std::uint32_t heapTitle=board+0x300;
    f.memory.put(recreatedOwner+0xc38,heapTitle);
    f.memory.put(recreatedOwner+0xc48,std::array{17u,31u});
    f.memory.put(heapTitle,std::array<char,18>{"A much longer tag"});
    const auto longSign=readShopBoard(f.memory,recreatedBoard);
    assert(longSign && longSign.title==ShopTitle{"A much longer tag"});
    f.memory.put(recreatedOwner+0xc48,std::array{128u,255u});
    assert(!readShopBoard(f.memory,recreatedBoard));
    f.memory.put(recreatedOwner+0xc48,std::array{17u,31u});
    f.memory.put(heapTitle+17,'x'); // no terminator in the declared range
    assert(!readShopBoard(f.memory,recreatedBoard));

    visits.close(1234,world,seller,actor);
    assert(!visits.contains(original)); // A confirmed close clears even an identical re-opened title.
    f.memory.put(vendor+0x34,std::uint8_t{1});
    visits.update(1004,1,false,readShopBrowse(f.memory,layout));
    assert(visits.contains(original));
    visits.update(1005,1,true,readShopBrowse(f.memory,layout));
    assert(visits.empty());
    visits.update(1006,1,false,readShopBrowse(f.memory,layout));
    assert(visits.empty()); // Manual reset does not re-mark a shop left open.
    visits.update(1007,1,false,{1234,world});
    visits.update(1008,1,false,readShopBrowse(f.memory,layout));
    assert(visits.contains(original));
    visits.update(61004,1,false,readShopBrowse(f.memory,layout));
    assert(visits.contains(original));
    visits.update(61005,1,false,readShopBrowse(f.memory,layout));
    assert(visits.empty());
    visits.update(61006,1,false,{1234,world});
    visits.update(61007,1,false,readShopBrowse(f.memory,layout));
    visits.update(61008,1,false,{1234,world+8});
    assert(visits.empty());

    visits.update(62000,1,false,browsing);
    for(std::uint32_t i=0;i<1024;++i) {
        auto other=browsing;
        other.actor=1000+i;
        other.sign.seller=1000+i;
        visits.update(62001+i,1,false,other);
    }
    assert(visits.contains(original));
    visits.update(63025,1,false,{1235,world});
    assert(visits.empty());

    constexpr std::uint32_t fontFrame=0x310000,textFrame=fontFrame+0x100;
    constexpr std::uint32_t vertexBuffer=0x320000;
    f.memory.put(fontFrame,std::array{textFrame,layout.shops.fontReturn,0u,0u,vertexBuffer});
    f.memory.put(textFrame+4,layout.shops.textReturn);
    f.memory.put(textFrame-0x38,board);
    assert(shopBoardForDraw(f.memory,layout.shops,{layout.shops.drawReturns[0],fontFrame})==board);
    assert(shopBoardForDraw(f.memory,layout.shops,{layout.shops.drawReturns[1],fontFrame})==board);
    assert(!shopBoardForDraw(f.memory,layout.shops,{0x700000,fontFrame}));

    constexpr std::uint32_t wrapperRecord=fontFrame-0x100,fontRecord=fontFrame-0xc;
    constexpr std::uint32_t drawReturnSlot=fontFrame-0x70;
    layout.shops.fontHandler=0x700005;
    const ShopDrawOrigin forwarded{0x710000,0,wrapperRecord,fontFrame-0x200,textFrame+0x100,4};
    f.memory.put(wrapperRecord,std::array{fontRecord,0x710001u});
    f.memory.put(fontRecord,std::array{textFrame-0xc,layout.shops.fontHandler});
    auto draw=std::array{layout.shops.drawReturns[0],0x720000u,4u,0u,forwarded.primitiveCount};
    f.memory.put(drawReturnSlot,draw);
    assert(shopBoardForDraw(f.memory,layout.shops,forwarded)==board);
    draw[0]=layout.shops.drawReturns[1];
    f.memory.put(drawReturnSlot,draw);
    assert(shopBoardForDraw(f.memory,layout.shops,forwarded)==board);
    draw[3]=1;
    f.memory.put(drawReturnSlot,draw);
    assert(!shopBoardForDraw(f.memory,layout.shops,forwarded));
    draw[3]=0;
    f.memory.put(drawReturnSlot,draw);
    auto wrong=forwarded;wrong.primitiveCount=2;
    assert(!shopBoardForDraw(f.memory,layout.shops,wrong));
    wrong=forwarded;wrong.stackLimit=fontFrame-0x60;
    assert(!shopBoardForDraw(f.memory,layout.shops,wrong));
    f.memory.put(wrapperRecord,std::array{wrapperRecord,0x710001u});
    assert(!shopBoardForDraw(f.memory,layout.shops,forwarded));
    f.memory.put(wrapperRecord,std::array{fontRecord,0x710001u});
    f.memory.put(textFrame+4,0u);
    assert(!shopBoardForDraw(f.memory,layout.shops,{layout.shops.drawReturns[0],fontFrame}));
    assert(!shopBoardForDraw(f.memory,layout.shops,forwarded));
    // Observed native offline trader: NPC marker, no character ID, valid actor.
    f.memory.put(owner+0x320,UINT32_MAX);
    f.memory.put(owner+0x31c,0u);
    const ShopSign offline{ShopActorSellerTag|actor,world,ShopTitle{"Shop"}};
    const auto offlineBrowse=readShopBrowse(f.memory,layout);
    assert(offlineBrowse.window==vendor && offlineBrowse.actor==actor && offlineBrowse.sign==offline);
    ShopVisits offlineVisits;
    const ShopSign sameNumberOnline{actor,world,ShopTitle{"Shop"}};
    offlineVisits.update(70000,1,false,{1234,world,1,actor+1,sameNumberOnline});
    offlineVisits.update(70001,1,false,offlineBrowse);
    assert(offlineVisits.contains(sameNumberOnline));
    assert(offlineVisits.contains(readShopBoard(f.memory,board,&offlineVisits)));
    offlineVisits.close(1234,world,offline.seller,actor);
    assert(!offlineVisits.contains(offline) && offlineVisits.contains(sameNumberOnline));
    offlineVisits.update(70002,1,false,offlineBrowse);
    assert(offlineVisits.contains(offline));
    f.memory.put(owner+0xc38,std::array<char,16>{"Changed"});
    f.memory.put(owner+0xc48,std::array{7u,15u});
    assert(!offlineVisits.contains(readShopBoard(f.memory,board,&offlineVisits)));
    f.memory.put(owner+0x31c,1u);
    assert(!readShopSign(f.memory,owner)); // Pending player identity is not an offline shop.
    f.memory.put(owner+0x31c,0u);
    f.memory.put(owner+0x2d4,0u);
    assert(!readShopSign(f.memory,owner));
    f.memory.put(owner+0x2d4,UINT32_MAX);
    assert(!readShopSign(f.memory,owner));
    f.memory.put(owner+0x2d4,actor);
    f.memory.put(owner+0x320,0u);
    assert(readShopSign(f.memory,owner));
    f.memory.put(owner+0x31c,1u);assert(!readShopSign(f.memory,owner));
}
void movedGlobals() {
    Fixture f;f.farm();
    auto layout=TestLayout;
    constexpr std::uint32_t shift=0x300000;
    layout.player+=shift;layout.experience+=shift;layout.windows+=shift;layout.farmVtable+=shift;
    layout.items+=shift;layout.itemCount+=shift;layout.objects+=shift;layout.lookup+=shift;
    std::map<std::uint32_t,std::byte> moved;
    for(const auto& [address,value] : f.memory.bytes) moved[address>=TestLayout.base ? address+shift : address]=value;
    f.memory.bytes=std::move(moved);f.memory.put(Fixture::Farm,layout.farmVtable);
    RawSample raw;assert(readRaw(f.memory,layout,raw)==Status::Ok && raw.farmKnown && raw.kills==7 && raw.xp==25);
    ProgressTracker tracker;Sample sample;
    assert(tracker.observe(f.memory,layout,raw,sample)==Status::Ok);
    raw.level=67;raw.xp=10;raw.requiredXp=200;
    assert(tracker.observe(f.memory,layout,raw,sample)==Status::Ok && sample.experience==85);
}
void onlineGift(bool expanded=false) {
    using ftools::OnlineGift;
    using State=OnlineGift::State;
    Fixture f;
    auto layout=TestLayout;layout.expandedWindows=expanded;
    assert(readOnlineGift(f.memory,layout).state==State::Unknown);
    layout.onlineGiftWorld=0xc50000;layout.onlineGiftWorldVtable=0xb51000;
    constexpr std::uint32_t world=0x350000,entries=0x360000,icon=0x370000;
    f.memory.put(layout.onlineGiftWorld,world);
    f.memory.put(world,layout.onlineGiftWorldVtable);
    f.memory.put(world+0x30,std::uint32_t{0x39f});
    f.memory.put(world+0x34,std::uint8_t{1});
    f.memory.put(world+0x78,std::array<std::int32_t,4>{0,0,1024,768});
    f.memory.put(world+0x88,std::array<std::int32_t,2>{5,7});
    f.memory.put(world+(expanded ? 0x10bc:0x109c),std::array<std::uint32_t,2>{entries,entries+16});
    f.memory.put(entries,std::array<std::uint32_t,4>{0,0x3c8,icon,0x7fff0001});
    f.memory.put(icon+0x18,world);
    f.memory.put(icon+0x34,std::uint8_t{1});
    f.memory.put(icon+0x40,std::uint32_t{0x220010});
    f.memory.put(icon+0x78,std::array<std::int32_t,4>{43,135,75,167});
    f.memory.put(world+(expanded ? 0x10c8:0x10a8),std::array<std::uint32_t,4>{0,0,4310,1});
    ftools::OnlineGiftNotice notice;
    const auto waiting=readOnlineGift(f.memory,layout);
    assert(waiting.state==State::Waiting && !notice.observe(waiting)); // A zero timer still awaits client confirmation.
    f.memory.put(world+(expanded ? 0x10c8:0x10a8),std::array<std::uint32_t,4>{1,0,4310,1});
    const auto ready=readOnlineGift(f.memory,layout);
    assert(ready.state==State::Ready && ready.character==1234 && ready.item==4310 && ready.quantity==1);
    assert((ready.bounds==std::array<std::int32_t,4>{48,142,80,174}));
    assert(ready.width==1024 && ready.height==768 && notice.observe(ready) && !notice.observe(ready));
    f.memory.put(world+0x30,std::uint32_t{0x64});
    assert(readOnlineGift(f.memory,layout).state==State::Unknown);
    f.memory.put(world+0x30,std::uint32_t{0x39f});
    f.memory.put(icon+0x34,std::uint8_t{0});
    const auto hidden=readOnlineGift(f.memory,layout);
    assert(hidden.state==State::Ready && hidden.width==0 && !notice.observe(hidden));
    assert(!notice.observe({}) && !notice.observe(ready));
    assert(!notice.observe(waiting) && notice.observe(ready));
    auto otherCharacter=ready;++otherCharacter.character;
    assert(notice.observe(otherCharacter));
    f.memory.put(world+(expanded ? 0x10bc:0x109c),std::array<std::uint32_t,2>{entries,entries+88});
    assert(readOnlineGift(f.memory,layout).state==State::Unknown);
}
void progression() {
    Fixture f;
    ProgressTracker tracker;
    RawSample raw{Fixture::Player, 77, 66, 90, 100};
    Sample sample;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok);
    assert(sample.experience == 0 && sample.generation == 1 && !(sample.known & Damage) && (sample.known & Progress));
    raw.level = 67; raw.xp = 10; raw.requiredXp = 200;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok);
    assert(sample.experience == 20 && sample.experienceLost == 0 && sample.experienceToNextLevel == 190);
    assert(std::abs(sample.experiencePercent - 15) < 1e-8);
    raw.xp = 5;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok);
    assert(sample.experience == 20 && sample.experienceLost == 5);
    raw.level = 68; raw.xp = 20; raw.requiredXp = 400;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok && sample.experience == 235);
    raw.playerId = 88;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok && sample.generation == 2 && sample.experience == 0);
    raw.xp = 400;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::InvalidData && sample.experience == 0);
    tracker.reset(); raw = {Fixture::Player, 77, 66, 90, 100};
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok);
    raw.level = 68; raw.xp = 20; raw.requiredXp = 400;
    assert(tracker.observe(f.memory, TestLayout, raw, sample) == Status::Ok && sample.experience == 230);
    tracker.reset(); raw={Fixture::Player,77,66,25,100}; raw.characterId=1234;
    assert(tracker.observe(f.memory,TestLayout,raw,sample)==Status::Ok);
    raw.player+=0x1000; raw.playerId=88; raw.xp=30;
    assert(tracker.observe(f.memory,TestLayout,raw,sample)==Status::Ok && sample.generation==1 && sample.experience==5);
    raw.characterId=5678;
    assert(tracker.observe(f.memory,TestLayout,raw,sample)==Status::Ok && sample.generation==2 && sample.experience==0);
}
void nativeEvents() {
    EventTotals totals;
    assert(!totals.attack({77, 2, 1, 0}));
    totals.reset(77);
    assert(totals.attack({77, 2, 11, 0}));
    assert(totals.attack({77, 2, 0, AttackMiss}));
    assert(totals.attack({77, 2, 19, 0}));
    assert(totals.attack({77, 2, 0, AttackBlock}));
    const auto& sample = totals.sample();
    assert(sample.incomingDamage == 30 && sample.incomingAttempts == 4 && sample.incomingHits == 3);
    assert(sample.dodges == 1 && sample.blocks == 1 && sample.damage == 0);
    assert(totals.attack({2, 77, 120, 0}));
    assert(totals.attack({2, 77, 240, AttackCritical}));
    assert(totals.attack({2, 77, 0, AttackMiss}));
    assert(totals.attack({2, 77, 30, 0, true, false}));
    assert(sample.damage == 390 && sample.hits == 3 && sample.missedHits == 1 && sample.criticalHits == 1 && sample.peakHit == 240);
    assert(sample.killedMobs == 1 && !(sample.known & Criticals)); // final packet lacks critical metadata
    assert((sample.known&OutgoingOutcomes) && sample.unknownOutcomeHits==1 && sample.blockedHits==0);
    assert(totals.attack({22, 33, 1000, 0}) && totals.attack({77, 77, 1000, 0}));
    assert(sample.damage == 390 && sample.incomingDamage == 30);
    assert(!totals.attack({77, 2, 1, AttackMiss}) && sample.incomingDamage == 30);
    assert(totals.receipt(1, 2) && totals.receipt(1, 3) && sample.loot[0].quantity == 5);
    for(std::uint32_t id = 2; id <= 128; ++id) assert(totals.receipt(id, 1));
    assert(!totals.receipt(129, 1) && sample.lootItems == 128);
    assert(totals.receipt(1, 1) && sample.loot[0].quantity == 6);
    assert(totals.money(100, 150) && sample.penya == 50);
    assert(totals.money(150, 120) && sample.penya == 50 && sample.penyaSpent==30); // retain gross income and expenses separately
    assert(totals.money(120, 100000120) && sample.penya == 50); // perin conversion
    assert(sample.changes[sample.changeCount-2].kind==ChangeKind::Penya && !sample.changes[sample.changeCount-2].gain);
    const auto sequence=sample.changes[sample.changeCount-1].sequence;
    totals.clearChanges(); assert(sample.changeCount==0);
    assert(totals.money(120,119) && sample.changes[0].sequence==sequence+1 && !sample.changes[0].gain && sample.changes[0].amount==1 && sample.penyaSpent==31);
    totals.clearPeak(); assert(sample.peakHit==0);
    totals.switchObjectId(88);
    assert(totals.attack({2,88,31,0x400}) && sample.damage==421 && sample.peakHit==31);
    assert(totals.attack({88,2,0,0x400}) && sample.dodges==2 && sample.incomingAttempts==5);
    assert(totals.attack({88,2,0,AttackBlock|AttackMiss}) && sample.blocks==2 && sample.incomingHits==4);
    totals.reset(88);
    assert(sample.damage == 0 && sample.incomingDamage == 0 && sample.lootItems == 0 && sample.penyaSpent==0 && (sample.known&MoneySpent));
}
void outgoingOutcomes() {
    // Literal wire flags captured from the supported client. Partial block
    // (0x1000) accompanies positive-damage critical hits; PARRY is 0x200.
    {
        EventTotals live;live.reset(77);
        for(int i=0;i<100;++i)assert(live.attack({2,77,1000,0x50c1}));
        assert(live.sample().hits==100 && live.sample().criticalHits==100 && live.sample().blockedHits==100 && live.sample().damage==100000);
        assert(live.attack({2,77,200,0x5001}));
        assert(live.attack({2,77,5000,0x40c1}));
        assert(live.sample().hits==102 && live.sample().criticalHits==101 && live.sample().blockedHits==101);
        assert(live.attack({2,77,0,0x1002})); // Partial-block effect does not override miss.
        assert(live.sample().missedHits==1 && live.sample().blockedHits==101);
        assert(live.attack({2,77,0,0x202})); // Full parry still wins over miss.
        assert(live.sample().hits==103 && live.sample().blockedHits==102);
        assert(live.attack({77,2,371,0x10c1}));
        assert(live.sample().incomingHits==1 && live.sample().blocks==1 && live.sample().blockedHits==102);
    }
    EventTotals totals; totals.reset(77);
    const auto& s=totals.sample();
    assert(totals.attack({2,77,100,AttackCritical}));
    assert(totals.attack({2,77,20,AttackParry|AttackMiss})); // block wins over miss
    assert(totals.attack({2,77,0,AttackMiss}));
    assert(totals.attack({2,77,0,AttackBlock|AttackCritical})); // outcomes can overlap
    assert(totals.attack({2,77,10,0,true,false})); // unclassified finishing hit
    assert(s.hits==4 && s.missedHits==1 && s.criticalHits==2 && s.blockedHits==2 && s.unknownOutcomeHits==1);
    assert((s.known&OutgoingOutcomes) && !(s.known&Criticals));
    assert(totals.attack({77,2,10,AttackBlock|AttackCritical}));
    assert(totals.attack({77,2,0,AttackMiss}));
    assert(s.incomingHits==1 && s.blocks==1 && s.dodges==1 && s.blockedHits==2 && s.missedHits==1);
    assert(totals.attack({2,77,0,0x400}) && s.missedHits==2);
    assert(totals.attack({2,77,1,0x400|AttackMiss}) && s.hits==5);
    assert(!totals.attack({2,77,1,AttackMiss})); // reject contradictory data atomically
    assert(s.hits==5 && s.criticalHits==2 && s.unknownOutcomeHits==1);
    totals.switchObjectId(88);
    assert(totals.attack({2,88,10,AttackBlock}) && s.blockedHits==3);
    totals.reset(88);
    assert(s.blockedHits==0 && s.unknownOutcomeHits==0 && (s.known&OutgoingOutcomes));
}
void metadata() {
    MemoryImage memory;
    constexpr std::uint32_t table=0x300000,property=0x400000,id=4482;
    memory.put(0xc6c314,table); memory.put(0xc6c324,std::uint32_t{5000});
    memory.put(table+id*4,property); memory.put(property,id);
    std::array<char,64> name{},icon{};
    std::strcpy(name.data(),"\xCA\xF0\xE0\xF1\xED\xFB\xE9 \xEA\xF0\xE8\xF1\xF2\xE0\xEB\xEB");
    std::strcpy(icon.data(),"Itm_GenGemRedCrystal.dds");
    memory.put(property+4,name); memory.put(property+0x2a4,icon);
    ItemMetadata result;
    assert(readItemMetadata(memory,TestLayout,id,result));
    assert(std::strcmp(result.name.data(),reinterpret_cast<const char*>(u8"Красный кристалл"))==0);
    assert(std::strcmp(result.icon.data(),icon.data())==0);
    name.fill('x'); memory.put(property+4,name);
    assert(readItemMetadata(memory,TestLayout,id,result) && !result.name[0]);
    name={};std::strcpy(name.data(),"Crystal");memory.put(property+4,name);
    icon={};std::strcpy(icon.data(),"../unsafe.dds");memory.put(property+0x2a4,icon);
    assert(readItemMetadata(memory,TestLayout,id,result) && !result.icon[0]);
    memory.put(property,std::uint32_t{1});
    assert(!readItemMetadata(memory,TestLayout,id,result) && !result.name[0]);
    EventTotals changes; changes.reset(77);
    for(unsigned i=0;i<256;++i) assert(changes.money(i,i+1));
    assert(!changes.money(256,257) && changes.sample().penya==256);
    assert(!changes.money(257,250) && changes.sample().penyaSpent==0); // batch failure does not partially book a debit
    changes.clearChanges();assert(changes.money(256,257) && changes.sample().changes[0].sequence==257);
    assert(changes.money(100000001,1) && changes.sample().penyaSpent==100000000); // actual wallet debit, no guessed conversion reason
}
void experienceEvents() {
    Fixture f; Change event;
    assert(experienceDifference(f.memory,TestLayout,66,90,67,10,event));
    assert(event.kind==ChangeKind::Experience && event.gain && event.amount==20 && event.percentKnown && std::abs(event.percent-15)<1e-8);
    assert(experienceDifference(f.memory,TestLayout,67,10,66,90,event));
    assert(!event.gain && event.amount==20 && std::abs(event.percent-15)<1e-8);
    assert(experienceDifference(f.memory,TestLayout,66,90,68,20,event) && event.amount==230 && std::abs(event.percent-115)<1e-8);
    assert(experienceDifference(f.memory,TestLayout,66,25,66,25,event) && !event.amount);
    assert(!experienceDifference(f.memory,TestLayout,66,100,67,10,event));
    assert(!experienceDifference(f.memory,TestLayout,66,1,200,1,event));
    EventTotals totals; totals.reset(77);
    assert(totals.experience(20,true,15) && totals.experience(5,false,2.5));
    const auto& sample=totals.sample();
    assert(sample.experience==20 && sample.experienceLost==5 && sample.experiencePercent==15 && sample.changeCount==2);
    assert(sample.changes[1].kind==ChangeKind::Experience && !sample.changes[1].gain && sample.changes[1].amount==5);
    assert(!totals.experience(0,true,0) && !totals.experience(1,true,-1) && sample.changeCount==2);
    assert(totals.inventory(4482,2,5) && sample.loot[0].quantity==3);
    assert(totals.inventory(4482,5,0) && sample.loot[0].quantity==3);
    assert(sample.changes[3].kind==ChangeKind::Item && !sample.changes[3].gain && sample.changes[3].amount==5);
    assert(totals.inventory(4482,0,0) && sample.changeCount==4);
    totals.reset(77);
    for(unsigned i=0;i<256;++i) assert(totals.money(i,i+1));
    assert(!totals.experience(10,true,1) && !sample.experience && !sample.experiencePercent);
    assert(!totals.inventory(4482,0,3) && !sample.lootItems);
}
void hudLayout() {
    Fixture f; HudLayout result;
    constexpr std::uint32_t root=0x400000,status=0x401000,buffs=0x402000,chat=0x403000,taskbar=0x404000;
    f.memory.put(0xd1d364,std::array<std::uint32_t,2>{Fixture::Windows,5});
    f.memory.put(Fixture::Windows,std::array<std::uint32_t,5>{root,status,buffs,chat,taskbar});
    for(const auto& window:std::array<std::array<std::uint32_t,2>,5>{{{root,0x64},{status,0x241},{buffs,0x255},{chat,0x382},{taskbar,0x3aa}}})
        f.memory.put(window[0]+0x30,window[1]);
    f.memory.put(root+0x58,std::array<int,4>{0,0,1920,1080});
    f.memory.put(status+0x58,std::array<int,4>{0,0,220,112});
    f.memory.put(buffs+0x58,std::array<int,4>{0,172,272,332});
    f.memory.put(chat+0x58,std::array<int,4>{0,952,464,1080});
    f.memory.put(taskbar+0x58,std::array<int,4>{320,1032,1600,1080});
    assert(readHudLayout(f.memory,TestLayout,result) && result.known && result.width==1920 && result.height==1080 && result.leftTop==332 && result.leftBottom==952);
    f.memory.put(buffs+0x58,std::array<int,4>{0,172,272,1400});
    assert(readHudLayout(f.memory,TestLayout,result) && result.leftTop==112);
    f.memory.put(root+0x58,std::array<int,4>{0,0,0,0});
    assert(!readHudLayout(f.memory,TestLayout,result) && !result.known);
}
void mobDamage() {
    EventTotals totals; totals.reset(77);
    auto npc=[](std::uint32_t victim,std::int32_t damage,bool killed=false) {
        return Attack{victim,77,damage,0,killed,true,true,true};
    };
    const auto& sample=totals.sample();
    assert(!sample.mobDamageKnown);
    assert(totals.attack(npc(501,100)) && sample.mobDamageKnown && sample.mobId==501 && sample.mobDamage==100);
    assert(totals.attack({77,501,17,0}) && sample.mobDamage==100 && sample.mobId==501);
    assert(totals.attack(npc(502,50)) && sample.mobId==502 && sample.mobDamage==50);
    assert(totals.attack(npc(501,25)) && sample.mobId==501 && sample.mobDamage==125); // target switching retains each recent NPC
    assert(totals.attack({600,77,25,0,false,true,true,false}) && !sample.mobDamageKnown && sample.mobId==0); // PvP is never labelled PvE
    assert(totals.attack(npc(501,5)) && sample.mobDamage==130);
    assert(totals.attack(npc(501,20,true)) && sample.mobDamage==150); // retain last kill total
    assert(totals.attack(npc(501,7)) && sample.mobDamage==7); // a recycled ID after death starts anew
    auto miss=npc(777,0); miss.flags=AttackMiss;
    assert(totals.attack(miss) && sample.mobDamageKnown && sample.mobId==777 && sample.mobDamage==0);
    assert(totals.attack({888,77,12,0}) && !sample.mobDamageKnown); // unavailable actor classification
    assert(totals.attack(npc(502,2)) && sample.mobDamage==52);
    const auto damage=sample.damage;
    totals.clearPeak(); assert(sample.mobDamage==52);
    totals.switchObjectId(88); assert(!sample.mobDamageKnown && sample.damage==damage); // world/object changes retain lifetime totals only
    totals.reset(77);
    for(unsigned id=1000;id<1140;++id) assert(totals.attack(npc(id,1)));
    assert(sample.mobId==1139 && sample.mobDamage==1 && sample.damage==140);
    assert(totals.attack(npc(1000,4)) && sample.mobDamage==4); // bounded cache eviction cannot resurrect stale damage
    totals.reset(77); assert(!sample.mobDamageKnown && !sample.mobId && !sample.mobDamage);
}
void lastHitDamage() {
    EventTotals totals;totals.reset(77);const auto& sample=totals.sample();
    assert(!sample.lastHitKnown);
    assert(totals.attack({501,77,100,0}));
    assert(totals.attack({501,77,200,AttackCritical}));
    assert(totals.attack({501,77,25,AttackPartialBlock}));
    assert(sample.lastHitKnown && sample.lastHitDamage==25 && sample.damage==325 && sample.peakHit==200);
    assert(totals.attack({77,501,31,0}) && sample.lastHitDamage==25); // Incoming damage cannot replace it.
    assert(totals.attack({501,99,999,0}) && sample.lastHitDamage==25);
    assert(totals.attack({501,77,-1,0}) && sample.lastHitDamage==25);
    assert(!totals.attack({501,77,10,AttackMiss}) && sample.lastHitDamage==25);
    assert(totals.attack({502,77,0,AttackMiss}) && sample.lastHitKnown && sample.lastHitDamage==0);
    assert(totals.attack({502,77,0,AttackParry}) && sample.lastHitKnown && sample.lastHitDamage==0);
    assert(totals.attack({502,77,50,0,true,false}) && sample.lastHitDamage==50); // Native finishing event.
    totals.clearPeak();assert(sample.lastHitKnown && sample.lastHitDamage==50);
    totals.switchObjectId(88);assert(!sample.lastHitKnown && sample.lastHitDamage==0);
    assert(totals.attack({503,88,7,0}) && sample.lastHitKnown && sample.lastHitDamage==7);
    totals.reset(77);assert(!sample.lastHitKnown && sample.lastHitDamage==0);
}
void inventoryUpdates() {
    Fixture f;
    constexpr auto container=Fixture::Player+0x664,storage=0x500000u,slot=7u,record=storage+slot*0xc8;
    f.memory.put(Fixture::Player+0xa0c,container);
    f.memory.put(container+0xc,std::uint32_t{124}); f.memory.put(container+0x10,storage);
    f.memory.put(record+8,std::uint32_t{4482}); f.memory.put(record+0x70,std::uint16_t{5});
    InventorySlot before,after; Change change;
    assert(readMainInventorySlot(f.memory,TestLayout,slot,before) && before.itemId==4482 && before.quantity==5);
    std::array<std::byte,15> packet{};
    packet[1]=std::byte{7}; packet[2]=std::byte{0}; packet[11]=std::byte{1};
    std::uint32_t decoded=99;
    assert(decodeMainInventoryUpdate(packet,decoded) && decoded==slot);
    packet[2]=std::byte{8}; assert(decodeMainInventoryUpdate(packet,decoded));
    for(unsigned type:{1,7,10,28,255}) {packet[2]=static_cast<std::byte>(type); assert(!decodeMainInventoryUpdate(packet,decoded));}
    packet[2]=std::byte{0};
    for(unsigned kind:{0,2,3,4,255}) {packet[11]=static_cast<std::byte>(kind); assert(!decodeMainInventoryUpdate(packet,decoded));}
    packet[11]=std::byte{1}; packet[12]=std::byte{1}; assert(!decodeMainInventoryUpdate(packet,decoded)); packet[12]=std::byte{0};
    for(unsigned length=0;length<15;++length) assert(!decodeMainInventoryUpdate(std::span(packet).first(length),decoded));
    assert(readMainInventorySlot(f.memory,TestLayout,slot,after) && !confirmedInventoryChange(before,after,change)); // rejected/no-op action
    f.memory.put(record+0x70,std::uint16_t{3});
    assert(readMainInventorySlot(f.memory,TestLayout,slot,after) && confirmedInventoryChange(before,after,change));
    assert(change.kind==ChangeKind::Item && change.itemId==4482 && !change.gain && change.amount==2);
    EventTotals totals; totals.reset(77);
    assert(totals.inventory(before.itemId,before.quantity,after.quantity));
    before=after;
    assert(!confirmedInventoryChange(before,after,change)); // second absolute packet cannot duplicate the loss
    f.memory.put(record+8,std::uint32_t{0}); // native Clear leaves the old quantity in memory
    assert(readMainInventorySlot(f.memory,TestLayout,slot,after) && after.quantity==0 && confirmedInventoryChange(before,after,change));
    assert(!change.gain && change.amount==3);
    assert(totals.inventory(before.itemId,before.quantity,after.quantity));
    assert(totals.sample().changeCount==2 && totals.sample().changes[0].amount+totals.sample().changes[1].amount==5);
    assert(totals.sample().lootItems==0); // dropping pre-existing items does not create or reduce earned loot
    auto different=after; different.character+=1; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.itemId=2110; different.quantity=1; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.player+=0x1000; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.owner+=1; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.storage+=0x1000; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.index+=1; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.record+=0xc8; assert(!confirmedInventoryChange(before,different,change));
    different=after; different.container+=0x18; assert(!confirmedInventoryChange(before,different,change));
    different=before; different.quantity=7; assert(confirmedInventoryChange(before,different,change) && change.gain && change.amount==4);
    assert(!readMainInventorySlot(f.memory,TestLayout,124,after));
    f.memory.put(Fixture::Player+0xa0c,container+0x18); assert(!readMainInventorySlot(f.memory,TestLayout,slot,after));
    f.memory.put(Fixture::Player+0xa0c,container); f.memory.put(record+8,std::uint32_t{4482});
    f.memory.put(record+0x70,std::uint16_t{0xffff}); assert(!readMainInventorySlot(f.memory,TestLayout,slot,after));
}
}
void serverChannels() {
    MemoryImage memory;ClientLayout layout=TestLayout;layout.channel={0x10000,0x10004,0x10008};
    memory.put(0x10000,1u);memory.put(0x10004,0u);memory.put(0x10008,0);
    auto c=readServerChannel(memory,layout);assert(c.known() && c.server==1 && c.instance==1 && c.number==1);
    memory.put(0x10004,40u);memory.put(0x10008,1);c=readServerChannel(memory,layout);
    assert(c.instance==41 && c.number==2); // native channel IDs need not equal displayed list positions
    memory.put(0x10000,2u);assert(readServerChannel(memory,layout).server==2);
    memory.put(0x10004,UINT32_MAX);assert(!readServerChannel(memory,layout).known());
    memory.put(0x10004,1u);memory.put(0x10008,-1);assert(!readServerChannel(memory,layout).known());
    memory.put(0x10008,1);memory.unstableAt=0x10004;memory.unstableReads=0;assert(!readServerChannel(memory,layout).known());
    memory.unstableAt=0;layout.channel={};assert(!readServerChannel(memory,layout).known());
}
int main() {
    serverChannels();expandedRawReads();onlineGift(true);viewedShops(true);
    rawReads(); movedGlobals(); onlineGift(); viewedShops(); progression(); nativeEvents(); outgoingOutcomes(); metadata(); experienceEvents(); hudLayout(); inventoryUpdates(); mobDamage(); lastHitDamage();
    std::cout << "Source decoding, raw counters, XP transitions, incoming outcomes, receipts and bounds passed\n";
}
