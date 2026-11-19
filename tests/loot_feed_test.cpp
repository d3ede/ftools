#include "loot_feed.hpp"
#include "receipt_feed.hpp"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace ftools;
int main() {
    LootFeed feed;
    LootChange gain; gain.sequence=1; gain.itemId=42; gain.amount=2;
    std::strcpy(gain.name.data(),"Лунный камень"); std::strcpy(gain.icon.data(),"Itm_MoonStone.dds");
    assert(feed.push(0,gain) && feed.size()==1 && feed[0].change.gain);
    auto money=gain; money.kind=LootChangeKind::Penya; money.itemId=0;
    LootFeed moneyFeed;
    money.amount=800000; assert(moneyFeed.push(0,money));
    money.sequence=2; money.gain=false; assert(moneyFeed.push(1,money));
    assert(moneyFeed.size()==2 && moneyFeed[0].change.gain && !moneyFeed[1].change.gain);
    assert(moneyFeed[1].change.amount==800000);
    assert(!feed.push(.1,gain)); // repeated source sequences never duplicate a notification
    gain.sequence=2; assert(feed.push(.3,gain));
    assert(feed.size()==1 && feed[0].change.amount==4);
    auto loss=gain; loss.sequence=3; loss.gain=false; loss.amount=1;
    assert(feed.push(.4,loss) && feed.size()==2 && !feed[1].change.gain);
    assert(feed[0].change.amount==4); // gains and losses are separate, chronological rows
    assert(feed.alpha(1,true)==0 && feed.alpha(1,false)==1);
    assert(feed.advance(.6) && feed.alpha(1,true)>.99f);
    gain.sequence=4; gain.name.fill(static_cast<char>(0xff)); std::strcpy(gain.icon.data(),"../secret.dds");
    assert(feed.push(1,gain)); assert(!feed[2].change.name[0] && !feed[2].change.icon[0]);
    std::strcpy(gain.name.data(),"Itm_SEASQUEENMASK01.dds");
    gain.sequence=5; assert(feed.push(2,gain)); assert(!feed[3].change.name[0]);
    assert(std::string_view(feed[3].change.icon.data())=="Itm_SEASQUEENMASK01.dds");
    assert(!safeItemIcon("a/../item.dds") && !safeItemIcon("C:\\item.dds"));
    assert(!safeItemIcon("item.exe") && safeItemIcon("Itm_SEASQUEENMASK01.DDS"));
    gain.sequence=6; gain.amount=0; assert(!feed.push(3,gain));
    gain.amount=UINT64_MAX; assert(feed.push(3,gain));
    gain.sequence=7; gain.amount=1; assert(feed.push(3.1,gain));
    assert(feed.size()==6 && feed[4].change.amount==UINT64_MAX); // overflow never wraps
    feed.advance(16.6); assert(feed.size()==2 && feed.alpha(0,true)<.3f);
    assert(!feed.advance(12));
    feed.advance(18); assert(feed.size()==0);
    feed.clear();
    gain.name={}; gain.amount=1;
    for(uint64_t i=1;i<=40;++i) { gain.sequence=i; assert(feed.push(i,gain)); }
    assert(feed.size()<=LootFeed::Capacity && feed[feed.size()-1].change.sequence==40);
    feed.clear();
    for(uint64_t i=1;i<=40;++i) { gain.sequence=i; gain.itemId=i; assert(feed.push(0,gain)); }
    assert(feed.size()==32 && feed[0].change.sequence==9 && feed[31].change.sequence==40);
    ReceiptFeed fallback;
    FarmSample raw; raw.knownFields=FarmLoot|FarmMoney; raw.lootItems=1;
    raw.loot[0].itemId=42; raw.loot[0].quantity=100; raw.stats.penya=1000;
    unsigned emitted=0;
    auto sink=[&](const LootChange& change) { assert(change.gain && change.amount); ++emitted; };
    fallback.observe(raw,sink); assert(!emitted); // first cumulative sample is a baseline
    raw.loot[0].quantity+=2; raw.stats.penya+=10; fallback.observe(raw,sink); assert(emitted==2);
    raw.loot[0].quantity=0; raw.stats.penya=0; fallback.observe(raw,sink); assert(emitted==2);
    raw.knownFields=0; fallback.observe(raw,sink);
    raw.knownFields=FarmLoot|FarmMoney; raw.loot[0].quantity=20; raw.stats.penya=200;
    fallback.observe(raw,sink); assert(emitted==2); // unavailable intervals do not invent gains or losses
    std::cout<<"Loot feed order, signs, replay, coalescing, expiry, capacity, metadata and exact counts passed\n";
}
