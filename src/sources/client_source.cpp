#include "client_source.hpp"
#include "source_core.hpp"
#include "event_tap.hpp"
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
    bool leashEnabled=false;
    bool read(std::uint32_t address, std::span<std::byte> output) const noexcept override {
        if(!process.value || output.empty() || output.size() > 65536 || address < 0x10000 ||
           std::uint64_t(address) + output.size() > 0x100000000ull) return false;
        SIZE_T count = 0;
        return ReadProcessMemory(process.value, reinterpret_cast<void*>(address), output.data(), output.size(), &count) && count == output.size();
    }
    ~Impl() override { if(tapping) stopEventTap(); }
};
Reader::Reader() = default;
Reader::~Reader() = default;
void Reader::disconnect() { impl_.reset(); }
void Reader::hideLootNotifications(bool hidden) noexcept {
    if(impl_ && impl_->tapping) setLootNotificationsHidden(hidden);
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
    if(!ready) {state.leash.clear();setLeashCapture(false);state.leashEnabled=false;return false;}
    if(id!=state.leashPlayer || character!=state.leashCharacter || world!=state.leashWorld) {
        state.leash.clear();state.leashPlayer=id;state.leashCharacter=character;state.leashWorld=world;
    }
    std::array<LeashContact,256> contacts{};std::size_t count=0;
    if(!drainLeashContacts(contacts,count)) {state.leash.clear();state.leash.frame().incomplete=true;}
    for(std::size_t i=0;i<count;++i) {
        const auto& contact=contacts[i];
        if(contact.character!=character || contact.world!=world) continue;
        if(contact.dead) state.leash.remove(contact.id);
        else state.leash.hit(contact.id,contact.pointer,contact.point,contact.time);
    }
    state.leash.expire(now,options.retention);
    auto& frame=state.leash.frame();frame.player={position[0],position[2]};frame.available=true;
    using Lookup=int (__thiscall*)(void*,std::uint32_t,void**);
    auto lookup=reinterpret_cast<Lookup>(state.layout.lookup);
    for(std::size_t i=0;i<frame.count;) {
        auto& mob=frame.mobs[i];void* object=nullptr;
        std::uint32_t actorWorld=0,marker=0,actorId=0;std::int32_t hp=0;
        if(!lookup(reinterpret_cast<void*>(state.layout.objects),mob.id,&object) || reinterpret_cast<std::uintptr_t>(object)!=mob.pointer ||
           !read(mob.pointer+4,flags) || (flags&1) || !read(mob.pointer+0x170,type) || type!=5 ||
           !read(mob.pointer+0x2d4,actorId) || actorId!=mob.id || !read(mob.pointer+0x31c,marker) || marker ||
           !read(mob.pointer+0x16c,actorWorld) || actorWorld!=world || !read(mob.pointer+0x67c,hp) || hp<=0 ||
           !read(mob.pointer+0x160,position) || !std::isfinite(position[1]) || !valid(LeashPoint{position[0],position[2]})) {
            state.leash.remove(mob.id);continue;
        }
        mob.position={position[0],position[2]};mob.observed=true;++i;
    }
    std::uint32_t current=0,currentWorld=0,currentCharacter=0;
    if(!read(state.layout.player,current) || current!=self || !read(self+0x16c,currentWorld) || currentWorld!=world ||
       !read(self+0x320,currentCharacter) || currentCharacter!=character) {state.leash.clear();return false;}
    output=frame;return true;
}
bool Reader::describe(std::uint64_t id,ItemMetadata& output) const {
    output={}; return impl_ && readItemMetadata(*impl_,impl_->layout,id,output);
}
Status Reader::connect(std::uint32_t pid, Mode mode) {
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
            if(!startEventTap(next->layout)) return Status::HookError;
            next->tapping = true;
        }
        impl_ = std::move(next); return Status::Ok;
    } catch(...) { return Status::ReadError; }
}
Status Reader::poll(Sample& output) {
    if(!impl_) return Status::Waiting;
    DWORD exitCode = 0;
    if(!GetExitCodeProcess(impl_->process.value, &exitCode) || exitCode != STILL_ACTIVE) return Status::ProcessGone;
    RawSample raw;
    auto status = readRaw(*impl_, impl_->layout, raw);
    if(status != Status::Ok) return status;
    Sample result;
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
        result.penya = captured.penya;
        result.penyaSpent = captured.penyaSpent;
        result.experience=captured.experience;result.experienceLost=captured.experienceLost;result.experiencePercent=captured.experiencePercent;
        result.killedMobs = captured.killedMobs;
        result.hits = captured.hits; result.missedHits = captured.missedHits;
        result.criticalHits = captured.criticalHits; result.peakHit = captured.peakHit;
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
    }
    output = result; return Status::Ok;
}
}
