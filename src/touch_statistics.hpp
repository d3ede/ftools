#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace ftools {
enum class TouchProperty : std::size_t {
    Strength, Dexterity, Intelligence, Stamina, CriticalChance, CriticalDamage,
    Speed, AttackSpeed, MonsterDamage, Attack, Health, MaxMana, CastSpeed, Focus, Mana, Count
};
inline constexpr std::size_t TouchPropertyCount=static_cast<std::size_t>(TouchProperty::Count);
inline constexpr std::size_t TouchItemCapacity=128;
template<std::size_t Tiers> struct OptionBonus {
    std::array<int,Tiers> values;
    bool percent;
};
inline constexpr std::array<OptionBonus<3>,TouchPropertyCount> TouchBonuses{{
    {{5,10,20},false}, {{5,10,20},false}, {{5,10,20},false}, {{5,10,20},false},
    {{1,3,5},true}, {{5,10,15},true}, {{1,3,5},true}, {{1,3,5},true},
    {{1,2,3},true}, {{1,2,3},true}, {{1,3,5},true}, {{50,100,150},false},
    {{3,5,7},true}, {{1,3,5},true}, {{1,3,5},true}
}};
template<class Property> struct OptionRoll {
    Property property=Property::Count;
    std::size_t tier=0;
};
template<class Property,std::size_t Tiers,std::size_t MaxBonuses> struct OptionStatistics {
    using Roll=OptionRoll<Property>;
    static constexpr auto maxBonuses=MaxBonuses;
    struct Item { std::uint32_t id=0; std::uint64_t count=0; };
    std::array<Item,TouchItemCapacity> items{};
    std::size_t itemCount=0;
    std::array<std::array<std::uint64_t,Tiers>,static_cast<std::size_t>(Property::Count)> rolls{};
    std::uint64_t total=0,bonusTotal=0;
    bool itemLimitReached=false;

    void record(std::uint32_t itemId,std::span<const Roll> result) noexcept {
        if(!itemId || result.empty() || result.size()>maxBonuses || UINT64_MAX-bonusTotal<result.size()) return;
        for(const auto& roll:result)
            if(static_cast<std::size_t>(roll.property)>=rolls.size() || roll.tier>=Tiers) return;
        ++total;
        bonusTotal+=result.size();
        for(const auto& roll:result) ++rolls[static_cast<std::size_t>(roll.property)][roll.tier];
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
    void record(std::uint32_t itemId,Roll roll) noexcept requires (MaxBonuses==1) {
        record(itemId,std::span(&roll,1));
    }
};
using TouchRoll=OptionRoll<TouchProperty>;
using TouchStatistics=OptionStatistics<TouchProperty,3,1>;

enum class AwakeningProperty : std::size_t {
    Strength, Dexterity, Intelligence, Stamina, CriticalChance, CriticalDamage,
    Speed, AttackSpeed, Defense, Attack, MaxHealth, MaxMana, MaxFocus, CastSpeed, Count
};
inline constexpr auto AwakeningPropertyCount=static_cast<std::size_t>(AwakeningProperty::Count);
inline constexpr OptionBonus<10> AwakeningAttribute{{1,4,7,10,13,16,19,22,25,30},false};
inline constexpr OptionBonus<10> AwakeningPercent{{1,2,3,4,5,6,7,8,9,10},true};
inline constexpr OptionBonus<10> AwakeningPower{{5,20,35,50,65,80,95,110,125,140},false};
inline constexpr OptionBonus<10> AwakeningReserve{{50,100,150,200,250,300,350,400,450,500},false};
inline constexpr std::array<OptionBonus<10>,AwakeningPropertyCount> AwakeningBonuses{{
    AwakeningAttribute, AwakeningAttribute, AwakeningAttribute, AwakeningAttribute,
    AwakeningPercent, {{1,3,5,7,9,11,13,15,17,21},true}, AwakeningPercent, {{1,3,5,7,9,11,13,15,17,19},true},
    AwakeningPower, AwakeningPower, AwakeningReserve, {{50,75,100,125,150,175,200,225,250,300},false},
    AwakeningReserve, AwakeningPercent
}};
using AwakeningRoll=OptionRoll<AwakeningProperty>;
using AwakeningStatistics=OptionStatistics<AwakeningProperty,10,3>;
struct AwakeningResult {
    std::array<AwakeningRoll,AwakeningStatistics::maxBonuses> rolls{};
    std::size_t count=0;
    auto bonuses() const { return std::span(rolls).first(count); }
};
}
