#pragma once
#include <ftools/events.hpp>
#include <array>
#include <cstddef>
#include <optional>

namespace ftools::events {
struct DamageTotals {
    // Without a direction's Misses/Criticals capability, those fields are unknown;
    // attempts counts observed outcomes and is not a complete accuracy denominator.
    std::uint64_t amount = 0, attempts = 0, hits = 0, criticalHits = 0, misses = 0, peakHit = 0;
};
struct LootTotal { std::uint64_t itemId = 0, quantity = 0; };
inline constexpr std::size_t MaxLootItems = 128;
struct Totals {
    Stream stream{};
    std::uint64_t lastSequence = 0, lastEventAtMs = 0;
    DamageTotals outgoing{}, incoming{};
    std::uint64_t penyaGained = 0, penyaSpent = 0, xpGained = 0, xpLost = 0;
    std::uint64_t kills = 0; // unknown unless the stream advertises Kills
    double xpPercentGained = 0, xpPercentLost = 0;
    std::optional<LevelPosition> level;
    std::array<LootTotal, MaxLootItems> loot{};
    std::size_t lootItems = 0;
};
enum class Result {
    Accepted, Duplicate, NoSession, WrongSession, SequenceGap,
    InvalidTime, Unsupported, InvalidEvent, Overflow, LootCapacity
};
// Single-threaded. No file/process/network access, UI, allocation or logging.
class Collector {
public:
    bool begin(Stream stream) noexcept;
    void end() noexcept { totals_ = {}; }
    Result submit(const Event& event) noexcept;
    const Totals& totals() const noexcept { return totals_; }
private:
    Totals totals_{};
};
}
