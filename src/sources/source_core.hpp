#pragma once
#include "client_source.hpp"
#include "client_layout.hpp"
#include <cstddef>
#include <span>

namespace ftools::source {
inline constexpr std::uint32_t MaxLevel = 200;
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
Status readRaw(const Memory& memory, const ClientLayout& layout, RawSample& output) noexcept;
ServerChannel readServerChannel(const Memory&,const ClientLayout&) noexcept;
bool readAppearanceItem(const Memory&,const ClientLayout&,std::uint32_t id,AppearanceItem&) noexcept;
bool readItemMetadata(const Memory&,const ClientLayout& layout,std::uint64_t itemId,ItemMetadata&) noexcept;
bool readHudLayout(const Memory&,const ClientLayout& layout,HudLayout&) noexcept;
OnlineGift readOnlineGift(const Memory&,const ClientLayout&) noexcept;
ShopBrowse readShopBrowse(const Memory&,const ClientLayout&) noexcept;
std::uint32_t tradeWindow(const Memory&,const ClientLayout&) noexcept;
TradeSnapshot readTrade(const Memory&,const ClientLayout&);
bool readTradeTooltip(const Memory&,std::uint32_t rich,TradeTooltip&);
bool tradeItem(const Memory&,const ClientLayout&,const TradeOffer&,std::size_t index,std::uint32_t& item,std::uint32_t& property) noexcept;
ShopSign readShopSign(const Memory&,std::uint32_t owner,const ShopVisits* visited=nullptr) noexcept;
std::uint64_t shopSellerIdentity(const Memory&,std::uint32_t owner) noexcept;
ShopSign readShopBoard(const Memory&,std::uint32_t address,const ShopVisits* visited=nullptr) noexcept;
std::uint32_t shopBoardForDraw(const Memory&,const ClientLayout::Shops&,const ShopDrawOrigin&) noexcept;
bool experienceDifference(const Memory&,const ClientLayout& layout,std::uint32_t beforeLevel,std::uint64_t beforeXp,
    std::uint32_t afterLevel,std::uint64_t afterXp,Change&) noexcept;
struct InventorySlot {
    std::uint32_t player=0,owner=0,character=0,container=0,storage=0,index=0,record=0,itemId=0;
    std::uint16_t quantity=0;
};
// Authoritative item-attribute updates use a different container enum from receipts.
bool decodeMainInventoryUpdate(std::span<const std::byte>,std::uint32_t& slot) noexcept;
bool readMainInventorySlot(const Memory&,const ClientLayout& layout,std::uint32_t slot,InventorySlot&) noexcept;
bool confirmedInventoryChange(const InventorySlot& before,const InventorySlot& after,Change&) noexcept;
struct TouchTarget {
    std::uint32_t player=0,character=0,record=0,itemId=0;
    bool operator==(const TouchTarget&) const = default;
};
struct RandomOptionUpdate {
    std::uint8_t slot=0;
    std::uint64_t option=0;
};
bool decodeRandomOptionUpdate(std::span<const std::byte>,RandomOptionUpdate&) noexcept;
bool readTouchTarget(const Memory&,const ClientLayout&,std::uint32_t player,std::uint32_t character,std::uint8_t slot,TouchTarget&) noexcept;
bool readAppliedOptionPart(const Memory&,const ClientLayout&,const TouchTarget&,std::uint64_t option,std::uint32_t& part) noexcept;
bool decodeTouch(std::uint32_t part,std::uint64_t option,TouchRoll&) noexcept;
bool decodeAwakening(std::uint32_t part,std::uint64_t option,AwakeningResult&) noexcept;
class ProgressTracker {
public:
    Status observe(const Memory& memory, const ClientLayout& layout, const RawSample& raw, Sample& output) noexcept;
    void reset() noexcept { *this = {}; }
private:
    RawSample previous_{};
    std::uint64_t gained_ = 0, lost_ = 0, generation_ = 0;
    double percent_ = 0;
};
// Native attack flags identified from this client's hit-handler branches.
inline constexpr std::uint32_t AttackMiss = 0x2, AttackParry = 0x200, AttackPartialBlock = 0x1000,
    AttackBlock = AttackParry | AttackPartialBlock, AttackCritical = 0xc0;
struct Attack {
    std::uint32_t victim = 0, attacker = 0;
    std::int32_t damage = 0;
    std::uint32_t flags = 0;
    bool killedMonster = false, criticalKnown = true;
    bool victimKindKnown = false, victimIsNpc = false;
    MonsterDeath death{};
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
    void clearMonsterDeaths() noexcept {sample_.monsterDeathCount=0;}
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
