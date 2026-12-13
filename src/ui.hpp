#pragma once
#include "settings.hpp"
#include "statistics.hpp"
#include "history.hpp"
#include "placement.hpp"
#include "loot_feed.hpp"
#include "auto_left.hpp"
#include "updater.hpp"
#include "calculator.hpp"
#include "leash_world.hpp"
#include "terrain.hpp"
#include "touch_notices.hpp"
#include "trade.hpp"
#include "chat_timestamps.hpp"
#include "personal_item_frame.hpp"
#include "camera.hpp"
#include "respawn.hpp"
#include <ftools/api.h>
#include <array>
#include <functional>
#include <imgui.h>
namespace ftools {
enum class SourceState { None, Connected, Waiting, Unsupported, Error };
struct Rect {
    ImVec2 min{}, max{};
    bool contains(float x, float y) const { return x >= min.x && y >= min.y && x < max.x && y < max.y; }
};
struct UiState {
    UpdateStatus update;
    bool openUpdates=false, checkUpdates=false;
    bool installUpdate=false, rollbackUpdate=false;
    bool exitForUpdate=false;
    std::string notifiedUpdate;
    bool menu = false, preview = false;
    bool gameSkinAvailable=false,gameSkinMatched=false;
    OverlayPlacement placement;
    bool saveSettingsNow=false;
    bool hasData = false, sourceAvailable=false, changed = false, saveError = false;
    SourceState sourceState=SourceState::None;
    ChatTimestampStatus chatTimestampStatus=ChatTimestampStatus::Off;
    ChatTimestampStatus guildChatStatus=ChatTimestampStatus::Off;
    PersonalItemFrameStatus personalItemFrameStatus=PersonalItemFrameStatus::Off;
    CameraStatus cameraStatus=CameraStatus::Off;
    bool quickCastUnavailable=false;
    RespawnTimers respawns;
    std::uint64_t respawnNowMs=0;
    bool respawnResources=false,clearRespawns=false;
    std::function<ImTextureID(const MonsterIcon&)> resolveMonsterIcon;
    int page = 0;
    int settingsTab = 0;
    bool settingsTabChanged = false;
    Calculator calculator;
    TradeState trade;
    std::function<TradeTooltip(const TradeOffer&,std::size_t,std::uint64_t)> resolveTradeTooltip;
    AppearanceState appearance;
    LeashFrame leash;
    LeashProjection leashProjection;
    GroundContour leashGround;
    bool leashSurfaceReady=false;
    bool clearLeash=false;
    bool calculatorWasOpen=false;
    float menuFade = 0, damageExpand = 0, experienceExpand = 0, bossExpand = 0;
    ImVec2 menuPosition{}, menuSize{};
    bool menuWasOpen=false;
    bool restoreMenuSize=false;
    double previewTime = 0;
    FarmSession farm;
    FarmHistory history;
    uint32_t sessionCommand=0;
    bool historyError=false, retryHistory=false;
    bool checkpointError=false,retryCheckpoint=false;
    uint32_t knownFields=0;
    RollingStatistics statistics;
    MobLevelEstimate mobEstimate;
    RollingStatistics liveCombat;
    uint32_t liveFields=0;
    bool liveAvailable=false,mobDamageKnown=false;
    uint64_t mobDamage=0;
    uint64_t lastHitDamage=0;
    bool lastHitKnown=false;
    float damageReduction=0,stackTolerance=0;
    struct Gain { bool coins=false; double amount=0; float age=0; };
    std::array<Gain, 5> gains{};
    ImTextureID penyaIcon=0, perinIcon=0, lootPenyaIcon=0, logo=0;
    struct ItemVisual { std::array<char,128> name{}; ImTextureID icon=0; };
    std::function<ItemVisual(uint64_t,std::string_view)> resolveItem;
    std::function<ItemVisual(uint64_t)> describeItem;
    std::function<ImTextureID(unsigned)> appearanceSlotIcon;
    LootFeed lootFeed;
    struct LootMotion { uint64_t token=0; float offset=0; };
    std::array<LootMotion,LootFeed::Capacity> lootMotion{};
    bool feedAvailable=false, feedError=false;
    Rect onlineGiftOutline;
    bool resetViewedShops=false;
    TouchStatistics touches;
    TouchNotices touchNotices;
    bool touchesAvailable=false,touchStorageError=false;
    AwakeningStatistics awakenings;
    bool awakeningsAvailable=false,awakeningStorageError=false;
    struct ExperienceDelta { uint64_t amount=0; double percent=0; bool gain=true,percentKnown=false,available=false; } lastExperience;
    struct PenyaDelta { uint64_t amount=0; bool available=false,gain=true; } lastPenya;
    bool farmDetails=false;
    float farmDetailsFade=0;
    Rect farmDetailsControl;
    Rect bossHeaderControl,bossScrollbarControl,bossScrollArea;
    HudBounds hud;
    AutoLeftLayout autoLayout;
    std::array<OverlayPosition,2> effectiveLeft{};
    OverlayPosition effectiveTimer{};
    FToolsSnapshot snapshot{};
    uint64_t killedMobs=0;
    bool knowsKilledMobs=false;
    std::array<Rect,5> overlayControls{};
    bool overlayMouseCapture=false;
    std::array<Rect, 5> overlays{};
    bool interactive = false;
    bool overlayInputAt(float x,float y,bool alt,bool wheel=false) const {
        if(menu || placement.active())return true;
        for(const auto& control:overlayControls)if(control.contains(x,y))return true;
        if(farmDetailsControl.contains(x,y) || bossHeaderControl.contains(x,y) || bossScrollbarControl.contains(x,y))return true;
        if(wheel && bossScrollArea.contains(x,y))return true;
        if(alt)for(const auto& area:overlays)if(area.contains(x,y))return true;
        return false;
    }
};
void style();
void drawUi(Settings& settings, UiState& state, float dt);
void drawCursor(float scale);
void addGain(UiState& state, bool coins, double amount);
}
