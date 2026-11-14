#include "client_source.hpp"
#include "source_core.hpp"
#include "event_tap.hpp"
#include <windows.h>
#include <tlhelp32.h>
#include <bcrypt.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <cstring>

namespace ftools::source {
namespace {
struct Handle {
    HANDLE value = nullptr;
    ~Handle() { if(value && value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
template<class T> bool read(const Memory& memory, std::uint32_t address, T& output) noexcept {
    return memory.read(address, std::as_writable_bytes(std::span<T>(&output, 1)));
}
bool verifiedFile(const std::filesystem::path& path, std::array<std::array<std::byte, 5>, ClientHandlers.size()>& signatures) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto length = input.tellg();
    if(length != 9286656) return false;
    std::vector<std::byte> image(static_cast<std::size_t>(length));
    input.seekg(0); input.read(reinterpret_cast<char*>(image.data()), length);
    if(!input) return false;
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    if(BCryptOpenAlgorithmProvider(&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
    std::array<UCHAR, 32> digest{};
    BCRYPT_HASH_HANDLE hashHandle = nullptr;
    auto status = BCryptCreateHash(algorithm, &hashHandle, nullptr, 0, nullptr, 0, 0);
    if(status >= 0) status = BCryptHashData(hashHandle, reinterpret_cast<PUCHAR>(image.data()), static_cast<ULONG>(image.size()), 0);
    if(status >= 0) status = BCryptFinishHash(hashHandle, digest.data(), static_cast<ULONG>(digest.size()), 0);
    if(hashHandle) BCryptDestroyHash(hashHandle);
    BCryptCloseAlgorithmProvider(algorithm, 0);
    if(status < 0) return false;
    char hash[65]{};
    constexpr char Hex[] = "0123456789abcdef";
    for(std::size_t i = 0; i < digest.size(); ++i) { hash[2*i] = Hex[digest[i] >> 4]; hash[2*i+1] = Hex[digest[i] & 15]; }
    if(std::strcmp(hash, ClientSha256) != 0) return false;
    // Profile RVAs are in .text (RVA 0x1000, raw offset 0x400). These short
    // prologues contain no image-base relocations and detect existing patches.
    const auto& functions=ClientHandlers;
    for(std::size_t i = 0; i < functions.size(); ++i)
        std::memcpy(signatures[i].data(), image.data() + functions[i] - PreferredBase - 0xc00, signatures[i].size());
    return true;
}
}
struct Reader::Impl final : Memory {
    Handle process;
    std::uint32_t pid = 0, base = 0;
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
    std::uint32_t at(std::uint32_t va) const noexcept { return base + va - PreferredBase; }
    ~Impl() override { if(tapping) stopEventTap(); }
};
Reader::Reader() = default;
Reader::~Reader() = default;
void Reader::disconnect() { impl_.reset(); }
bool Reader::describe(std::uint64_t id,ItemMetadata& output) const {
    output={}; return impl_ && readItemMetadata(*impl_,impl_->base,id,output);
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
        std::wstring path(32768, L'\0'); DWORD length = static_cast<DWORD>(path.size());
        if(!QueryFullProcessImageNameW(next->process.value, 0, path.data(), &length)) return Status::ReadError;
        path.resize(length);
        std::array<std::array<std::byte, 5>, ClientHandlers.size()> signatures{};
        if(!verifiedFile(path, signatures)) return Status::Unsupported;
        Handle snapshot;
        snapshot.value = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid);
        if(snapshot.value == INVALID_HANDLE_VALUE) return Status::ReadError;
        MODULEENTRY32W module{}; module.dwSize = sizeof module;
        if(!Module32FirstW(snapshot.value, &module)) return Status::ReadError;
        const auto base = reinterpret_cast<std::uintptr_t>(module.modBaseAddr);
        if(base > UINT32_MAX || module.modBaseSize != 0xb04000) return Status::Unsupported;
        next->base = static_cast<std::uint32_t>(base);
        const auto& functions=ClientHandlers;
        for(std::size_t i = 0; i < functions.size(); ++i) {
            std::array<std::byte, 5> actual{};
            if(!source::read(*next, next->at(functions[i]), actual)) return Status::ReadError;
            if(actual != signatures[i]) return Status::Unsupported;
        }
        if(mode == Mode::Events) {
            if(!startEventTap(next->base)) return Status::HookError;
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
    auto status = readRaw(*impl_, impl_->base, raw);
    if(status != Status::Ok) return status;
    Sample result;
    status = impl_->progress.observe(*impl_, impl_->base, raw, result);
    if(status != Status::Ok) return status;
    readHudLayout(*impl_,impl_->base,result.hud);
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
