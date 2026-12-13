#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <unordered_map>

namespace ftools {
inline constexpr int DefaultShopResetMinutes=30;
inline constexpr int MaxShopResetMinutes=1440;
inline constexpr int shopResetMinutes(int minutes) {
    return std::clamp(minutes,1,MaxShopResetMinutes);
}
using ShopTitle=std::array<char,128>;
// Offline traders have no character ID. Keep their actor IDs in a separate
// namespace so they cannot inherit an online seller's visit mark.
inline constexpr std::uint64_t ShopActorSellerTag=1ull<<32;
struct ShopSign {
    std::uint64_t seller=0;
    std::uint32_t world=0;
    ShopTitle title{};
    explicit operator bool() const { return seller && world && title.front(); }
    bool operator==(const ShopSign&) const = default;
};
struct ShopBrowse {
    std::uint32_t character=0,world=0,window=0,actor=0;
    ShopSign sign{};
};
class ShopVisits {
public:
    void update(std::uint64_t now,int resetMinutes,bool reset,const ShopBrowse& browse) noexcept {
        visible_=browse.character && browse.world;
        if(visible_ && (browse.character!=character_ || browse.world!=world_)) {
            *this={};
            character_=browse.character;
            world_=browse.world;
            visible_=true;
        }
        if(!character_) return;
        const auto interval=std::uint64_t(shopResetMinutes(resetMinutes))*60000;
        if(reset || (interval==interval_ && now>=nextReset_)) shops_.clear();
        if(reset || interval!=interval_ || now>=nextReset_) nextReset_=now+interval;
        interval_=interval;
        if(!visible_) return;
        // Resetting while a shop is open must not immediately mark it again.
        const bool opened=browse.window!=openWindow_ || browse.actor!=openActor_;
        if(!reset && opened && browse.sign && browse.sign.world==world_) {
            try { shops_.insert_or_assign(browse.sign.seller,browse.sign.title); }
            catch(...) { return; }
        }
        if(reset || !browse.window || browse.sign) {
            openWindow_=browse.window;
            openActor_=browse.actor;
        }
    }
    bool contains(const ShopSign& sign) const noexcept {
        if(!visible_ || !sign || sign.world!=world_) return false;
        const auto entry=shops_.find(sign.seller);
        return entry!=shops_.end() && entry->second==sign.title;
    }
    bool hasSeller(std::uint64_t seller) const noexcept { return visible_ && shops_.contains(seller); }
    bool tintWanted() const noexcept { return visible_ && !shops_.empty(); }
    void close(std::uint32_t character,std::uint32_t world,std::uint64_t seller,std::uint32_t actor) noexcept {
        if(character!=character_ || world!=world_) return;
        shops_.erase(seller);
        if(actor==openActor_) openWindow_=openActor_=0;
    }
    bool empty() const noexcept { return shops_.empty(); }
private:
    std::unordered_map<std::uint64_t,ShopTitle> shops_;
    std::uint32_t character_=0,world_=0,openWindow_=0,openActor_=0;
    std::uint64_t interval_=0,nextReset_=0;
    bool visible_=false;
};
}
