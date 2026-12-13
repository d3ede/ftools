#include "client_source.hpp"
#include "camera_native.hpp"
#include "quick_cast_native.hpp"
#include "source_core.hpp"
#include "event_tap.hpp"
#include "trade_native.hpp"
#include "appearance_native.hpp"
#include "appearance_inventory.hpp"
#include "appearance_model.hpp"
#include "chat_timestamps_native.hpp"
#include "game_skin_layout_native.hpp"
#include "personal_item_frame_native.hpp"
#include <chrono>
#include <windows.h>
#include <tlhelp32.h>

namespace ftools::source {
namespace {
struct Handle {
    HANDLE value = nullptr;
    ~Handle() { if(value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
}
struct Reader::Impl final : Memory {
    Handle process;
    std::uint32_t pid = 0;
    ClientLayout layout;
    Mode mode = Mode::ReadOnly;
    bool tapping = false;
    ProgressTracker progress;
    EventTotals events;
    std::uint64_t namesGeneration = 0;
    std::array<std::array<char, 128>, 128> names{};
    LeashTracker leash;
    std::uint32_t leashPlayer=0,leashCharacter=0,leashWorld=0;
    double leashPoll=-1;
    double leashScan=-1;
    double leashSourceMissing=-1;
    bool leashEnabled=false;
    AppearanceModel appearanceModel;
    std::shared_ptr<AppearanceCatalog> appearance;
    std::uint32_t appearanceTable=0;
    mutable TradeSnapshot tradeCache;
    mutable std::uint32_t tradeCacheWindow=0;
    mutable bool tradeCached=false;
    bool read(std::uint32_t address, std::span<std::byte> output) const noexcept override {
        if(!process.value || output.empty() || output.size() > 65536 || address < 0x10000 ||
           std::uint64_t(address) + output.size() > 0x100000000ull) return false;
        SIZE_T count = 0;
        return ReadProcessMemory(process.value, reinterpret_cast<void*>(address), output.data(), output.size(), &count) && count == output.size();
    }
    ~Impl() override {
        appearanceModel.clear();
        if(tapping) {
            stopNativeCamera();
            stopNativeQuickCast();
            stopNativeChatTimestamps();
            stopNativeGameLayout();
            stopNativePersonalItemFrame();
            stopNativeAppearance();
            stopEventTap();
        }
    }
};
Reader::Reader() = default;
Reader::~Reader() = default;
void Reader::disconnect() { impl_.reset(); }
void Reader::hideLootNotifications(bool hidden) noexcept {
    if(impl_ && impl_->tapping) setLootNotificationsHidden(hidden);
}
ChatDisplayStatus Reader::chatDisplay(bool timestamps,bool guildColor,int preset,std::uint32_t notice) noexcept {
    if(!impl_ || !impl_->tapping)return {timestamps ? ChatTimestampStatus::Waiting:ChatTimestampStatus::Off,
        guildColor ? ChatTimestampStatus::Waiting:ChatTimestampStatus::Off};
    return updateNativeChatDisplay(impl_->layout,timestamps,guildColor,preset,notice);
}
bool Reader::gameLayout(bool gold,IDirect3DDevice9* device,const std::filesystem::path& resources,bool original) noexcept {
    return impl_ && impl_->tapping && updateNativeGameLayout(impl_->layout,gold,device,resources,original);
}
PersonalItemFrameStatus Reader::personalItemFrame(bool enabled,bool preserveCounters) noexcept {
    if(!impl_ || !impl_->tapping)return enabled ? PersonalItemFrameStatus::Waiting:PersonalItemFrameStatus::Off;
    return updateNativePersonalItemFrame(impl_->layout,enabled,preserveCounters);
}
CameraStatus Reader::alternativeCamera(bool enabled) noexcept {
    if(!impl_ || !impl_->tapping)return enabled ? CameraStatus::Waiting:CameraStatus::Off;
    return updateNativeCamera(impl_->layout,enabled);
}
bool Reader::quickCast(bool enabled,HWND window) noexcept {
    return !impl_ || !impl_->tapping || updateNativeQuickCast(impl_->layout,enabled,window);
}
OnlineGift Reader::onlineGift() const noexcept {
    return impl_ && impl_->tapping ? readOnlineGift(*impl_,impl_->layout) : OnlineGift{};
}
bool Reader::shopTrackingAvailable() const noexcept {
    return impl_ && impl_->tapping && impl_->layout.shops.boards;
}
std::shared_ptr<const AppearanceCatalog> Reader::appearanceCatalog(bool advance,bool reload) {
    if(!impl_) return {};
    auto& s=*impl_;
    if(reload || !s.appearance) {s.appearance=std::make_shared<AppearanceCatalog>();s.appearanceTable=0;}
    auto& catalog=*s.appearance;
    if(!advance || catalog.status==AppearanceStatus::Ready || catalog.status==AppearanceStatus::Error) return s.appearance;
    auto read=[&]<class T>(std::uint32_t ptr,T& value){return s.read(ptr,std::as_writable_bytes(std::span(&value,1)));};
    std::uint32_t table=0,count=0;
    if(!read(s.layout.items,table) || !read(s.layout.itemCount,count) || table<0x10000 || !count || count>1000000 ||
       std::uint64_t(table)+count*4ull>UINT32_MAX || (s.appearanceTable && (table!=s.appearanceTable || count!=catalog.total))) {
        catalog.status=AppearanceStatus::Error;++catalog.revision;return s.appearance;
    }
    s.appearanceTable=table;catalog.total=count;catalog.status=AppearanceStatus::Loading;
    const auto start=std::chrono::steady_clock::now();
    for(unsigned n=0;n<256 && catalog.scanned<count;++n) {
        const auto id=catalog.scanned++;std::uint32_t property=0;
        if(!read(table+id*4,property)) {catalog.status=AppearanceStatus::Error;break;}
        if(property) {
            AppearanceItem item;
            if(readAppearanceItem(s,s.layout,id,item)) {
                if(catalog.items.size()==AppearanceLimit) {catalog.status=AppearanceStatus::Error;break;}
                catalog.items.push_back(std::move(item));
            }
        }
        if(std::chrono::steady_clock::now()-start>std::chrono::milliseconds(2)) break;
    }
    if(catalog.scanned==count && catalog.status!=AppearanceStatus::Error) {
        std::ranges::sort(catalog.items,[](const auto& a,const auto& b){return a.folded==b.folded ? a.id<b.id:a.folded<b.folded;});
        catalog.status=AppearanceStatus::Ready;
    }
    ++catalog.revision;return s.appearance;
}
IDirect3DTexture9* Reader::appearancePreview(IDirect3DDevice9* device,const AppearanceOptions& options,unsigned width,unsigned height,float rotation,AppearancePreviewStatus& status) {
    if(!impl_ || !impl_->tapping) {status=AppearancePreviewStatus::Unsupported;return nullptr;}
    return impl_->appearanceModel.render(*impl_,impl_->layout,device,options,width,height,rotation,status);
}
void Reader::clearAppearancePreview() noexcept {if(impl_) impl_->appearanceModel.clear();}
AppearanceApply Reader::applyAppearance(const AppearanceOptions& options,int& gender) {
    if(!impl_ || !impl_->tapping) {gender=-1;return options.enabled ? AppearanceApply::Unsupported:AppearanceApply::Off;}
    auto status=updateNativeAppearance(*impl_,impl_->layout,options,gender);
    if(gender<0) {std::uint32_t player=0;std::uint8_t sex=0;
        if(AppearanceInventory::get(*impl_,impl_->layout.player,player) && player>=0x10000 && player<UINT32_MAX-0x69d &&
           AppearanceInventory::get(*impl_,player+0x69c,sex)) gender=sex ? 1:0;
    }
    return status;
}
TradeSnapshot Reader::tradeSnapshot() const {
    if(!impl_ || !impl_->tapping) return {};
    const auto before=tradeGeneration();
    auto& state=*impl_;
    auto read=[&]<class T>(std::uint32_t address,T& value){return state.read(address,std::as_writable_bytes(std::span(&value,1)));};
    std::uint32_t player=0,character=0,world=0,flags=0,type=0;
    const auto window=tradeWindow(state,state.layout);
    if(state.tradeCached && state.tradeCache.generation==before && state.tradeCacheWindow==window &&
       read(state.layout.player,player) && player>=0x10000 && player<=UINT32_MAX-0x324 &&
       read(player+4,flags) && !(flags&1) && read(player+0x170,type) && type==5 &&
       read(player+0x320,character) && character==state.tradeCache.character &&
       read(player+0x16c,world) && world==state.tradeCache.world) return state.tradeCache;
    auto result=readTrade(*impl_,impl_->layout);
    result.generation=tradeGeneration();
    if(before!=result.generation) {result.offers.clear();result.status=TradeStatus::Error;}
    state.tradeCached=result.status==TradeStatus::Ready;
    if(state.tradeCached) {state.tradeCache=result;state.tradeCacheWindow=window;}
    return result;
}
TradeTooltip Reader::tradeTooltip(const TradeOffer& offer,std::size_t index,std::uint64_t generation) const {
    if(!impl_ || !impl_->tapping || generation!=tradeGeneration() || !impl_->tradeCached ||
       impl_->tradeCache.generation!=generation || index>=impl_->tradeCache.offers.size() ||
       impl_->tradeCache.offers[index]!=offer) return {};
    auto result=buildTradeTooltip(*impl_,impl_->layout,offer,index);
    return generation==tradeGeneration() ? result:TradeTooltip{};
}
bool Reader::openTrade(bool refresh) {
    if(!impl_ || !impl_->tapping || !impl_->layout.trade.vtable) return false;
    auto& state=*impl_;RawSample raw;
    if(readRaw(state,state.layout,raw)!=Status::Ok) return false;
    const auto& binding=state.layout.trade;
    auto window=tradeWindow(state,state.layout);
    const bool existed=window!=0;
    using Open=void* (__thiscall*)(void*,std::uint32_t);
    auto* created=existed && refresh ? reinterpret_cast<void*>(window):
        reinterpret_cast<Open>(binding.open)(reinterpret_cast<void*>(binding.manager),0x3bd);
    window=tradeWindow(state,state.layout);
    if(!window || created!=reinterpret_cast<void*>(window)) return false;
    if(refresh && existed) {
        using Notify=std::uint32_t (__thiscall*)(void*,std::uint32_t,std::uint32_t,void*);
        reinterpret_cast<Notify>(binding.notify)(created,6,0x23a,nullptr);
    }
    // The normal client owns the receiver. Keep a newly created receiver out of
    // the way while using FTools; preserve an already open game search window.
    if(!existed && refresh) *reinterpret_cast<std::uint8_t*>(window+0x34)=0;
    else if(!refresh) *reinterpret_cast<std::uint8_t*>(window+0x34)=1;
    return true;
}
bool Reader::whisperTrade(const TradeOffer& offer) {
    if(!impl_ || !impl_->tapping || !impl_->layout.trade.vtable) return false;
    const auto snapshot=tradeSnapshot();
    if(snapshot.status!=TradeStatus::Ready || std::ranges::find(snapshot.offers,offer)==snapshot.offers.end()) return false;
    // Re-resolve the original CString only for the duration of the native call.
    auto& state=*impl_;const auto& binding=state.layout.trade;
    const auto window=tradeWindow(state,state.layout);if(!window) return false;
    std::array<std::uint32_t,2> list{};
    if(!state.read(window+binding.offers,std::as_writable_bytes(std::span(&list,1))) || list[1]<list[0] ||
       (list[1]-list[0])%16 || (list[1]-list[0])/16>TradeLimit) return false;
    for(std::size_t i=0;i<snapshot.offers.size();++i) if(snapshot.offers[i]==offer) {
        std::array<std::uint32_t,4> row{};
        if(!state.read(list[0]+static_cast<std::uint32_t>(i)*16,std::as_writable_bytes(std::span(&row,1))) || row[1]!=offer.sellerId) return false;
        using Whisper=void* (__thiscall*)(void*,const char*);
        auto manager=reinterpret_cast<void*>(binding.manager);auto name=reinterpret_cast<const char*>(row[2]);
        if(!reinterpret_cast<Whisper>(binding.findWhisper)(manager,name))
            return reinterpret_cast<Whisper>(binding.createWhisper)(manager,name)!=nullptr;
        return true;
    }
    return false;
}
ShopBrowse Reader::shopBrowse() const noexcept {
    return shopTrackingAvailable() ? readShopBrowse(*impl_,impl_->layout) : ShopBrowse{};
}
void Reader::captureShopClosures(bool active) noexcept {
    if(impl_ && impl_->tapping && impl_->layout.shops.closeHandler) setShopClosureCapture(active);
}
void Reader::applyShopClosures(ShopVisits& visits) noexcept {
    if(impl_ && impl_->tapping && impl_->layout.shops.closeHandler) drainShopClosures(visits);
}
bool Reader::viewedShopDraw(const ShopVisits& visits,const ShopDrawOrigin& origin) const noexcept {
    if(!shopTrackingAvailable() || !visits.tintWanted()) return false;
    const auto board=shopBoardForDraw(*impl_,impl_->layout.shops,origin);
    return board && visits.contains(readShopBoard(*impl_,board,&visits));
}
bool Reader::pollLeash(LeashFrame& output,const LeashOptions& options,bool clear) {
    output={};
    if(!impl_ || !impl_->tapping) return false;
    auto& state=*impl_;
    if(!options.enabled) {
        if(state.leashEnabled) {setLeashCapture(false);state.leashEnabled=false;state.leash.clear();state.leashPoll=-1;}
        return false;
    }
    if(!state.leashEnabled) {setLeashCapture(true);state.leashEnabled=true;}
    const double now=GetTickCount64()/1000.;
    if(clear) {state.leash.clear();state.leashPoll=-1;setLeashCapture(false);setLeashCapture(true);}
    if(state.leashPoll>=0 && now-state.leashPoll<.1) {output=state.leash.frame();return output.available;}
    state.leashPoll=now;
    auto read=[&]<class T>(std::uint32_t ptr,T& value){return state.read(ptr,std::as_writable_bytes(std::span(&value,1)));};
    std::uint32_t self=0,id=0,character=0,world=0,type=0,flags=0;
    std::array<float,3> position{};
    const bool ready=read(state.layout.player,self) && self && read(self+4,flags) && !(flags&1) &&
        read(self+0x170,type) && type==5 && read(self+0x2d4,id) && id &&
        read(self+0x320,character) && character && read(self+0x16c,world) && world && read(self+0x160,position) &&
        std::isfinite(position[1]) && valid(LeashPoint{position[0],position[2]});
    if(!ready) {
        if(state.leashSourceMissing<0) state.leashSourceMissing=now;
        if(now-state.leashSourceMissing>=2) state.leash.clear();
        state.leash.frame().positionGap=true;output=state.leash.frame();output.incomplete=true;return output.available;
    }
    if(id!=state.leashPlayer || character!=state.leashCharacter || world!=state.leashWorld) {
        state.leash.clear();state.leashPlayer=id;state.leashCharacter=character;state.leashWorld=world;
    }
    std::array<LeashContact,256> contacts{};std::size_t count=0;
    if(!drainLeashContacts(contacts,count)) state.leash.frame().incomplete=true;
    for(std::size_t i=0;i<count;++i) {
        const auto& contact=contacts[i];
        if(contact.character!=character || contact.world!=world) continue;
        if(contact.dead) state.leash.remove(contact.id);
        else if(contact.incoming) state.leash.encounter(contact.id,contact.pointer,contact.point,contact.time,true);
        else {
            std::uint32_t destination=0;
            if(read(contact.pointer+0x340,destination) && destination==id)state.leash.allow(contact.id);
            if(contact.damaging)state.leash.hit(contact.id,contact.pointer,contact.point,contact.time,options.followHits);
            else state.leash.encounter(contact.id,contact.pointer,contact.point,contact.time);
        }
    }
    state.leash.expire(now,options.retention);
    auto& frame=state.leash.frame();frame.player={position[0],position[2]};frame.height=position[1];frame.available=true;
    std::array<std::uint32_t,6> worldInfo{};frame.world={};
    if(read(world,worldInfo)) {
        TerrainWorld candidate{worldInfo[0],worldInfo[1],worldInfo[2],worldInfo[5]};
        if(candidate.valid())frame.world=candidate;
    }
    std::array<float,16> transform{};frame.facingKnown=false;
    if(read(self+0xe4,transform)) {
        // The character model faces local -Z; +Z points behind it.
        const LeashPoint forward{-transform[8],-transform[10]};const float length=std::hypot(forward.x,forward.z);
        if(valid(forward) && length>.001f && length<100) {frame.facing={forward.x/length,forward.z/length};frame.facingKnown=true;}
    }
    using Lookup=int (__thiscall*)(void*,std::uint32_t,void**);
    auto lookup=reinterpret_cast<Lookup>(state.layout.lookup);
    // Supplement events with explicit native attack destinations. Following pets
    // and ordinary nearby NPCs are excluded: a matching attack command is required.
    if(state.leashScan<0 || now-state.leashScan>=.5) {
        state.leashScan=now;std::array<std::uint32_t,2> registry{};
        if(read(state.layout.objects,registry) && registry[0]>=0x10000 && registry[1]<=8192) {
            std::uint32_t node=0;
            if(read(registry[0],node))for(std::uint32_t visited=0;visited<registry[1] && node!=registry[0];++visited) {
                std::array<std::uint32_t,4> row{};if(!read(node,row)){frame.incomplete=true;break;}node=row[0];
                const auto ptr=row[3];std::uint32_t command=0,target=0;
                if(!row[2] || ptr<0x10000 || !read(ptr+0x1180,command) || (command!=1 && command!=3 && command!=4 && command!=5) ||
                   !read(ptr+(command==5?0x1188:0x1184),target) || target!=id)continue;
                std::uint32_t kind=0,deleted=0,actorId=0,actorWorld=0,playerMarker=0;std::int32_t hp=0;std::array<float,3> actorPosition{};
                if(!read(ptr+0x170,kind) || kind!=5 || !read(ptr+4,deleted) || (deleted&1) || !read(ptr+0x2d4,actorId) || actorId!=row[2] ||
                   !read(ptr+0x31c,playerMarker) || playerMarker || !read(ptr+0x16c,actorWorld) || actorWorld!=world ||
                   !read(ptr+0x67c,hp) || hp<=0 || !read(ptr+0x160,actorPosition) || !std::isfinite(actorPosition[1]) || !valid(LeashPoint{actorPosition[0],actorPosition[2]}))continue;
                std::uint32_t pursuit=0;if(read(ptr+0x340,pursuit) && pursuit==id)state.leash.allow(actorId);
                state.leash.encounter(actorId,ptr,{actorPosition[0],actorPosition[2]},now);
            }
        }
    }
    frame.positionGap=false;
    for(std::size_t i=0;i<frame.count;) {
        auto& mob=frame.mobs[i];void* object=nullptr;
        std::uint32_t actorWorld=0,marker=0,actorId=0;std::int32_t hp=0;
        if(!lookup(reinterpret_cast<void*>(state.layout.objects),mob.id,&object) ||
           !read(mob.pointer+4,flags) || !read(mob.pointer+0x170,type) ||
           !read(mob.pointer+0x2d4,actorId) || !read(mob.pointer+0x31c,marker) ||
           !read(mob.pointer+0x16c,actorWorld) || !read(mob.pointer+0x67c,hp) ||
           !read(mob.pointer+0x160,position) || !std::isfinite(position[1]) || !valid(LeashPoint{position[0],position[2]})) {
            frame.positionGap=true;if(!state.leash.missing(mob.id,now)) ++i;
            continue;
        }
        if(reinterpret_cast<std::uintptr_t>(object)!=mob.pointer || (flags&1) || type!=5 ||
           actorId!=mob.id || marker || actorWorld!=world || hp<=0) {
            state.leash.remove(mob.id);continue;
        }
        std::uint32_t destination=0;const bool destinationKnown=read(mob.pointer+0x340,destination);
        if(state.leash.movement(mob.id,{position[0],position[2]},now,destinationKnown,destination,id,options.forgetReturning))continue;
        mob.observed=true;mob.missingAt=-1;++i;
    }
    std::uint32_t current=0,currentWorld=0,currentCharacter=0;
    if(!read(state.layout.player,current) || !read(self+0x16c,currentWorld) || !read(self+0x320,currentCharacter)) {
        if(state.leashSourceMissing<0)state.leashSourceMissing=now;
        if(now-state.leashSourceMissing>=2)state.leash.clear();
        state.leash.frame().positionGap=true;output=state.leash.frame();output.incomplete=true;return output.available;
    }
    if(current!=self || currentWorld!=world || currentCharacter!=character) {state.leash.clear();return false;}
    state.leashSourceMissing=-1;
    output=frame;return true;
}
bool Reader::describe(std::uint64_t id,ItemMetadata& output) const {
    output={}; return impl_ && readItemMetadata(*impl_,impl_->layout,id,output);
}
bool Reader::leashProjection(LeashProjection& output) const {
    output={};if(!impl_ || !impl_->tapping || !impl_->layout.worldView) return false;
    std::array<float,16> view{},projection{};
    struct Viewport {std::uint32_t x,y,width,height;float low,high;} viewport{};
    auto read=[&]<class T>(std::uint32_t address,T& value){return impl_->read(address,std::as_writable_bytes(std::span(&value,1)));};
    if(!read(impl_->layout.worldView,view) || !read(impl_->layout.worldProjection,projection) ||
       !read(impl_->layout.worldViewport,viewport) || !viewport.width || !viewport.height ||
       viewport.width>32768 || viewport.height>32768 || viewport.x>32768 || viewport.y>32768) return false;
    for(float value:view) if(!std::isfinite(value)) return false;
    for(float value:projection) if(!std::isfinite(value)) return false;
    if(std::abs(projection[11])<.5f || std::abs(projection[15])>.01f) return false;
    for(int i=0;i<4;++i)for(int j=0;j<4;++j)for(int k=0;k<4;++k)output.matrix[4*i+j]+=view[4*i+k]*projection[4*k+j];
    output.view=view;output.projection=projection;output.nearDepth=viewport.low;output.farDepth=viewport.high;
    output.x=float(viewport.x);output.y=float(viewport.y);output.width=float(viewport.width);output.height=float(viewport.height);
    output.available=true;return true;
}
Status Reader::connect(std::uint32_t pid, Mode mode, const std::filesystem::path& touchDirectory) {
    disconnect();
    if(!pid) return Status::ProcessGone;
    if(mode != Mode::ReadOnly && mode != Mode::Events) return Status::Unsupported;
    if(mode == Mode::Events && pid != GetCurrentProcessId()) return Status::Unsupported;
    try {
        auto next = std::make_unique<Impl>();
        next->pid = pid; next->mode = mode;
        next->process.value = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
        if(!next->process.value) return GetLastError() == ERROR_ACCESS_DENIED ? Status::AccessDenied : Status::ProcessGone;
        Handle snapshot;
        snapshot.value = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if(snapshot.value == INVALID_HANDLE_VALUE) return Status::ReadError;
        MODULEENTRY32W module{}; module.dwSize = sizeof module;
        if(!Module32FirstW(snapshot.value, &module)) return Status::ReadError;
        const auto base = reinterpret_cast<std::uintptr_t>(module.modBaseAddr);
        if(base > UINT32_MAX || !discoverClientLayout(*next,static_cast<std::uint32_t>(base),next->layout) ||
           next->layout.size != module.modBaseSize) return Status::Unsupported;
        if(mode == Mode::Events) {
            if(!startEventTap(next->layout,touchDirectory)) return Status::HookError;
            next->tapping = true;
        }
        impl_ = std::move(next); return Status::Ok;
    } catch(...) { return Status::ReadError; }
}
bool Reader::readTouches(TouchStatistics& output, bool& storageError) const noexcept {
    if(impl_ && impl_->tapping) return readEventTouches(output,storageError);
    output={}; storageError=false;
    return false;
}
void Reader::drainTouchNotices(TouchNotices& output) const noexcept {
    if(impl_ && impl_->tapping) drainEventTouchNotices(output);
}
bool Reader::readAwakenings(AwakeningStatistics& output, bool& storageError) const noexcept {
    if(impl_ && impl_->tapping) return readEventAwakenings(output,storageError);
    output={}; storageError=false;
    return false;
}
Status Reader::poll(Sample& output) {
    if(!impl_) return Status::Waiting;
    DWORD exitCode = 0;
    if(!GetExitCodeProcess(impl_->process.value, &exitCode) || exitCode != STILL_ACTIVE) return Status::ProcessGone;
    RawSample raw;
    auto status = readRaw(*impl_, impl_->layout, raw);
    if(status != Status::Ok) return status;
    Sample result;
    const auto channel=readServerChannel(*impl_,impl_->layout);
    status = impl_->progress.observe(*impl_, impl_->layout, raw, result);
    if(status != Status::Ok) return status;
    readHudLayout(*impl_,impl_->layout,result.hud);
    if(impl_->tapping) {
        status = drainEventTap(raw.playerId, raw.characterId, impl_->events);
        if(status != Status::Ok) return status;
        const auto& captured = impl_->events.sample();
        result.known = (result.known & ~(Damage | Money | Kills | Experience | XpPercent)) | captured.known;
        result.damage = captured.damage; result.incomingDamage = captured.incomingDamage;
        result.mobDamage=captured.mobDamage; result.mobId=captured.mobId; result.mobDamageKnown=captured.mobDamageKnown;
        result.lastHitDamage=captured.lastHitDamage; result.lastHitKnown=captured.lastHitKnown;
        result.monsterDeaths=captured.monsterDeaths;result.monsterDeathCount=captured.monsterDeathCount;
        result.penya = captured.penya;
        result.penyaSpent = captured.penyaSpent;
        result.experience=captured.experience;result.experienceLost=captured.experienceLost;result.experiencePercent=captured.experiencePercent;
        result.killedMobs = captured.killedMobs;
        result.hits = captured.hits; result.missedHits = captured.missedHits;
        result.criticalHits = captured.criticalHits; result.peakHit = captured.peakHit;
        result.blockedHits=captured.blockedHits; result.unknownOutcomeHits=captured.unknownOutcomeHits;
        result.incomingHits = captured.incomingHits; result.dodges = captured.dodges;
        result.blocks = captured.blocks; result.incomingAttempts = captured.incomingAttempts;
        result.loot = captured.loot; result.lootItems = captured.lootItems;
        result.changes=captured.changes; result.changeCount=captured.changeCount; result.changesComplete=true;
        for(std::uint32_t i=0;i<result.changeCount;++i)
            if(result.changes[i].kind==ChangeKind::Item) describe(result.changes[i].itemId,result.changes[i].metadata);
        if(impl_->namesGeneration != result.generation) { impl_->names = {}; impl_->namesGeneration = result.generation; }
        for(std::uint32_t i = 0; i < result.lootItems; ++i) {
            if(!impl_->names[i][0]) { ItemMetadata metadata; if(describe(result.loot[i].itemId,metadata)) impl_->names[i]=metadata.name; }
            result.loot[i].name = impl_->names[i];
        }
        impl_->events.clearPeak();
        impl_->events.clearChanges();
        impl_->events.clearMonsterDeaths();
    }
    const auto afterChannel=readServerChannel(*impl_,impl_->layout);
    if(channel==afterChannel)result.channel=afterChannel;
    output = result; return Status::Ok;
}
}
