#pragma once
#include <algorithm>
#include <array>
#include <cstdint>

namespace ftools {
inline constexpr int DefaultShopResetMinutes=30;
inline constexpr int MaxShopResetMinutes=1440;
inline constexpr int shopResetMinutes(int minutes) {
    return std::clamp(minutes,1,MaxShopResetMinutes);
}
struct ShopBoard {
    std::uint32_t address=0,owner=0,opened=0;
    explicit operator bool() const { return address && owner; }
    bool operator==(const ShopBoard&) const = default;
};
struct ShopBrowse {
    std::uint32_t character=0,world=0,window=0;
    ShopBoard board{};
};
class ShopVisits {
public:
    void update(std::uint64_t now,int resetMinutes,bool reset,ShopBrowse browse) noexcept {
        if(!browse.character || browse.character!=character_ || browse.world!=world_) {
            *this={};
            character_=browse.character;
            world_=browse.world;
        }
        if(!character_) return;
        const auto interval=std::uint64_t(shopResetMinutes(resetMinutes))*60000;
        if(reset || (interval==interval_ && now>=nextReset_)) next_=count_=0;
        if(reset || interval!=interval_ || now>=nextReset_) nextReset_=now+interval;
        interval_=interval;
        // Resetting while a shop is open must not immediately mark it again.
        const bool opened=browse.window!=openWindow_ || browse.board.owner!=openOwner_;
        if(!reset && opened && browse.board && !contains(browse.board)) {
            shops_[next_]=browse.board;
            next_=(next_+1)%shops_.size();
            count_=std::min(count_+1,shops_.size());
        }
        openWindow_=browse.window;
        openOwner_=browse.board.owner;
    }
    bool contains(ShopBoard board) const noexcept {
        const auto end=shops_.begin()+count_;
        return std::find(shops_.begin(),end,board)!=end;
    }
    bool empty() const noexcept { return count_==0; }
    bool hasAddress(std::uint32_t address) const noexcept {
        return std::any_of(shops_.begin(),shops_.begin()+count_,[=](ShopBoard board) {return board.address==address;});
    }
private:
    std::array<ShopBoard,512> shops_{};
    std::uint32_t character_=0,world_=0,openWindow_=0,openOwner_=0;
    std::uint64_t interval_=0,nextReset_=0;
    std::size_t next_=0,count_=0;
};
}
