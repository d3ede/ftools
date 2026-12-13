#pragma once
#include "personal_item_frame.hpp"
#include "chat_timestamps.hpp"
#include "camera.hpp"
#include "respawn.hpp"
#include "../shop_visits.hpp"
#include "../trade.hpp"
#include "../appearance.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <windef.h>
#include "leash.hpp"
#include "leash_world.hpp"
#include "online_gift.hpp"
#include "touch_notices.hpp"

struct IDirect3DDevice9;
struct IDirect3DTexture9;
namespace ftools::source {
enum Known : std::uint64_t {
    Damage = 1ull << 0, IncomingDamage = 1ull << 1,
    Experience = 1ull << 2, Money = 1ull << 3, Kills = 1ull << 4,
    Hits = 1ull << 5, Misses = 1ull << 6, Criticals = 1ull << 7,
    Peak = 1ull << 8, Progress = 1ull << 9, LevelTarget = 1ull << 10,
    XpPercent = 1ull << 11, Loot = 1ull << 12,
    IncomingHits = 1ull << 13, Dodges = 1ull << 14, Blocks = 1ull << 15,
    IncomingAttempts = 1ull << 16, MoneySpent = 1ull << 17,
    OutgoingOutcomes = 1ull << 18
};
enum class Status { Ok, Waiting, Unsupported, ProcessGone, AccessDenied, ReadError, Unstable, InvalidData, HookError, Overflow };
enum class Mode { ReadOnly, Events }; // Events is valid only inside the current verified client.
struct LootItem {
    std::uint64_t itemId = 0, quantity = 0;
    std::array<char, 128> name{}; // optional native UTF-8 name; empty if unavailable
};
struct ItemMetadata {
    std::array<char,128> name{};
    std::array<char,96> icon{}; // native filename only, never a path supplied by chat
};
enum class ChangeKind : std::uint32_t { Item, Penya, Experience };
struct Change {
    std::uint64_t sequence=0;
    ChangeKind kind=ChangeKind::Item;
    std::uint64_t itemId=0,amount=0;
    bool gain=true;
    double percent=0; // absolute percentage points for one confirmed XP update
    bool percentKnown=false;
    ItemMetadata metadata{};
};
struct HudLayout {
    std::uint32_t width=0,height=0,leftTop=0,leftBottom=0;
    bool known=false;
};
struct Sample {
    std::uint64_t generation = 0, known = 0;
    std::uint32_t characterId=0;
    std::uint64_t damage = 0, incomingDamage = 0;
    std::uint64_t experience = 0, experienceLost = 0, penya = 0, killedMobs = 0;
    std::uint64_t penyaSpent = 0; // native wallet decreases, separate from received income
    std::uint64_t mobDamage = 0;
    std::uint32_t mobId = 0; // most recently attacked confirmed non-player combat actor
    bool mobDamageKnown = false;
    std::uint64_t hits = 0, missedHits = 0, criticalHits = 0;
    std::uint64_t blockedHits = 0, unknownOutcomeHits = 0;
    std::uint64_t peakHit = 0; // max since the preceding successful poll, not a cumulative counter
    std::uint64_t incomingHits = 0, dodges = 0, blocks = 0, incomingAttempts = 0;
    std::uint32_t level = 0;
    std::uint64_t xpIntoLevel = 0, xpForLevel = 0;
    double levelProgress = 0, experienceToNextLevel = -1, experiencePercent = 0;
    std::array<LootItem, 128> loot{};
    std::uint32_t lootItems = 0;
    std::array<Change,256> changes{};
    std::uint32_t changeCount=0;
    bool changesComplete=false;
    HudLayout hud{};
    std::uint64_t lastHitDamage=0; // latest outgoing event, never a sum or a poll maximum
    bool lastHitKnown=false;
    std::array<MonsterDeath,64> monsterDeaths{};
    std::uint32_t monsterDeathCount=0;
    ServerChannel channel{};
};
struct ShopDrawOrigin {
    std::uintptr_t returnAddress=0,fontFrame=0;
    std::uint32_t exceptionHead=0,stackLimit=0,stackBase=0,primitiveCount=0;
};
class Reader {
public:
    Reader();
    ~Reader();
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;
    Status connect(std::uint32_t pid, Mode mode = Mode::ReadOnly, const std::filesystem::path& touchDirectory = {});
    Status poll(Sample& output);
    bool describe(std::uint64_t itemId,ItemMetadata& output) const;
    bool readTouches(TouchStatistics& output, bool& storageError) const noexcept;
    void drainTouchNotices(TouchNotices& output) const noexcept;
    bool readAwakenings(AwakeningStatistics& output, bool& storageError) const noexcept;
    void disconnect();
    void hideLootNotifications(bool hidden) noexcept;
    ChatDisplayStatus chatDisplay(bool timestamps,bool guildColor,int preset,std::uint32_t notice=0) noexcept;
    bool gameLayout(bool gold,IDirect3DDevice9*,const std::filesystem::path&,bool original=false) noexcept;
    PersonalItemFrameStatus personalItemFrame(bool enabled,bool preserveCounters) noexcept;
    CameraStatus alternativeCamera(bool enabled) noexcept;
    bool quickCast(bool enabled, HWND window) noexcept;
    OnlineGift onlineGift() const noexcept;
    bool shopTrackingAvailable() const noexcept;
    TradeSnapshot tradeSnapshot() const;
    TradeTooltip tradeTooltip(const TradeOffer&,std::size_t index,std::uint64_t generation) const;
    std::shared_ptr<const AppearanceCatalog> appearanceCatalog(bool advance,bool reload=false);
    IDirect3DTexture9* appearancePreview(IDirect3DDevice9*,const AppearanceOptions&,unsigned,unsigned,float,AppearancePreviewStatus&);
    void clearAppearancePreview() noexcept;
    AppearanceApply applyAppearance(const AppearanceOptions&,int& gender);
    bool openTrade(bool refresh);
    bool whisperTrade(const TradeOffer&);
    ShopBrowse shopBrowse() const noexcept;
    void captureShopClosures(bool active) noexcept;
    void applyShopClosures(ShopVisits&) noexcept;
    bool viewedShopDraw(const ShopVisits&,const ShopDrawOrigin&) const noexcept;
    bool pollLeash(LeashFrame& output,const LeashOptions& options,bool clear=false);
    bool leashProjection(LeashProjection& output) const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
