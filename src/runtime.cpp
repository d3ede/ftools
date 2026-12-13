#include <ftools/api.h>
#include "mod_startup.hpp"
#include "ui.hpp"
#include "world_boundary.hpp"
#include "shop_tint.hpp"
#include "layout.hpp"
#include "icons.hpp"
#include "preview_data.hpp"
#include "monster_resources.hpp"
#include "game_skin_renderer.hpp"
#include "game_skin_host.hpp"
#include "receipt_feed.hpp"
#include "checkpoint.hpp"
#include "sources/client_source.hpp"
#include "sources/game_skin_layout_native.hpp"
#include "sources/event_tap.hpp"
#include "mouse_ownership.hpp"
#include "movement_keys.hpp"
#include "generated/font.hpp"
#include <backends/imgui_impl_dx9.h>
#include <backends/imgui_impl_win32.h>
#include <commctrl.h>
#include <shlobj.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <chrono>
#include <cstring>
#include <unordered_map>
#include <utility>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);
namespace ftools {
namespace {
struct ContextScope {
    ImGuiContext* previous = ImGui::GetCurrentContext();
    explicit ContextScope(ImGuiContext* context) { ImGui::SetCurrentContext(context); }
    ~ContextScope() { ImGui::SetCurrentContext(previous); }
};
bool validSnapshot(const FToolsSnapshot* s) {
    return s && s->size==sizeof *s && s->abiVersion==FTOOLS_ABI_VERSION &&
        std::isfinite(s->damage) && s->damage>=0 && std::isfinite(s->experience) && s->experience>=0 &&
        std::isfinite(s->activeSeconds) && s->activeSeconds>=0 && std::isfinite(s->levelProgress) &&
        s->levelProgress>=0 && s->levelProgress<=1 && s->criticalHits<=s->hits &&
        std::isfinite(s->peakHit) && s->peakHit>=0 && std::isfinite(s->experiencePercent) && s->experiencePercent>=0;
}
bool validGameplay(const FToolsGameplayTelemetry* d) {
    if(!d || d->size!=sizeof *d || d->abiVersion!=FTOOLS_ABI_VERSION ||
       d->base.size!=sizeof d->base || d->base.abiVersion!=FTOOLS_ABI_VERSION ||
       !validSnapshot(&d->base.snapshot) || (d->base.capabilities&~FTOOLS_DETAIL_CAPABILITIES) ||
       !std::isfinite(d->base.experienceToNextLevel) ||
       (d->base.experienceToNextLevel<0 && d->base.experienceToNextLevel!=-1) || d->lootCount>128) return false;
    const auto fields=d->base.capabilities;
    auto known=[&](uint32_t bits){return (fields&bits)==bits;};
    if(known(FTOOLS_HAS_INCOMING_HITS|FTOOLS_HAS_INCOMING_ATTEMPTS) && d->incomingHits>d->incomingAttempts) return false;
    if(known(FTOOLS_HAS_DODGES|FTOOLS_HAS_INCOMING_ATTEMPTS) && d->dodges>d->incomingAttempts) return false;
    if(known(FTOOLS_HAS_INCOMING_HITS|FTOOLS_HAS_DODGES|FTOOLS_HAS_INCOMING_ATTEMPTS) &&
       d->incomingHits>d->incomingAttempts-d->dodges) return false;
    if(known(FTOOLS_HAS_BLOCKS|FTOOLS_HAS_INCOMING_HITS) && d->blocks>d->incomingHits) return false;
    for(uint32_t i=0;i<d->lootCount;++i) {
        std::array<char,128> name{}; std::memcpy(name.data(),d->loot[i].name,name.size());
        if(!d->loot[i].itemId || !validLootName(name)) return false;
        for(uint32_t j=0;j<i;++j) if(d->loot[j].itemId==d->loot[i].itemId) return false;
    }
    return true;
}
class Runtime {
public:
    ImGuiContext* context = nullptr;
    HWND window = nullptr;
    IDirect3DDevice9* device = nullptr;
    DWORD thread = 0;
    Settings settings;
    UiState ui;
    Updater updater;
    Icons icons;
    BoundaryMesh boundaryMesh;
    bool boundaryWorldReady=false;
    TerrainHeight terrain;
    TerrainWorld terrainWorld;
    std::filesystem::path terrainRoot;
    double terrainPoll=-1;
    bool terrainOpened=false;
    std::filesystem::path settingsPath,historyPath;
    bool lost = false, subclassed = false, dirty = false;
    bool hotkeyHeld = false, escapeHeld = false;
    MouseOwnership mouseOwnership;
    MovementKeys movementKeys;
    std::array<bool,256> forwarded{};
    HCURSOR nativeCursor = nullptr;
    unsigned hideCalls = 0;
    ULONGLONG edited = 0;
    LARGE_INTEGER previous{}, frequency{}, origin{};
    double lastPreviewSample=846;
    std::unique_ptr<source::Reader> live;
    source::Status liveStatus=source::Status::Waiting;
    double lastSourcePoll=-1;
    OnlineGiftNotice giftNotice;
    OnlineGift onlineGift;
    ULONGLONG nextGiftPoll=0;
    ShopVisits shopVisits;
    ShopBrowse shopBrowse;
    ULONGLONG nextShopPoll=0;
    MonsterResources monsterResources;
    GameSkinRenderer gameSkin;
    uint64_t sourceGeneration=0;
    ReceiptFeed receiptFeed;
    uint32_t checkpointCharacter=0;
    CheckpointSlot checkpointSlot;
    bool farmSourceReady=false;
    bool checkpointLoaded=false;
    double lastCheckpoint=-1;
    std::optional<FarmCheckpoint> finishedCheckpoint;

    bool onThread() const { return GetCurrentThreadId()==thread; }
    double now() const {
        LARGE_INTEGER time{}; QueryPerformanceCounter(&time);
        return static_cast<double>(time.QuadPart-origin.QuadPart)/frequency.QuadPart;
    }
    static uint64_t utcMs() {
        return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch()).count());
    }
    const std::filesystem::path& activePath() const { return checkpointSlot.path(); }
    bool flushFinished() {
        if(!finishedCheckpoint) return true;
        const bool journal=saveCheckpoint(activePath(),*finishedCheckpoint);
        const bool history=saveFarmHistory();
        const bool cleared=journal && history && clearCheckpoint(activePath());
        ui.checkpointError=!cleared;
        if(cleared) finishedCheckpoint.reset();
        return cleared;
    }
    bool saveActive(bool force=false) {
        if(!checkpointCharacter || !checkpointLoaded) return true;
        const double time=now();
        if(!force && lastCheckpoint>=0 && time-lastCheckpoint<5) return !ui.checkpointError;
        lastCheckpoint=time;
        if(finishedCheckpoint) return flushFinished();
        const auto record=ui.farm.checkpoint(utcMs());
        if(!record) return !ui.checkpointError;
        const auto phase=ui.farm.phase()==FarmPhase::Paused ? CheckpointPhase::Paused : CheckpointPhase::Running;
        ui.checkpointError=!saveCheckpoint(activePath(),{checkpointCharacter,phase,*record});
        return !ui.checkpointError;
    }
    bool bindCharacter(uint32_t character,double time) {
        if(!character) return false;
        if(character==checkpointCharacter && checkpointLoaded) return true;
        if(character!=checkpointCharacter) {
            if(!saveActive(true)) return false;
            ui.farm=FarmSession{}; ui.farm.rebaseClock(time); ui.statistics={}; ui.mobEstimate={}; ui.gains={}; clearFeed();
            checkpointCharacter=character; checkpointLoaded=false; sourceGeneration=0;
            checkpointSlot.release();
        }
        if(!checkpointSlot.acquire(settingsPath,character)) { ui.checkpointError=true; return false; }
        const auto loaded=loadCheckpoint(activePath());
        if(!loaded.ok || (loaded.value && loaded.value->characterId!=character)) { ui.checkpointError=true; return false; }
        ui.checkpointError=false;
        if(!loaded.value) { checkpointLoaded=true; return true; }
        const auto& checkpoint=*loaded.value;
        if(checkpoint.phase==CheckpointPhase::Finished) {
            checkpointLoaded=true;
            finishedCheckpoint=checkpoint; appendHistory(ui.history,checkpoint.record);
            return flushFinished();
        }
        // A completed history record also protects against a failed journal clear.
        const bool completed=std::any_of(ui.history.begin(),ui.history.end(),[&](const FarmRecord& r) {
            return r.startedMs==checkpoint.record.startedMs && r.endedMs>=checkpoint.record.endedMs && r.activeSeconds>=checkpoint.record.activeSeconds;
        });
        if(completed) { checkpointLoaded=clearCheckpoint(activePath()); ui.checkpointError=!checkpointLoaded; return checkpointLoaded; }
        const auto phase=checkpoint.phase==CheckpointPhase::Paused ? FarmPhase::Paused : FarmPhase::Running;
        checkpointLoaded=ui.farm.restore(checkpoint.record,phase,time);
        ui.checkpointError=!checkpointLoaded;
        return checkpointLoaded;
    }
    struct ItemDescription {
        source::ItemMetadata metadata;
        std::uint64_t lastUsed=0, retryAfter=0;
        bool loaded=false;
    };
    std::unordered_map<uint64_t,ItemDescription> itemDescriptions;
    std::uint64_t itemUse=0;
    UiState::ItemVisual loadItemVisual(uint64_t id,std::string_view icon,bool loadIcon=true) {
        UiState::ItemVisual visual;
        if(icon.empty() && live) {
            auto found=itemDescriptions.find(id);
            if(found==itemDescriptions.end()) {
                if(itemDescriptions.size()>=ItemCacheCapacity) {
                    const auto oldest=std::min_element(itemDescriptions.begin(),itemDescriptions.end(),[](const auto& a,const auto& b) {
                        return a.second.lastUsed<b.second.lastUsed;
                    });
                    itemDescriptions.erase(oldest);
                }
                found=itemDescriptions.try_emplace(id).first;
            }
            auto& description=found->second;
            description.lastUsed=++itemUse;
            if(!description.loaded) {
                const auto time=GetTickCount64();
                if(time>=description.retryAfter) {
                    description.loaded=live->describe(id,description.metadata);
                    description.retryAfter=time+1000;
                }
            }
            visual.name=description.metadata.name;
            icon=description.metadata.icon.data();
        }
        if(loadIcon && !icon.empty()) visual.icon=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.item(icon)));
        return visual;
    }
    void feedChange(const LootChange& change) {
        if(change.kind!=LootChangeKind::Item) return;
        ui.lootFeed.push(now(),change);
    }
    void clearFeed() { receiptFeed.reset(); ui.lootFeed.clear(); ui.lootMotion={}; ui.lastExperience={}; ui.lastPenya={}; ui.feedAvailable=false; ui.feedError=false; ui.liveCombat={}; ui.liveFields=0; ui.liveAvailable=false; ui.mobDamageKnown=false; ui.lastHitKnown=false; }
    void syncFarm() {
        const auto& data=ui.farm.totals();
        const auto before=ui.snapshot;
        ui.hasData=ui.farm.hasData(); ui.knownFields=data.knownFields;
        ui.snapshot={sizeof(FToolsSnapshot),FTOOLS_ABI_VERSION,data.stats.damage,data.stats.experience,ui.farm.seconds(),
            data.levelProgress,data.stats.hits,data.stats.criticalHits,data.peakHit,data.stats.penya,data.experiencePercent};
        ui.killedMobs=data.killedMobs; ui.knowsKilledMobs=ui.hasData && data.knowsKilledMobs;
        if(ui.farm.phase()==FarmPhase::Running) {
            if(data.stats.experience>before.experience) addGain(ui,false,data.stats.experience-before.experience);
            if(data.stats.penya>before.penya) addGain(ui,true,static_cast<double>(data.stats.penya-before.penya));
            if(ui.hasData) {
                ui.statistics.observe(ui.farm.seconds(),data.stats);
                ui.mobEstimate.observe(ui.farm.seconds(),data.stats.experience,data.killedMobs,
                    (data.knownFields&FarmTarget) ? data.stats.remainingExperience : -1,
                    (data.knownFields&(FarmExperience|FarmKills))==(FarmExperience|FarmKills));
            }
        }
        ui.statistics.update(ui.farm.seconds());
    }
    bool submit(const FToolsTelemetry& data,const FToolsGameplayTelemetry* details=nullptr,bool notify=true,const uint64_t* spent=nullptr,const source::Sample* outcomes=nullptr,bool collectFarm=true) {
        const auto fields=data.capabilities|(spent ? uint32_t(FarmMoneySpent) : 0u);
        const auto& s=data.snapshot;
        FarmSample input;
        const bool hits=(fields&FTOOLS_HAS_HITS)!=0;
        input.stats={ (fields&FTOOLS_HAS_DAMAGE) ? s.damage : 0,
            (fields&FTOOLS_HAS_EXPERIENCE) ? s.experience : 0,
            (fields&FTOOLS_HAS_LEVEL_TARGET) ? data.experienceToNextLevel : -1,
            hits ? s.hits : 0,(fields&FTOOLS_HAS_MISSES) && hits ? data.missedHits : 0,
            (fields&FTOOLS_HAS_CRITICALS) && hits ? s.criticalHits : 0,
            (fields&FTOOLS_HAS_PENYA) ? s.penya : 0,(fields&FTOOLS_HAS_MISSES)!=0 && hits,
            (fields&FTOOLS_HAS_CRITICALS)!=0 && hits};
        input.levelProgress=(fields&FTOOLS_HAS_PROGRESS) ? s.levelProgress : 0;
        input.experiencePercent=(fields&FTOOLS_HAS_XP_PERCENT) ? s.experiencePercent : 0;
        input.killedMobs=(fields&FTOOLS_HAS_KILLS) ? data.killedMobs : 0;
        input.knowsKilledMobs=(fields&FTOOLS_HAS_KILLS)!=0; input.knownFields=fields;
        input.peakHit=(fields&FTOOLS_HAS_PEAK) ? s.peakHit : 0;
        if(spent) input.penyaSpent=*spent;
        if(details) {
            input.incomingDamage=details->incomingDamage; input.incomingHits=details->incomingHits;
            input.dodges=details->dodges; input.blocks=details->blocks; input.incomingAttempts=details->incomingAttempts;
            input.lootItems=details->lootCount;
            for(uint32_t i=0;i<input.lootItems;++i) {
                input.loot[i].itemId=details->loot[i].itemId; input.loot[i].quantity=details->loot[i].quantity;
                std::memcpy(input.loot[i].name.data(),details->loot[i].name,128);
            }
        }
        if(collectFarm && (!ui.farm.advance(now()) || !ui.farm.observe(input))) return false;
        ui.liveFields=fields; ui.liveAvailable=fields!=0;
        auto combat=input.stats;
        combat.experience=0;combat.penya=0;combat.remainingExperience=-1;
        if(hits) combat.criticalHits=s.criticalHits; // unavailable crit classification must not reset DPS
        if(hits && outcomes && (outcomes->known&source::OutgoingOutcomes)) {
            combat.knowsOutcomes=true;
            combat.blockedHits=outcomes->blockedHits;
            combat.unknownOutcomeHits=outcomes->unknownOutcomeHits;
        }
        ui.liveCombat.observe(now(),combat); ui.liveCombat.update(now());
        if(notify) {
            receiptFeed.observe(input,[&](const LootChange& change) { feedChange(change); });
            ui.feedAvailable=(fields&FTOOLS_HAS_LOOT)!=0;
        }
        ui.sourceAvailable=fields!=0;
        syncFarm(); return true;
    }
    bool saveFarmHistory() {
        ui.historyError=!mergeHistory(historyPath,ui.history);
        return !ui.historyError;
    }
    bool pollLive(bool force=false) {
        if(!live) return false;
        const double time=now();
        if(!force && lastSourcePoll>=0 && time-lastSourcePoll<1) return liveStatus==source::Status::Ok;
        lastSourcePoll=time;
        ui.touchesAvailable=live->readTouches(ui.touches,ui.touchStorageError);
        ui.awakeningsAvailable=live->readAwakenings(ui.awakenings,ui.awakeningStorageError);
        source::Sample sample;
        liveStatus=live->poll(sample);
        if(liveStatus!=source::Status::Ok) {
            if(liveStatus==source::Status::Waiting || liveStatus==source::Status::ProcessGone)ui.respawns.channel({});
            if(liveStatus==source::Status::Waiting || liveStatus==source::Status::ProcessGone) ui.touchNotices={};
            if(liveStatus==source::Status::Unstable) return false;
            ui.sourceAvailable=false;
            ui.liveAvailable=false; ui.mobDamageKnown=false; ui.lastHitKnown=false;
            ui.feedError=true;
            // Invalidate completeness without subtracting already collected
            // totals. A later sample establishes new per-field baselines.
            FarmSample unknown;
            unknown.stats.remainingExperience=-1;
            ui.farm.rebaseClock(time);
            if(liveStatus==source::Status::Waiting || liveStatus==source::Status::ProcessGone) ui.farm.rebaseSource();
            else ui.farm.observe(unknown);
            syncFarm();
            ui.sourceState=liveStatus==source::Status::Waiting ? SourceState::Waiting :
                (liveStatus==source::Status::Unsupported ? SourceState::Unsupported : SourceState::Error);
            return false;
        }
        ui.respawns.character(sample.characterId);
        ui.respawns.channel(sample.channel);
        for(std::uint32_t i=0;i<sample.monsterDeathCount;++i) {
            if(!sample.monsterDeaths[i].channel.known())continue;
            RespawnEntry entry;
            if(monsterResources.resolve(sample.monsterDeaths[i],entry))ui.respawns.add(std::move(entry));
            else ui.respawns.restart(sample.monsterDeaths[i]);
        }
        ui.touchNotices.keepCharacter(sample.characterId);
        farmSourceReady=bindCharacter(sample.characterId,time);
        // Journal failures must not disable appearance, trading or live combat.
        // Keep new samples out of an unbound or previous character's farm.
        if(!farmSourceReady) ui.farm.rebaseClock(time);
        if(sourceGeneration && sourceGeneration!=sample.generation) {
            ui.farm.rebaseSource(); ui.statistics={}; ui.mobEstimate={}; ui.gains={}; clearFeed();
        }
        sourceGeneration=sample.generation;
        ui.mobDamage=sample.mobDamage; ui.mobDamageKnown=sample.mobDamageKnown;
        ui.lastHitDamage=sample.lastHitDamage; ui.lastHitKnown=sample.lastHitKnown;
        ui.hud={static_cast<float>(sample.hud.width),static_cast<float>(sample.hud.height),
            static_cast<float>(sample.hud.leftTop),static_cast<float>(sample.hud.leftBottom),sample.hud.known};
        FToolsGameplayTelemetry data{};
        data.size=sizeof data; data.abiVersion=FTOOLS_ABI_VERSION;
        auto& base=data.base;
        base.size=sizeof base; base.abiVersion=FTOOLS_ABI_VERSION;
        base.snapshot={sizeof(FToolsSnapshot),FTOOLS_ABI_VERSION,static_cast<double>(sample.damage),
            static_cast<double>(sample.experience),0,sample.levelProgress,sample.hits,sample.criticalHits,
            static_cast<double>(sample.peakHit),sample.penya,sample.experiencePercent};
        base.missedHits=sample.missedHits; base.experienceToNextLevel=sample.experienceToNextLevel;
        base.killedMobs=sample.killedMobs;
        const std::array<std::pair<uint64_t,uint32_t>,17> mapping{{
            {source::Damage,FTOOLS_HAS_DAMAGE},{source::IncomingDamage,FTOOLS_HAS_INCOMING_DAMAGE},
            {source::Experience,FTOOLS_HAS_EXPERIENCE},{source::Money,FTOOLS_HAS_PENYA},{source::Kills,FTOOLS_HAS_KILLS},
            {source::Hits,FTOOLS_HAS_HITS},{source::Misses,FTOOLS_HAS_MISSES},{source::Criticals,FTOOLS_HAS_CRITICALS},
            {source::Peak,FTOOLS_HAS_PEAK},{source::Progress,FTOOLS_HAS_PROGRESS},{source::LevelTarget,FTOOLS_HAS_LEVEL_TARGET},
            {source::XpPercent,FTOOLS_HAS_XP_PERCENT},{source::Loot,FTOOLS_HAS_LOOT},
            {source::IncomingHits,FTOOLS_HAS_INCOMING_HITS},{source::Dodges,FTOOLS_HAS_DODGES},
            {source::Blocks,FTOOLS_HAS_BLOCKS},{source::IncomingAttempts,FTOOLS_HAS_INCOMING_ATTEMPTS}}};
        for(const auto& [known,capability]:mapping) if(sample.known&known) base.capabilities|=capability;
        data.incomingDamage=sample.incomingDamage; data.incomingHits=sample.incomingHits;
        data.dodges=sample.dodges; data.blocks=sample.blocks; data.incomingAttempts=sample.incomingAttempts;
        data.lootCount=sample.lootItems;
        for(uint32_t i=0;i<data.lootCount;++i) {
            data.loot[i].itemId=sample.loot[i].itemId; data.loot[i].quantity=sample.loot[i].quantity;
            if(validLootName(sample.loot[i].name)) std::memcpy(data.loot[i].name,sample.loot[i].name.data(),128);
        }
        if(!validGameplay(&data) || !submit(base,&data,!sample.changesComplete,(sample.known&source::MoneySpent) ? &sample.penyaSpent : nullptr,&sample,farmSourceReady)) {
            FarmSample unknown; unknown.stats.remainingExperience=-1;
            if(farmSourceReady) { ui.farm.advance(time); ui.farm.observe(unknown); }
            else ui.farm.rebaseClock(time);
            syncFarm();
            liveStatus=source::Status::InvalidData; ui.sourceAvailable=false; ui.sourceState=SourceState::Error;
            ui.liveAvailable=false; ui.mobDamageKnown=false; ui.lastHitKnown=false;
            return false;
        }
        if(sample.changesComplete) {
            ui.feedAvailable=true;
            for(uint32_t i=0;i<std::min(sample.changeCount,static_cast<uint32_t>(sample.changes.size()));++i) {
                const auto& native=sample.changes[i];
                if(native.kind==source::ChangeKind::Experience) {
                    ui.lastExperience={native.amount,native.percent,native.gain,native.percentKnown,true};
                    continue;
                }
                if(native.kind==source::ChangeKind::Penya) {
                    // Follow the native farm counter: a one-perin conversion is not income.
                    if(native.amount && (!native.gain || native.amount!=100000000))
                        ui.lastPenya={native.amount,true,native.gain};
                    LootChange change; change.sequence=native.sequence; change.kind=LootChangeKind::Penya;
                    change.amount=native.amount; change.gain=native.gain;
                    feedChange(change);
                    continue;
                }
                LootChange change; change.sequence=native.sequence; change.itemId=native.itemId;
                change.amount=native.amount; change.gain=native.gain; change.name=native.metadata.name;
                std::copy_n(native.metadata.icon.begin(),change.icon.size(),change.icon.begin());
                feedChange(change);
            }
        }
        ui.feedError=false;
        ui.sourceState=SourceState::Connected;
        return true;
    }
    HRESULT connectSource(const FToolsSourceOptions& options) {
        if(ui.preview) return E_ACCESSDENIED;
        if(live) pollLive(true);
        if(!saveActive(true)) return E_FAIL;
        if(!checkpointCharacter) if(const auto record=ui.farm.stop(now(),utcMs())) { appendHistory(ui.history,*record); saveFarmHistory(); }
        if(checkpointCharacter) { ui.farm=FarmSession{}; checkpointCharacter=0; checkpointLoaded=false; checkpointSlot.release(); ui.statistics={}; ui.mobEstimate={}; }
        live.reset(); ui.farm.rebaseSource(); sourceGeneration=0; lastSourcePoll=-1; clearFeed();
        giftNotice={}; onlineGift={}; nextGiftPoll=0;
        shopVisits={}; shopBrowse={}; nextShopPoll=0;
        itemDescriptions.clear();
        ui.touches={}; ui.touchesAvailable=false; ui.touchStorageError=false;
        ui.touchNotices={};
        ui.awakenings={}; ui.awakeningsAvailable=false; ui.awakeningStorageError=false;
        auto next=std::make_unique<source::Reader>();
        liveStatus=next->connect(options.processId,(options.flags&FTOOLS_SOURCE_EVENTS) ? source::Mode::Events : source::Mode::ReadOnly,
            settingsPath.parent_path());
        if(liveStatus!=source::Status::Ok) {
            ui.sourceAvailable=false; ui.sourceState=liveStatus==source::Status::Unsupported ? SourceState::Unsupported : SourceState::Error;
            return E_FAIL;
        }
        live=std::move(next); live->hideLootNotifications(settings.hideLootNotifications); pollLive(true); return S_OK;
    }
    void disconnectSource() {
        if(live) pollLive(true);
        const bool saved=saveActive(true);
        if(!checkpointCharacter) if(const auto record=ui.farm.stop(now(),utcMs())) { appendHistory(ui.history,*record); saveFarmHistory(); }
        if(checkpointCharacter && saved) { ui.farm=FarmSession{}; checkpointCharacter=0; checkpointLoaded=false; checkpointSlot.release(); ui.statistics={}; ui.mobEstimate={}; }
        live.reset(); ui.farm.rebaseSource(); ui.sourceAvailable=false; ui.sourceState=SourceState::None; clearFeed();
        giftNotice={}; onlineGift={}; nextGiftPoll=0;
        shopVisits={}; shopBrowse={}; nextShopPoll=0;
        itemDescriptions.clear();
        ui.touches={}; ui.touchesAvailable=false; ui.touchStorageError=false;
        ui.touchNotices={};
        ui.awakenings={}; ui.awakeningsAvailable=false; ui.awakeningStorageError=false;
    }
    HRESULT control(uint32_t command) {
        if(live) {
            const auto character=checkpointCharacter;
            const bool available=pollLive(true);
            if(character && character!=checkpointCharacter) return S_FALSE;
            if(!available && (command==FTOOLS_SESSION_START || command==FTOOLS_SESSION_RESUME)) return S_FALSE;
        }
        if(live && !farmSourceReady) return E_FAIL;
        if(finishedCheckpoint && command==FTOOLS_SESSION_START && !flushFinished()) return E_FAIL;
        if(ui.preview) {
            ui.previewTime=846+now();
            const auto sample=previewGameplay(ui.previewTime); submit(sample.base,&sample);
            lastPreviewSample=ui.previewTime;
        }
        const double time=now();
        bool changed=false;
        if(command==FTOOLS_SESSION_START) {
            changed=ui.farm.start(time,utcMs());
            if(changed) { ui.statistics={}; ui.mobEstimate={}; ui.gains={}; }
        } else if(command==FTOOLS_SESSION_PAUSE) changed=ui.farm.pause(time);
        else if(command==FTOOLS_SESSION_RESUME) changed=ui.farm.resume(time);
        else if(command==FTOOLS_SESSION_STOP) {
            const auto record=ui.farm.stop(time,utcMs());
            if(!record) return E_UNEXPECTED;
            appendHistory(ui.history,*record);
            if(checkpointCharacter) { finishedCheckpoint=FarmCheckpoint{checkpointCharacter,CheckpointPhase::Finished,*record}; flushFinished(); }
            else saveFarmHistory();
            changed=true;
        } else return E_INVALIDARG;
        if(!changed) return E_UNEXPECTED;
        syncFarm(); ui.statistics.update(ui.farm.seconds(),true); saveActive(true); return S_OK;
    }
    void advancePreview(double elapsed) {
        (void)elapsed;
        ui.previewTime=846+now();
        ui.leash={};
        if(settings.leash.enabled) {
            ui.leash.available=true;ui.leash.count=7;ui.leash.player={1000,1000};
            const float heading=static_cast<float>(ui.previewTime)*.2f;
            ui.leash.facing={std::sin(heading),std::cos(heading)};ui.leash.facingKnown=true;
            const float radius=settings.leash.radius;
            for(std::size_t i=0;i<ui.leash.count;++i) {
                const float a=6.2831853f*i/ui.leash.count;
                const LeashPoint anchor{1000+std::cos(a)*radius*.35f,1000+std::sin(a)*radius*.35f};
                const float margin=i ? radius*.45f : radius*(.15f+.10f*std::sin(static_cast<float>(ui.previewTime)*.25f));
                ui.leash.mobs[i]={static_cast<std::uint32_t>(i+1),static_cast<std::uint32_t>(i+1),anchor,
                    {anchor.x+radius-margin,anchor.z},ui.previewTime,true};
            }
        }
        if(std::floor(ui.previewTime)!=std::floor(lastPreviewSample)) {
            const auto data=previewGameplay(ui.previewTime);
            submit(data.base,&data);
            lastPreviewSample=ui.previewTime;
        }
    }
    bool foreground() const { return GetForegroundWindow()==window; }
    bool mouseOwned(bool wheel=false) const {
        if(!foreground()) return false;
        POINT p{}; GetCursorPos(&p); ScreenToClient(window,&p);
        return mouseOwnership.pointer(ui.overlayInputAt(static_cast<float>(p.x),static_cast<float>(p.y),
            (GetAsyncKeyState(VK_MENU)&0x8000)!=0,wheel));
    }
    void cursor(bool own) {
        if(own) {
            if(!hideCalls) nativeCursor=GetCursor();
            CURSORINFO info{}; info.cbSize=sizeof info;
            if(!hideCalls || (GetCursorInfo(&info) && (info.flags&CURSOR_SHOWING))) {
                // Bound each reconciliation and restore exactly our own decrements.
                for(unsigned i=0;i<32 && hideCalls<256;++i) {
                    ++hideCalls;
                    if(ShowCursor(FALSE)<0) break;
                }
            }
            SetCursor(nullptr);
        } else if(hideCalls) {
            SetCursor(nativeCursor);
            while(hideCalls) { ShowCursor(TRUE); --hideCalls; }
            nativeCursor=nullptr;
        }
    }
    void save() {
        if(!dirty) return;
        ui.saveError=!saveSettings(settingsPath,settings);
        // Failed saves are retried only by another edit, explicit Retry, or shutdown.
        dirty=false;
    }
    bool initialize(const FToolsInit& init) {
        thread=GetCurrentThreadId(); window=init.window; device=init.device;
        if(init.settingsPath) settingsPath=init.settingsPath;
        else {
            wchar_t local[MAX_PATH]{};
            if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA,nullptr,SHGFP_TYPE_CURRENT,local))) return false;
            settingsPath=std::filesystem::path(local)/L"FTools"/L"settings.ini";
        }
        settings=loadSettings(settingsPath);
        historyPath=settingsPath.parent_path()/L"history.tsv";
        const auto loadedHistory=loadHistory(historyPath);
        if(loadedHistory) ui.history=*loadedHistory;
        else ui.historyError=true;
        QueryPerformanceFrequency(&frequency); QueryPerformanceCounter(&previous); origin=previous;
        ui.preview=(init.flags&FTOOLS_PREVIEW)!=0;
        if(!ui.preview) updater.enableInstallation();
        ui.menu=ui.preview;
        ui.previewTime=846;
        if(ui.preview) {
            const auto initial=previewGameplay(846);
            submit(initial.base,&initial);
        }
        auto* previousContext=ImGui::GetCurrentContext();
        context=ImGui::CreateContext();
        auto& io=ImGui::GetIO();
        io.IniFilename=nullptr; io.LogFilename=nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NoMouseCursorChange;
        ImFontConfig font;
        font.FontDataOwnedByAtlas=false;
        font.OversampleH=2; font.OversampleV=2;
        auto* loaded=io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(FontData),sizeof FontData,18,&font,io.Fonts->GetGlyphRangesCyrillic());
        bool ok=loaded && ImGui_ImplWin32_Init(window);
        if(ok) ok=ImGui_ImplDX9_Init(device);
        ImGui::SetCurrentContext(previousContext);
        if(!ok) return false;
        {
            wchar_t executable[32768]{};
            GetModuleFileNameW(nullptr,executable,32768);
            const auto assetRoot=init.gameAssetRoot ? std::filesystem::path(init.gameAssetRoot) : std::filesystem::path(executable).parent_path();
            terrainRoot=assetRoot;
            icons.load(device,assetRoot);
            HMODULE module=nullptr;wchar_t moduleFile[32768]{};
            GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,reinterpret_cast<LPCWSTR>(&FTools_Initialize),&module);
            GetModuleFileNameW(module,moduleFile,32768);
            gameSkin.root(assetRoot,std::filesystem::path(moduleFile).parent_path()/L"FTools-skins");
            monsterResources.load(assetRoot);ui.respawnResources=monsterResources.available;
            if(ui.preview) {
                ui.respawns.character(1);ui.respawns.channel({1,1,1});const auto tick=GetTickCount64();
                if(!monsterResources.available)ui.respawns.add({{1,23,1,10,10,tick,{1,1,1}},"Giant monster",{},2100,0});
                for(auto death:{MonsterDeath{1,95,1,8280,1948,tick},MonsterDeath{2,1182,1,8147,8929,tick}}) {
                    death.channel=ui.respawns.currentChannel();
                    RespawnEntry entry;if(monsterResources.resolve(death,entry))ui.respawns.add(std::move(entry));
                }
            }
            ui.resolveMonsterIcon=[this](const MonsterIcon& icon){return static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.monster(icon)));};
            ui.penyaIcon=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.penya));
            ui.lootPenyaIcon=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.lootPenya));
            ui.perinIcon=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.perin));
            ui.logo=static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.logo));
            ui.resolveItem=[this](uint64_t id,std::string_view icon) { return loadItemVisual(id,icon); };
            ui.describeItem=[this](uint64_t id) { return loadItemVisual(id,{},false); };
            ui.resolveTradeTooltip=[this](const TradeOffer& offer,std::size_t index,std::uint64_t generation) {
                return live && ui.sourceAvailable ? live->tradeTooltip(offer,index,generation):TradeTooltip{};
            };
            ui.appearanceSlotIcon=[this](unsigned slot) {return static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(icons.appearanceSlot(slot)));};
        }
        subclassed=SetWindowSubclass(window,windowProc,reinterpret_cast<UINT_PTR>(this),reinterpret_cast<DWORD_PTR>(this))!=FALSE;
        return subclassed;
    }
    ~Runtime() {
        if(live) pollLive(true);
        if(!checkpointCharacter && ui.farm.phase()!=FarmPhase::Idle) control(FTOOLS_SESSION_STOP);
        saveActive(true);
        live.reset();
        cursor(false);
        if(subclassed && IsWindow(window)) RemoveWindowSubclass(window,windowProc,reinterpret_cast<UINT_PTR>(this));
        if(dirty || ui.saveError) { dirty=true; save(); }
        if(context) {
            auto* old=ImGui::GetCurrentContext();
            ImGui::SetCurrentContext(context);
            if(ImGui::GetIO().BackendRendererUserData) ImGui_ImplDX9_Shutdown();
            if(ImGui::GetIO().BackendPlatformUserData) ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext(context);
            ImGui::SetCurrentContext(old==context ? nullptr : old);
        }
    }
    bool wantsBoundary() const {return !lost && live && !ui.preview && settings.leash.enabled && settings.leash.worldBoundary && !ui.placement.active();}
    void prepareBoundary() {
        if(live) live->pollLeash(ui.leash,settings.leash,ui.clearLeash);
        else if(!ui.preview) ui.leash={};
        ui.clearLeash=false;
        ui.leashProjection={};
        if(ui.preview && settings.leash.enabled && settings.leash.worldBoundary) {
            // Synthetic perspective for the standalone scene; never used by a live source.
            const auto display=ImGui::GetIO().DisplaySize;
            if(display.x>0 && display.y>0) {
                auto& camera=ui.leashProjection;const float forward=220/std::hypot(180.f,220.f),up=180/std::hypot(180.f,220.f);
                const float depth=std::hypot(180.f,220.f),f=1.7f,aspect=display.x/display.y,q=1000.f/999.f;
                camera.matrix={f/aspect,0,0,0, 0,forward*f,-up*q,-up, 0,up*f,forward*q,forward,
                    -1000*f/aspect,-1000*up*f,(depth-1000*forward)*q-q,depth-1000*forward};
                camera.view={1,0,0,0, 0,forward,-up,0, 0,up,forward,0, -1000,-1000*up,depth-1000*forward,1};
                camera.projection={f/aspect,0,0,0, 0,f,0,0, 0,0,q,1, 0,0,-q,0};
                camera.width=camera.outputWidth=display.x;camera.height=camera.outputHeight=display.y;camera.available=true;
            }
        }
        if(live && settings.leash.enabled && settings.leash.worldBoundary && live->leashProjection(ui.leashProjection)) {
            IDirect3DSurface9* target=nullptr;D3DSURFACE_DESC description{};
            if(SUCCEEDED(device->GetRenderTarget(0,&target))) {
                const auto result=target->GetDesc(&description);target->Release();
                if(SUCCEEDED(result) && description.Width && description.Height &&
                   ui.leashProjection.x+ui.leashProjection.width<=description.Width &&
                   ui.leashProjection.y+ui.leashProjection.height<=description.Height) {
                    ui.leashProjection.outputWidth=float(description.Width);ui.leashProjection.outputHeight=float(description.Height);
                } else ui.leashProjection.available=false;
            } else ui.leashProjection.available=false;
        }
        const auto leashSummary=summarize(ui.leash,settings.leash.radius);
        if(!settings.leash.enabled || !settings.leash.worldBoundary || !leashSummary.known || leashSummary.unanchored || ui.leash.incomplete || ui.leash.positionGap) {
            ui.leashGround={};terrainPoll=-1;
            if(!settings.leash.enabled || !settings.leash.worldBoundary){terrain.clear();terrainWorld={};terrainOpened=false;}
        } else if(terrainPoll<0 || this->now()-terrainPoll>=.1 || !(terrainWorld==ui.leash.world)) {
            terrainPoll=this->now();
            if(ui.preview) {
                ui.leashGround=groundContour(ui.leash,settings.leash.radius,[](LeashPoint p,float& y){y=5*std::sin((p.x-1000)*.018f)*std::cos((p.z-1000)*.02f);return true;});
            } else {
                if(!(terrainWorld==ui.leash.world)){boundaryMesh.clear();terrainWorld=ui.leash.world;terrainOpened=terrain.open(terrainRoot,terrainWorld);}
                if(terrainOpened)ui.leashGround=groundContour(ui.leash,settings.leash.radius,[&](LeashPoint p,float& y){return terrain.height(p,y);});
                else ui.leashGround={};
            }
        }
        if(!ui.leashGround.count){boundaryMesh.clear();return;}
        if(ui.preview)boundaryMesh.update(ui.leashGround,settings.leash.worldWidth,[](LeashPoint p,float& y){y=5*std::sin((p.x-1000)*.018f)*std::cos((p.z-1000)*.02f);return true;});
        else if(terrainOpened)boundaryMesh.update(ui.leashGround,settings.leash.worldWidth,[&](LeashPoint p,float& y){return terrain.height(p,y);});
        else boundaryMesh.clear();
        ui.leashGround.incomplete|=boundaryMesh.incomplete;
    }
    BoundaryStyle surfaceStyle() const {
        const auto summary=summarize(ui.leash,settings.leash.radius);
        return boundaryStyle(summary.remaining,settings.leash.warning,settings.leash.opacity,settings.leash.worldGlow,settings.leash.worldPulse && settings.animations,now());
    }
    bool worldSurface(IDirect3DDevice9* current,const D3DMATRIX& projection) {
        if(current!=device || !wantsBoundary())return false;
        LeashProjection camera;if(!live->leashProjection(camera) || !boundaryWorldContext(device,camera,projection))return false;
        prepareBoundary();ui.leashProjection=camera;
        const auto summary=summarize(ui.leash,settings.leash.radius);
        if(!summary.known || summary.unanchored || ui.leash.incomplete || ui.leash.positionGap || boundaryMesh.vertices.empty() ||
           (settings.leash.warningOnly && summary.remaining>settings.leash.warning)){boundaryWorldReady=true;return true;}
        const bool drawn=drawWorldBoundary(device,boundaryMesh,camera,surfaceStyle());boundaryWorldReady=drawn;return drawn;
    }
    void updateGiftNotification(ImVec2 display) {
        ui.onlineGiftOutline={};
        if(!live || !settings.onlineGiftNotifications) {
            onlineGift={}; nextGiftPoll=0;
            return;
        }
        const auto now=GetTickCount64();
        if(now>=nextGiftPoll) {
            nextGiftPoll=now+200;
            onlineGift=live->onlineGift();
            if(giftNotice.observe(onlineGift)) MessageBeep(MB_ICONASTERISK);
        }
        if(onlineGift.width!=display.x || onlineGift.height!=display.y) return;
        const auto& b=onlineGift.bounds;
        ui.onlineGiftOutline={{float(b[0]),float(b[1])},{float(b[2]),float(b[3])}};
    }
    void updateShopVisits() noexcept {
        const bool reset=std::exchange(ui.resetViewedShops,false);
        if(!live || !settings.markViewedShops || !live->shopTrackingAvailable()) {
            if(nextShopPoll) {
                if(live) live->captureShopClosures(false);
                shopVisits={}; shopBrowse={}; nextShopPoll=0;
            }
            return;
        }
        if(!nextShopPoll) live->captureShopClosures(true);
        const auto now=GetTickCount64();
        if(reset || now>=nextShopPoll) {
            live->applyShopClosures(shopVisits);
            shopBrowse=live->shopBrowse();
            nextShopPoll=now+75;
        }
        shopVisits.update(now,settings.viewedShopResetMinutes,reset,shopBrowse);
    }
    AppearanceOptions lastAppearance;
    double nextAppearancePoll=0;
    void updateAppearancePreview() {
        auto& a=ui.appearance;
        if(ui.menu && ui.page==13 && !a.previewWasOpen)a.previewRotation=0;
        if(!live || ui.preview || !a.previewRequested || ui.page!=13 || (!ui.menu && ui.menuFade<=0)) {
            if(live)live->clearAppearancePreview();a.previewTexture=0;a.previewStatus=AppearancePreviewStatus::Waiting;return;
        }
        auto* image=live->appearancePreview(device,settings.appearance,static_cast<unsigned>(std::max(64,a.previewWidth)),
            static_cast<unsigned>(std::max(64,a.previewHeight)),a.previewRotation,a.previewStatus);
        a.previewTexture=static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(image));
    }
    void updateAppearance() {
        auto& a=ui.appearance;const bool active=ui.menu && ui.page==13;
        if(ui.preview) {
            if(active && !a.catalog) {
                auto sample=std::make_shared<AppearanceCatalog>();sample->status=AppearanceStatus::Ready;sample->revision=1;
                const char* names[]={"Cape","Mask","Wings","Head","Body","Hands","Feet"};
                for(int slot=0;slot<7;++slot) for(int i=0;i<80;++i) {
                    const auto name=std::string(names[slot])+" "+std::to_string(i+1);
                    sample->items.push_back({static_cast<std::uint32_t>(10000+slot*100+i),slot,i%3-1,name,"",tradeFold(name)});
                }
                a.catalog=sample;a.dirty=true;a.gender=0;
            }
            a.applied=settings.appearance.enabled ? AppearanceApply::Applied:AppearanceApply::Off;a.reload=false;return;
        }
        if(!live) {a.catalog.reset();a.applied=settings.appearance.enabled ? AppearanceApply::Waiting:AppearanceApply::Off;return;}
        const double time=ImGui::GetTime();
        if((active || settings.appearance.enabled || lastAppearance.enabled) && (time>=nextAppearancePoll || lastAppearance!=settings.appearance)) {
            const auto gender=a.gender;
            a.applied=live->applyAppearance(settings.appearance,a.gender);
            if(gender!=a.gender) a.dirty=true;
            lastAppearance=settings.appearance;nextAppearancePoll=time+.1;
        }
        if(active && ui.sourceAvailable) a.catalog=live->appearanceCatalog(true,std::exchange(a.reload,false));
    }
    void updateTrade() {
        auto& t=ui.trade;
        const double time=now();t.clock=time;
        const bool active=ui.menu && ui.page==12;
        if(ui.preview) {
            if(active && t.snapshot.status!=TradeStatus::Ready) {
                TradeSnapshot sample;sample.status=TradeStatus::Ready;sample.character=1;sample.world=1;sample.generation=1;
                sample.jobs[0]="Vagrant";sample.jobs[1]="Mercenary";sample.jobs[2]="Acrobat";sample.jobs[3]="Assist";sample.jobs[4]="Magician";
                const char* names[]={"Свиток воскрешения","Аркан вулкана (7%)","Билет в Азрию (7 дней)","Свиток ОПТ","Погребальный ларец","Resurrection Scroll"};
                const std::uint32_t ids[]={22000,22001,22002,22003,22004,22005};
                for(int i=0;i<48;++i) sample.offers.push_back({ids[i%6],static_cast<std::uint32_t>(100+i%5),names[i%6],
                    i%2 ? "Фехто":"Merchant",i%2 ? "предлы в чат":"Scrolls & tickets",static_cast<std::uint64_t>(4000000+(i%11)*3000000),
                    1+i%37,1+i%4,i%3-1,i%5});
                t.replace(std::move(sample));t.updatedAt=time;
            }
            if(t.refresh) {t.refresh=false;t.updatedAt=time;t.actionError=false;}
            t.openNative=t.whisper=false;t.wasOpen=active;return;
        }
        if(!live || !ui.sourceAvailable) {
            t.replace({});t.loading=t.wasOpen=t.refresh=t.openNative=t.whisper=false;t.updatedAt=-1;t.requestedAt=0;return;
        }
        if(!active) {t.wasOpen=false;return;}
        if(!t.wasOpen) t.refresh=true;
        t.wasOpen=true;
        if(time>=t.nextPoll || t.refresh || t.openNative || t.whisper) {
            try {
                t.observe(live->tradeSnapshot(),time);
            } catch(...) {TradeSnapshot failed;failed.status=TradeStatus::Error;t.replace(std::move(failed));}
            t.nextPoll=time+.75;
        }
        if(t.snapshot.status==TradeStatus::Unavailable) {
            t.refresh=t.openNative=t.whisper=t.loading=t.actionError=false;t.requestedAt=0;
            return;
        }
        if(t.loading && time-t.requestedAt>=10) t.loading=false;
        if(std::exchange(t.refresh,false) && !t.loading && (t.requestedAt<=0 || time-t.requestedAt>=2)) {
            t.actionError=false;t.requestedGeneration=t.snapshot.generation;
            if(live->openTrade(true)) {t.loading=true;t.requestedAt=time;}
            else t.actionError=true;
        }
        if(std::exchange(t.openNative,false)) {
            t.actionError=!live->openTrade(false);
            if(!t.actionError) ui.menu=false;
        }
        if(std::exchange(t.whisper,false)) {
            t.actionError=t.loading || !t.hasSelection || !live->whisperTrade(t.selected);
            if(!t.actionError) ui.menu=false;
        }
    }
    void render() {
        source::setNativeGameTextInk(&nativeGameTextInk);
        source::setNativeGameSurfaceInk(&nativeGameSurfaceInk);
        gameSkin.select(settings.gameSkin);
        ui.gameSkinAvailable=gameSkin.available();ui.gameSkinMatched=gameSkin.matched()!=0;
        if(live) pollLive();
        if(lost || !window || !IsWindow(window)) return;
        ContextScope scope(context);
        LARGE_INTEGER now{}; QueryPerformanceCounter(&now);
        const double elapsed=std::max(0.,static_cast<double>(now.QuadPart-previous.QuadPart)/frequency.QuadPart);
        float dt=std::clamp(static_cast<float>(elapsed),.001f,.1f);
        previous=now;
        ui.respawnNowMs=GetTickCount64();
        if(ui.clearRespawns){ui.respawns.entries.clear();ui.clearRespawns=false;}
        ui.respawns.expire(ui.respawnNowMs,settings.bossesHideExpired);
        if(ui.preview) advancePreview(elapsed);
        prepareBoundary();
        ui.leashSurfaceReady=ui.preview || boundaryWorldReady;
        boundaryWorldReady=false;
        ui.lootFeed.advance(this->now());
        ui.liveCombat.update(this->now());
        if((live && (!ui.sourceAvailable || !farmSourceReady)) || (!live && checkpointCharacter)) ui.farm.rebaseClock(this->now());
        else ui.farm.advance(this->now());
        syncFarm(); saveActive();
        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        ImGui::GetIO().MouseDrawCursor=false;
        if(ui.menu) updater.menuOpened(settings.automaticUpdates,ui.preview,settings.language);
        updater.poll(ui.menu); ui.update=updater.status();
        icons.beginFrame();
        updateGiftNotification(ImGui::GetIO().DisplaySize);
        updateAppearancePreview();
        if(live) live->drainTouchNotices(ui.touchNotices);
        if(!ui.touchNotices.entries().empty()) ui.touchNotices.advance(GetTickCount64());
        drawUi(settings,ui,dt);
        ui.cameraStatus=ui.preview ? (settings.alternativeCamera ? CameraStatus::Waiting:CameraStatus::Off):
            live ? live->alternativeCamera(settings.alternativeCamera):(settings.alternativeCamera ? CameraStatus::Waiting:CameraStatus::Off);
        ui.quickCastUnavailable=live && !live->quickCast(settings.quickCast,settings.quickCast && !mouseOwned() ? window:nullptr);
        updateTrade();
        const bool darkGameSkin=skinUsesGoldLayout(settings.gameSkin) && gameSkin.available();
        const auto notice=darkGameSkin ?
            (settings.gameSkin==GameSkin::Mint ? 0xff8fe4c6u:0xffffcf69u):0u;
        const auto chat=live ? live->chatDisplay(settings.chatTimestamps,settings.contrastGuildChat,settings.guildChatColor,notice):
            ChatDisplayStatus{settings.chatTimestamps ? ChatTimestampStatus::Waiting:ChatTimestampStatus::Off,
                settings.contrastGuildChat ? ChatTimestampStatus::Waiting:ChatTimestampStatus::Off};
        if(live)live->gameLayout(darkGameSkin,device,gameSkin.resources(),settings.gameSkin==GameSkin::Original && gameSkin.available());
        gameSkin.nativeChatSend(source::nativeChatSendActive());
        ui.chatTimestampStatus=ui.preview ? (settings.chatTimestamps ? ChatTimestampStatus::Active:ChatTimestampStatus::Off):chat.timestamps;
        ui.guildChatStatus=chat.guildColor;
        ui.personalItemFrameStatus=live ? live->personalItemFrame(settings.personalItemFrame,darkGameSkin):
            settings.personalItemFrame ? PersonalItemFrameStatus::Waiting:PersonalItemFrameStatus::Off;
        updateAppearance();
        updateShopVisits();
        if(ui.checkUpdates) { ui.checkUpdates=false; updater.check(); }
        if(ui.installUpdate || ui.rollbackUpdate) {
            const bool rollback=ui.rollbackUpdate; ui.installUpdate=ui.rollbackUpdate=false;
            dirty=true; save(); saveActive(true);
            if(!ui.saveError && !ui.checkpointError && !ui.historyError) {
                if(rollback) updater.rollback(settings.language); else updater.install(settings.language);
            }
        }
        if(ui.exitForUpdate) {
            ui.exitForUpdate=false; dirty=true; save(); saveActive(true);
            if(!ui.saveError && !ui.checkpointError && !ui.historyError) PostMessageW(window,WM_CLOSE,0,0);
        }
        if(ui.sessionCommand) { const auto command=ui.sessionCommand; ui.sessionCommand=0; control(command); }
        if(ui.retryHistory) { ui.retryHistory=false; saveFarmHistory(); }
        if(ui.retryCheckpoint) {
            ui.retryCheckpoint=false;
            if(!checkpointLoaded && checkpointCharacter) bindCharacter(checkpointCharacter,this->now());
            saveActive(true);
        }
        if(ui.changed) {
            if(live) live->hideLootNotifications(settings.hideLootNotifications);
            dirty=true; edited=GetTickCount64(); ui.changed=false;
        }
        if(ui.saveSettingsNow) { ui.saveSettingsNow=false; dirty=true; save(); }
        else if(dirty && GetTickCount64()-edited>350) save();
        POINT p{}; GetCursorPos(&p); ScreenToClient(window,&p);
        RECT client{}; GetClientRect(window,&client);
        const bool custom=settings.cursor && mouseOwned() && PtInRect(&client,p);
        cursor(custom);
        if(custom) drawCursor(layout(ImGui::GetIO().DisplaySize.x,ImGui::GetIO().DisplaySize.y,settings.scale).scale);
        ImGui::Render();
        // Backend preserves state blocks and transforms. Explicitly preserve surfaces
        // too, and skip rendering if their state cannot be captured reliably.
        IDirect3DSurface9* target=nullptr;
        IDirect3DSurface9* depth=nullptr;
        if(FAILED(device->GetRenderTarget(0,&target))) return;
        const HRESULT depthResult=device->GetDepthStencilSurface(&depth);
        if(SUCCEEDED(depthResult) || depthResult==D3DERR_NOTFOUND) {
            if(ui.preview && settings.leash.enabled && settings.leash.worldBoundary &&
               (!settings.leash.warningOnly || summarize(ui.leash,settings.leash.radius).remaining<=settings.leash.warning))
                drawWorldBoundary(device,boundaryMesh,ui.leashProjection,surfaceStyle(),false);
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            device->SetRenderTarget(0,target);
            device->SetDepthStencilSurface(depth);
        }
        if(depth) depth->Release();
        target->Release();
    }
    void close() {
        ui.menu=false; ui.placement.cancel();
        cursor(false); save();
    }
    static LRESULT CALLBACK windowProc(HWND hwnd,UINT msg,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR data) {
        auto* self=reinterpret_cast<Runtime*>(data);
        if(msg==WM_CLOSE && self->live) {self->live->clearAppearancePreview();self->ui.appearance.previewTexture=0;}
        if(msg==WM_NCDESTROY) {
            self->cursor(false);
            RemoveWindowSubclass(hwnd,windowProc,id);
            self->subclassed=false; self->window=nullptr;
            return DefSubclassProc(hwnd,msg,w,l);
        }
        bool down=msg==WM_KEYDOWN || msg==WM_SYSKEYDOWN;
        bool up=msg==WM_KEYUP || msg==WM_SYSKEYUP;
        if((down || up) && w==VK_F10) {
            if(up) self->hotkeyHeld=false;
            else if(!(l&(1LL<<30)) && !self->hotkeyHeld) {
                self->hotkeyHeld=true;
                if(self->ui.placement.active()) { self->ui.placement.cancel(); self->ui.menu=true; }
                else if(self->ui.menu) self->close();
                else {
                    self->ui.menu=true;
                    self->ui.menuWasOpen=false;
                    if(GetCapture()==hwnd) ReleaseCapture();
                }
            }
            return 0;
        }
        // F10 must not enter the native window menu, including on key release.
        if(msg==WM_SYSCOMMAND && (w&0xFFF0)==SC_KEYMENU && (l==VK_F10 || l==0)) return 0;
        if(up && w==VK_ESCAPE && self->escapeHeld) { self->escapeHeld=false; return 0; }
        if(down && w==VK_ESCAPE && self->escapeHeld) return 0;
        if(down && w==VK_ESCAPE && (self->ui.menu || self->ui.placement.active())) {
            ContextScope scope(self->context);
            if(!ImGui::IsPopupOpen(nullptr,ImGuiPopupFlags_AnyPopupId)) {
                self->escapeHeld=true;
                if(self->ui.placement.active()) {
                    self->ui.placement.apply(self->settings,self->ui.damageReduction,self->ui.stackTolerance);
                    self->dirty=true;
                    self->save();
                    self->ui.menu=true;
                } else self->close();
                return 0;
            }
        }
        if(msg==WM_KILLFOCUS || (msg==WM_ACTIVATEAPP && !w)) {
            self->cursor(false);
            self->hotkeyHeld=false; self->escapeHeld=false;
            self->forwarded.fill(false);
            self->movementKeys.reset();
            self->mouseOwnership.reset(); self->ui.overlayMouseCapture=false;
        }
        if(msg==WM_CAPTURECHANGED && reinterpret_cast<HWND>(l)!=hwnd) {
            self->mouseOwnership.reset(); self->ui.overlayMouseCapture=false;
        }
        bool mouse=(msg>=WM_MOUSEFIRST && msg<=WM_MOUSELAST) || msg==WM_INPUT;
        bool takeMouse=self->mouseOwned(msg==WM_MOUSEWHEEL || msg==WM_MOUSEHWHEEL);
        unsigned mouseButton=0;
        bool mouseDown=false,mouseUp=false;
        switch(msg) {
            case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: mouseButton=1; mouseDown=true; break;
            case WM_RBUTTONDOWN: case WM_RBUTTONDBLCLK: mouseButton=2; mouseDown=true; break;
            case WM_MBUTTONDOWN: case WM_MBUTTONDBLCLK: mouseButton=4; mouseDown=true; break;
            case WM_XBUTTONDOWN: case WM_XBUTTONDBLCLK: mouseButton=GET_XBUTTON_WPARAM(w)==XBUTTON1 ? 8 : 16; mouseDown=true; break;
            case WM_LBUTTONUP: mouseButton=1; mouseUp=true; break;
            case WM_RBUTTONUP: mouseButton=2; mouseUp=true; break;
            case WM_MBUTTONUP: mouseButton=4; mouseUp=true; break;
            case WM_XBUTTONUP: mouseButton=GET_XBUTTON_WPARAM(w)==XBUTTON1 ? 8 : 16; mouseUp=true; break;
        }
        if(mouseDown) takeMouse=self->mouseOwnership.press(mouseButton,takeMouse);
        if(mouseUp) takeMouse=self->mouseOwnership.release(mouseButton);
        self->ui.overlayMouseCapture=self->mouseOwnership.captured();
        bool takeKeyboard=self->foreground() && (self->ui.menu || self->ui.placement.active());
        {
            ContextScope scope(self->context);
            if(down && MovementKeys::contains(static_cast<unsigned>(w)))
                takeKeyboard=self->movementKeys.press(static_cast<unsigned>(w),takeKeyboard && ImGui::GetIO().WantTextInput);
            if(up && MovementKeys::contains(static_cast<unsigned>(w)))
                takeKeyboard=self->movementKeys.release(static_cast<unsigned>(w));
            // Observe pointer motion without consuming passive game movement.
            // Otherwise Win32 tracking can leave the private UI cursor stale
            // after it exits a clickable overlay control.
            if(!mouse || takeMouse || msg==WM_MOUSEMOVE || msg==WM_MOUSELEAVE)
                ImGui_ImplWin32_WndProcHandler(hwnd,msg,w,l);
        }
        if(msg==WM_SETCURSOR && LOWORD(l)==HTCLIENT && self->settings.cursor && takeMouse) {
            self->cursor(true); return TRUE;
        }
        if(up && w<256) {
            bool forwarded=self->forwarded[w]; self->forwarded[w]=false;
            if(takeKeyboard && !forwarded) return 0;
        }
        if(mouse && takeMouse) {
            if(msg==WM_INPUT) return DefWindowProcW(hwnd,msg,w,l);
            return 0;
        }
        if(takeKeyboard && (down || msg==WM_CHAR || msg==WM_SYSCHAR || msg==WM_UNICHAR)) return 0;
        if(down && w<256) self->forwarded[w]=true;
        return DefSubclassProc(hwnd,msg,w,l);
    }
};
std::unique_ptr<Runtime> runtime;
}
bool worldBoundaryWanted() noexcept {return runtime && runtime->onThread() && runtime->wantsBoundary();}
bool visitedShopTintWanted() noexcept {
    return runtime && runtime->onThread() && runtime->settings.markViewedShops && runtime->shopVisits.tintWanted();
}
bool isVisitedShopDraw(const source::ShopDrawOrigin& origin) noexcept {
    return visitedShopTintWanted() && runtime->live && runtime->live->viewedShopDraw(runtime->shopVisits,origin);
}
bool gameSkinWanted() noexcept {return runtime && runtime->onThread() && runtime->gameSkin.wanted();}
bool nativeGamePanelBounds(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds,NativeItemGrids* grids) noexcept {
    return runtime && runtime->onThread() && source::nativeGamePanelBounds(texture,bounds,grids);
}
bool nativeGameMessageBounds(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds) noexcept {
    return runtime && runtime->onThread() && source::nativeGameMessageBounds(texture,bounds);
}
bool nativeGameFocusedEdit(IDirect3DBaseTexture9* texture,std::array<float,4>& bounds) noexcept {
    return runtime && runtime->onThread() && source::nativeGameFocusedEdit(texture,bounds);
}
bool nativeGameActionOrigin(std::array<float,2>& origin) noexcept {
    return runtime && runtime->onThread() && source::nativeGameActionOrigin(origin);
}
bool nativeGameSurface(IDirect3DDevice9* device,NativeSkinSurface& surface) noexcept {
    return runtime && runtime->onThread() && source::nativeGameSurface(device,surface);
}
bool nativeGameHotkeyText(IDirect3DDevice9* device) noexcept {
    return runtime && runtime->onThread() && source::nativeGameHotkeyText(device);
}
unsigned nativeGameTextInk(IDirect3DDevice9* device,int x,int y,unsigned color,const char* text) noexcept {
    return runtime && runtime->onThread() ? runtime->gameSkin.textInk(device,x,y,color,text):color;
}
bool nativeGamePenyaText(IDirect3DDevice9* device) noexcept {
    return runtime && runtime->onThread() && source::nativeGamePenyaText(device);
}
bool nativeGameMessageText(IDirect3DDevice9* device,std::array<float,4>& box) noexcept {
    return runtime && runtime->onThread() && source::nativeGameMessageText(device,box);
}
bool nativeGameTextPanel(IDirect3DDevice9* device,NativeSkinTextPanel& panel) noexcept {
    return runtime && runtime->onThread() && source::nativeGameTextPanel(device,panel);
}
bool nativeGameActionButton(IDirect3DBaseTexture9* texture) noexcept {
    return runtime && runtime->onThread() && source::nativeGameActionButton(texture);
}
void applyNativeGameSkin(IDirect3DDevice9* device,GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) noexcept {
    if(!runtime || !runtime->onThread())return;
    try{runtime->gameSkin.begin(device,state,vertices,count,stride);}catch(...){}
}
void nativeGameSurfaceInk(IDirect3DDevice9*,NativeSkinSurface& surface) noexcept {
    if(runtime && runtime->onThread())runtime->gameSkin.surfaceInk(surface);
}
bool renderNativeWorldBoundary(IDirect3DDevice9* device,const D3DMATRIX& projection) noexcept {
    if(!runtime || !runtime->onThread())return false;
    try{return runtime->worldSurface(device,projection);}catch(...){return false;}
}
}
using namespace ftools;
HRESULT __cdecl FTools_Initialize(const FToolsInit* init) {
    if(!init || init->size!=sizeof(FToolsInit) || init->abiVersion!=FTOOLS_ABI_VERSION ||
       !init->window || !IsWindow(init->window) || !init->device ||
       GetWindowThreadProcessId(init->window,nullptr)!=GetCurrentThreadId()) return E_INVALIDARG;
    if(runtime) return HRESULT_FROM_WIN32(ERROR_ALREADY_INITIALIZED);
    try {
        auto candidate=std::make_unique<Runtime>();
        if(!candidate->initialize(*init)) return E_FAIL;
        runtime=std::move(candidate);
        return S_OK;
    } catch(...) { return E_FAIL; }
}
void __cdecl FTools_Render() {
    if(runtime && runtime->onThread()) {
        try { runtime->render(); } catch(...) { runtime->cursor(false); }
    }
}
void __cdecl FTools_BeforeReset() {
    if(runtime && runtime->onThread()) {
        ContextScope scope(runtime->context);
        runtime->cursor(false); runtime->lost=true;
        runtime->gameSkin.reset();
        if(runtime->live)runtime->live->clearAppearancePreview();runtime->ui.appearance.previewTexture=0;
        ImGui_ImplDX9_InvalidateDeviceObjects();
    }
}
void __cdecl FTools_AfterReset() {
    if(runtime && runtime->onThread()) {
        runtime->lost=false;
        QueryPerformanceCounter(&runtime->previous);
    }
}
HRESULT __cdecl FTools_SubmitSnapshot(const FToolsSnapshot* s) {
    if(!runtime || !runtime->onThread()) return E_UNEXPECTED;
    if(runtime->ui.preview || runtime->live || runtime->checkpointCharacter) return E_ACCESSDENIED;
    if(!validSnapshot(s)) return E_INVALIDARG;
    constexpr auto legacyFields=FTOOLS_HAS_DAMAGE|FTOOLS_HAS_EXPERIENCE|FTOOLS_HAS_PENYA|FTOOLS_HAS_HITS|
        FTOOLS_HAS_CRITICALS|FTOOLS_HAS_PROGRESS|FTOOLS_HAS_XP_PERCENT;
    const FToolsTelemetry data{sizeof(FToolsTelemetry),FTOOLS_ABI_VERSION,*s,0,-1,0,legacyFields};
    return runtime->submit(data) ? S_OK : E_INVALIDARG;
}
HRESULT __cdecl FTools_SubmitTelemetry(const FToolsTelemetry* data) {
    if(!runtime || !runtime->onThread()) return E_UNEXPECTED;
    if(runtime->ui.preview || runtime->live || runtime->checkpointCharacter) return E_ACCESSDENIED;
    if(!data || data->size!=sizeof *data || data->abiVersion!=FTOOLS_ABI_VERSION || !validSnapshot(&data->snapshot) ||
       !std::isfinite(data->experienceToNextLevel) || (data->experienceToNextLevel<0 && data->experienceToNextLevel!=-1) ||
       (data->capabilities & ~FTOOLS_TELEMETRY_CAPABILITIES)) return E_INVALIDARG;
    return runtime->submit(*data) ? S_OK : E_INVALIDARG;
}
HRESULT __cdecl FTools_SubmitGameplay(const FToolsGameplayTelemetry* data) {
    if(!runtime || !runtime->onThread()) return E_UNEXPECTED;
    if(runtime->ui.preview || runtime->live || runtime->checkpointCharacter) return E_ACCESSDENIED;
    if(!validGameplay(data)) return E_INVALIDARG;
    return runtime->submit(data->base,data) ? S_OK : E_INVALIDARG;
}
HRESULT __cdecl FTools_ConnectSource(const FToolsSourceOptions* options) {
    if(!runtime || !runtime->onThread()) return E_UNEXPECTED;
    if(!options || options->size!=sizeof *options || options->abiVersion!=FTOOLS_ABI_VERSION ||
       !options->processId || (options->flags&~FTOOLS_SOURCE_EVENTS)) return E_INVALIDARG;
    try { return runtime->connectSource(*options); } catch(...) { return E_FAIL; }
}
void __cdecl FTools_DisconnectSource() {
    if(runtime && runtime->onThread()) runtime->disconnectSource();
}
HRESULT __cdecl FTools_ControlSession(uint32_t command) {
    if(!runtime || !runtime->onThread()) return E_UNEXPECTED;
    return runtime->control(command);
}
uint32_t __cdecl FTools_GetState() {
    if(!runtime || !runtime->onThread()) return 0;
    return (runtime->ui.menu ? FTOOLS_STATE_MENU : 0) |
        (runtime->mouseOwned() ? FTOOLS_STATE_INTERACTIVE : 0) |
        (runtime->ui.preview ? FTOOLS_STATE_PREVIEW : 0) |
        (runtime->ui.hasData ? FTOOLS_STATE_DATA : 0) |
        (runtime->ui.farm.phase()==FarmPhase::Running ? FTOOLS_STATE_FARM_RUNNING : 0) |
        (runtime->ui.farm.phase()==FarmPhase::Paused ? FTOOLS_STATE_FARM_PAUSED : 0) |
        (runtime->live && runtime->liveStatus==source::Status::Ok ? FTOOLS_STATE_SOURCE_CONNECTED : 0) |
        (runtime->ui.sourceState==SourceState::Error || runtime->ui.sourceState==SourceState::Unsupported ? FTOOLS_STATE_SOURCE_ERROR : 0);
}
void __cdecl FTools_Shutdown() {
    if(runtime && runtime->onThread()) {
        runtime.reset();
        source::flushOptionStatistics(std::chrono::seconds(1));
    }
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        return ftools::startModLoader(module) ? TRUE : FALSE;
    }
    return TRUE;
}
