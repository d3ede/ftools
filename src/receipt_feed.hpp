#pragma once
#include "loot_feed.hpp"
namespace ftools {
// Compatibility path for hosts that supply cumulative gains but no signed events.
// Counter resets and missing fields establish baselines; they are never losses.
class ReceiptFeed {
public:
    template<class Sink> void observe(const FarmSample& sample,Sink sink) {
        if(sample.lootItems>sample.loot.size()) { reset(); return; }
        const bool loot=(sample.knownFields&FarmLoot)!=0;
        if(loot && lootKnown_) {
            auto find=[](const auto& items,uint32_t count,uint64_t id)->const FarmLootItem* {
                for(uint32_t i=0;i<count;++i) if(items[i].itemId==id) return &items[i];
                return nullptr;
            };
            bool reset=false;
            for(uint32_t i=0;i<count_;++i) {
                const auto* now=find(sample.loot,sample.lootItems,items_[i].itemId);
                if(!now || now->quantity<items_[i].quantity) { reset=true; break; }
            }
            if(!reset) for(uint32_t i=0;i<sample.lootItems;++i) {
                const auto& now=sample.loot[i]; const auto* before=find(items_,count_,now.itemId);
                const auto delta=now.quantity-(before ? before->quantity : 0);
                if(delta) { LootChange change; change.itemId=now.itemId; change.amount=delta; change.name=now.name; sink(change); }
            }
        }
        const bool money=(sample.knownFields&FarmMoney)!=0;
        if(money && moneyKnown_ && sample.stats.penya>penya_) {
            LootChange change; change.kind=LootChangeKind::Penya; change.amount=sample.stats.penya-penya_; sink(change);
        }
        if(loot) { items_=sample.loot; count_=sample.lootItems; }
        if(money) penya_=sample.stats.penya;
        lootKnown_=loot; moneyKnown_=money;
    }
    void reset() { lootKnown_=moneyKnown_=false; count_=0; penya_=0; }
private:
    bool lootKnown_=false,moneyKnown_=false;
    uint64_t penya_=0;
    std::array<FarmLootItem,128> items_{};
    uint32_t count_=0;
};
}
