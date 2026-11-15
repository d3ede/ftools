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
