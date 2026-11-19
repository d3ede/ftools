#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace ftools {
enum class TouchProperty : std::size_t {
    Strength, Dexterity, Intelligence, Stamina, CriticalChance, CriticalDamage,
    Speed, AttackSpeed, MonsterDamage, Attack, Health, MaxMana, CastSpeed, Focus, Mana, Count
};
inline constexpr std::size_t TouchPropertyCount=static_cast<std::size_t>(TouchProperty::Count);
inline constexpr std::size_t TouchItemCapacity=128;
struct TouchBonus {
    std::array<int,3> values;
    bool percent;
};
inline constexpr std::array<TouchBonus,TouchPropertyCount> TouchBonuses{{
    {{5,10,20},false}, {{5,10,20},false}, {{5,10,20},false}, {{5,10,20},false},
    {{1,3,5},true}, {{5,10,15},true}, {{1,3,5},true}, {{1,3,5},true},
    {{1,2,3},true}, {{1,2,3},true}, {{1,3,5},true}, {{50,100,150},false},
    {{3,5,7},true}, {{1,3,5},true}, {{1,3,5},true}
}};
struct TouchRoll {
    TouchProperty property=TouchProperty::Count;
    std::size_t tier=0;
};
struct TouchStatistics {
    struct Item { std::uint32_t id=0; std::uint64_t count=0; };
    std::array<Item,TouchItemCapacity> items{};
    std::size_t itemCount=0;
    std::array<std::array<std::uint64_t,3>,TouchPropertyCount> rolls{};
    std::uint64_t total=0;
    bool itemLimitReached=false;

    void record(std::uint32_t itemId, TouchRoll roll) noexcept {
        const auto property=static_cast<std::size_t>(roll.property);
        if(!itemId || property>=rolls.size() || roll.tier>=rolls[property].size() || total==UINT64_MAX) return;
        ++total;
        ++rolls[property][roll.tier];
        const auto end=items.begin()+itemCount;
        const auto item=std::find_if(items.begin(),end,[itemId](const Item& entry) { return entry.id==itemId; });
        if(item!=end) {
            ++item->count;
        } else if(itemCount<items.size()) {
            items[itemCount++]={itemId,1};
        } else {
            itemLimitReached=true;
        }
    }
};
}
