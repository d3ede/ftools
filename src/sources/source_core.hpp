#pragma once
#include "client_source.hpp"
#include <cstddef>
#include <span>

namespace ftools::source {
inline constexpr char ClientSha256[] = "81c9e4fb0d5d9248163b622bb048b4840205f81dcdf1fc9e7bf83662c0117245";
inline constexpr std::uint32_t PreferredBase = 0x400000, MaxLevel = 200;
inline constexpr std::array<std::uint32_t,8> ClientHandlers{
    0x4845a0,0x484dc0,0x4852c0,0x72ed60,0x489790,0x488a20,0x489fd0,0x488c10};
struct Memory {
    virtual ~Memory() = default;
    virtual bool read(std::uint32_t address, std::span<std::byte> output) const noexcept = 0;
};
struct RawSample {
    std::uint32_t player = 0, playerId = 0, level = 0;
    std::uint64_t xp = 0, requiredXp = 0;
    bool farmKnown = false;
    std::uint32_t farm = 0, farmState = 0;
    std::uint64_t damage = 0, penya = 0, kills = 0;
    std::uint32_t characterId = 0;
};
Status readRaw(const Memory& memory, std::uint32_t base, RawSample& output) noexcept;
bool readItemMetadata(const Memory&,std::uint32_t base,std::uint64_t itemId,ItemMetadata&) noexcept;
bool readHudLayout(const Memory&,std::uint32_t base,HudLayout&) noexcept;
bool experienceDifference(const Memory&,std::uint32_t base,std::uint32_t beforeLevel,std::uint64_t beforeXp,
    std::uint32_t afterLevel,std::uint64_t afterXp,Change&) noexcept;
struct InventorySlot {
    std::uint32_t player=0,owner=0,character=0,container=0,storage=0,index=0,record=0,itemId=0;
    std::uint16_t quantity=0;
};
// Authoritative item-attribute updates use a different container enum from receipts.
bool decodeMainInventoryUpdate(std::span<const std::byte>,std::uint32_t& slot) noexcept;
bool readMainInventorySlot(const Memory&,std::uint32_t base,std::uint32_t slot,InventorySlot&) noexcept;
bool confirmedInventoryChange(const InventorySlot& before,const InventorySlot& after,Change&) noexcept;
class ProgressTracker {
public:
    Status observe(const Memory& memory, std::uint32_t base, const RawSample& raw, Sample& output) noexcept;
    void reset() noexcept { *this = {}; }
private:
    RawSample previous_{};
    std::uint64_t gained_ = 0, lost_ = 0, generation_ = 0;
    double percent_ = 0;
};
// Native attack flags identified from this client's hit-handler branches.
inline constexpr std::uint32_t AttackMiss = 0x2, AttackBlock = 0x200, AttackCritical = 0xc0;
struct Attack {
    std::uint32_t victim = 0, attacker = 0;
    std::int32_t damage = 0;
    std::uint32_t flags = 0;
    bool killedMonster = false, criticalKnown = true;
    bool victimKindKnown = false, victimIsNpc = false;
};
class EventTotals {
public:
    void reset(std::uint32_t playerId) noexcept;
    bool attack(const Attack& event) noexcept;
    bool receipt(std::uint32_t itemId, std::uint32_t quantity) noexcept;
    bool money(std::uint32_t previous, std::uint32_t current) noexcept;
    bool inventory(std::uint32_t itemId,std::uint32_t previous,std::uint32_t current) noexcept;
    bool experience(std::uint64_t amount,bool gain,double percent) noexcept;
    void switchObjectId(std::uint32_t id) noexcept;
    void clearPeak() noexcept { sample_.peakHit = 0; }
    void clearChanges() noexcept { sample_.changeCount=0; }
    const Sample& sample() const noexcept { return sample_; }
private:
    std::uint32_t playerId_ = 0;
    Sample sample_{};
    std::uint64_t sequence_=0;
    struct MobTotal { std::uint32_t id=0; std::uint64_t damage=0; bool finished=false; };
    std::array<MobTotal,128> mobs_{};
    std::size_t mobCount_=0,mobCursor_=0;
    bool change(ChangeKind,std::uint64_t id,std::uint64_t amount,bool gain) noexcept;
};
}
