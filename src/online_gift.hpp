#pragma once
#include <array>
#include <cstdint>

namespace ftools {
struct OnlineGift {
    enum class State { Unknown, Waiting, Ready } state=State::Unknown;
    std::uint32_t character=0,item=0,quantity=0;
    std::array<std::int32_t,4> bounds{};
    std::int32_t width=0,height=0;
};

// An unreadable or temporarily hidden HUD must not replay an alert.
class OnlineGiftNotice {
    std::array<std::uint32_t,3> announced_{};
public:
    bool observe(const OnlineGift& gift) noexcept {
        if(gift.state==OnlineGift::State::Unknown) return false;
        if(gift.state==OnlineGift::State::Waiting) {
            announced_={};
            return false;
        }
        const std::array key{gift.character,gift.item,gift.quantity};
        if(announced_==key) return false;
        announced_=key;
        return true;
    }
};
}
