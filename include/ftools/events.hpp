#pragma once
#include <cstdint>
#include <variant>

// C++20 source-adapter contract, independent of the renderer and DLL C ABI.
// A source must report confirmed events for the selected player only.
namespace ftools::events {
enum Capability : std::uint32_t {
    OutgoingDamage = 1u << 0, IncomingDamage = 1u << 1,
    Money = 1u << 2, Experience = 1u << 3,
    ExperiencePercent = 1u << 4, Loot = 1u << 5, Level = 1u << 6,
    OutgoingMisses = 1u << 7, OutgoingCriticals = 1u << 8,
    IncomingMisses = 1u << 9, IncomingCriticals = 1u << 10,
    Kills = 1u << 11,
    AllCapabilities = (1u << 12) - 1
};
struct Stream {
    std::uint64_t sessionId = 0; // nonzero; new ID on reconnect/character change
    std::uint64_t startedAtMs = 0; // source monotonic clock, not wall time
    std::uint32_t capabilities = 0; // absent means unknown, never a measured zero
};
enum class Direction { Outgoing, Incoming };
enum class Outcome { Hit, Critical, Miss };
enum class Flow { Gain, Loss };
struct Damage {
    Direction direction = Direction::Outgoing;
    Outcome outcome = Outcome::Hit; // landed; critical classification may be unavailable
    std::uint64_t amount = 0; // final damage; a miss must have zero damage
};
struct MoneyChange {
    Flow flow = Flow::Gain;
    std::uint64_t penya = 0; // explicit gain/loss, not an inferred wallet delta
};
struct ExperienceChange {
    Flow flow = Flow::Gain;
    std::uint64_t amount = 0; // zero if absolute XP is unavailable
    double percentagePoints = 0; // zero if unavailable; 1.5 means 1.5%, not .015
};
struct LevelPosition {
    std::uint32_t level = 0;
    std::uint64_t xpIntoLevel = 0;
    std::uint64_t xpForLevel = 0; // 0: unknown/capped; xpIntoLevel must then be 0
};
struct LootReceipt {
    std::uint64_t itemId = 0; // stable, nonzero ID; resolve display names separately
    std::uint64_t quantity = 0; // confirmed receipt, not a ground drop or bag delta
};
// One monster kill explicitly credited to the selected player by the source.
// XP, damage, ground drops and another player's kills are not kill evidence.
struct MobKilled {};
using Payload = std::variant<Damage, MoneyChange, ExperienceChange, LevelPosition, LootReceipt, MobKilled>;
struct Event {
    std::uint64_t sessionId = 0;
    std::uint64_t sequence = 0; // contiguous from 1 across all event kinds
    std::uint64_t atMs = 0; // same clock as Stream::startedAtMs
    Payload payload{};
};
}
