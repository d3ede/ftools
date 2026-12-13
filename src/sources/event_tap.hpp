#pragma once
#include "source_core.hpp"
#include <chrono>
#include <filesystem>
namespace ftools::source {
bool startEventTap(const ClientLayout& layout, const std::filesystem::path& touchDirectory);
void stopEventTap() noexcept;
bool flushOptionStatistics(std::chrono::milliseconds timeout) noexcept;
void setLootNotificationsHidden(bool hidden) noexcept;
std::uint64_t tradeGeneration() noexcept;
bool readEventTouches(TouchStatistics& output, bool& storageError) noexcept;
void drainEventTouchNotices(TouchNotices& output) noexcept;
bool readEventAwakenings(AwakeningStatistics& output, bool& storageError) noexcept;
void setShopClosureCapture(bool active) noexcept;
void drainShopClosures(ShopVisits& visits) noexcept;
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
