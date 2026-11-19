#pragma once
#include "source_core.hpp"
namespace ftools::source {
bool startEventTap(const ClientLayout& layout) noexcept;
void stopEventTap() noexcept;
void setLootNotificationsHidden(bool hidden) noexcept;
bool readEventTouches(TouchStatistics& output) noexcept;
struct LeashContact {
    std::uint32_t character=0,world=0,id=0,pointer=0;
    LeashPoint point{};
    double time=0;
    bool dead=false;
    bool incoming=false;
    bool damaging=true;
};
void setLeashCapture(bool enabled) noexcept;
bool drainLeashContacts(std::span<LeashContact> output,std::size_t& count) noexcept;
Status drainEventTap(std::uint32_t playerId, std::uint32_t characterId, EventTotals& totals) noexcept;
}
