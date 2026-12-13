#pragma once
#include "touch_statistics.hpp"

namespace ftools {
struct TouchNotice {
    TouchRoll roll;
    std::uint64_t atMs=0;
};

class TouchNotices {
public:
    static constexpr std::uint64_t LifetimeMs=3500;

    void keepCharacter(std::uint32_t character) noexcept {
        if(character_!=character) { count_=0; character_=character; }
    }
    void push(std::uint32_t character,TouchNotice notice) noexcept {
        const auto property=static_cast<std::size_t>(notice.roll.property);
        if(!character || property>=TouchBonuses.size() || notice.roll.tier>=TouchBonuses[property].values.size()) return;
        keepCharacter(character);
        if(count_==entries_.size()) {
            std::move(entries_.begin()+1,entries_.end(),entries_.begin());
            --count_;
        }
        entries_[count_++]=notice;
    }
    void advance(std::uint64_t now) noexcept {
        clock_=now;
        std::size_t kept=0;
        for(const auto& entry:entries()) if(age(entry)<LifetimeMs) entries_[kept++]=entry;
        count_=kept;
    }
    std::uint32_t character() const noexcept { return character_; }
    std::span<const TouchNotice> entries() const noexcept { return std::span(entries_).first(count_); }
    float alpha(const TouchNotice& entry,bool animations) const noexcept {
        if(!animations) return 1;
        const auto remaining=static_cast<float>(LifetimeMs-std::min(LifetimeMs,age(entry)));
        return std::min(1.f,remaining/550.f);
    }

private:
    std::uint64_t age(const TouchNotice& entry) const noexcept { return clock_>=entry.atMs ? clock_-entry.atMs : 0; }
    std::array<TouchNotice,3> entries_{};
    std::size_t count_=0;
    std::uint32_t character_=0;
    std::uint64_t clock_=0;
};
}
