#include "touch_store.hpp"
#include <windows.h>
#include <charconv>
#include <fstream>
#include <optional>
#include <sstream>

namespace ftools {
namespace {
template<class Statistics> constexpr auto Header = "FTools awakenings\t1";
template<> constexpr auto Header<TouchStatistics> = "FTools touches\t1";
template<class Statistics> constexpr auto Prefix = "awakenings-";
template<> constexpr auto Prefix<TouchStatistics> = "touches-";

struct File {
    HANDLE handle;
    ~File() { if(handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }
    bool valid() const { return handle != INVALID_HANDLE_VALUE; }
};

template<class T> bool number(std::istream& stream, T& value) {
    std::string token;
    if(!(stream >> token)) return false;
    const auto end = token.data() + token.size();
    const auto result = std::from_chars(token.data(), end, value);
    return result.ec == std::errc{} && result.ptr == end;
}

bool subtract(std::uint64_t& remaining, std::uint64_t amount) {
    if(amount > remaining) return false;
    remaining -= amount;
    return true;
}

template<class Statistics> std::optional<Statistics> load(const std::filesystem::path& path) {
    std::error_code error;
    const bool exists = std::filesystem::exists(path, error);
    if(error) return std::nullopt;
    if(!exists) return Statistics{};
    if(std::filesystem::file_size(path, error) > 8192 || error) return std::nullopt;

    std::ifstream file(path);
    file.imbue(std::locale::classic());
    std::string header;
    Statistics result;
    unsigned itemLimit = 0;
    if(!std::getline(file, header) || header != Header<Statistics> || !number(file, result.total) ||
       !number(file, itemLimit) || itemLimit > 1 || !number(file, result.itemCount) ||
       result.itemCount > result.items.size()) return std::nullopt;

    for(auto& property : result.rolls) for(auto& count : property) {
        if(!number(file, count) || UINT64_MAX-result.bonusTotal<count) return std::nullopt;
        result.bonusTotal+=count;
    }
    if(result.bonusTotal<result.total ||
       (result.bonusTotal && (result.bonusTotal-1)/Statistics::maxBonuses>=result.total)) return std::nullopt;

    auto remaining = result.total;
    for(std::size_t i = 0; i < result.itemCount; ++i) {
        auto& item = result.items[i];
        if(!number(file, item.id) || !item.id || !number(file, item.count) ||
           !item.count || !subtract(remaining, item.count)) return std::nullopt;
        const auto end = result.items.begin() + i;
        if(std::any_of(result.items.begin(), end, [&](const auto& previous) { return previous.id == item.id; }))
            return std::nullopt;
    }
    result.itemLimitReached = itemLimit != 0;
    if(result.itemLimitReached != (remaining != 0) ||
       (result.itemLimitReached && result.itemCount != result.items.size())) return std::nullopt;
    file >> std::ws;
    if(!file.eof() || file.bad()) return std::nullopt;
    return result;
}

template<class Statistics> bool replace(const std::filesystem::path& path, const Statistics& statistics) {
    std::ostringstream output;
    output.imbue(std::locale::classic());
    output << Header<Statistics> << '\n' << statistics.total << '\t' << statistics.itemLimitReached << '\t' << statistics.itemCount << '\n';
    for(const auto& property : statistics.rolls) {
        output << property.front();
        for(std::size_t tier=1;tier<property.size();++tier) output << '\t' << property[tier];
        output << '\n';
    }
    for(std::size_t i = 0; i < statistics.itemCount; ++i)
        output << statistics.items[i].id << '\t' << statistics.items[i].count << '\n';
    const auto body = std::move(output).str();
    auto temporary = path;
    temporary += L".tmp";
    {
        const File file{CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
        DWORD written = 0;
        if(!file.valid() || !WriteFile(file.handle, body.data(), static_cast<DWORD>(body.size()), &written, nullptr) ||
           written != body.size() || !FlushFileBuffers(file.handle)) return false;
    }
    return MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}
}

template<class Statistics> void OptionStore<Statistics>::setDirectory(const std::filesystem::path& directory) {
    directory_ = std::filesystem::absolute(directory.empty() ? std::filesystem::path(L".") : directory).lexically_normal();
    cachedPath_.clear();
    loaded_ = false;
}

template<class Statistics> std::filesystem::path OptionStore<Statistics>::pathFor(std::uint32_t character) const {
    return directory_ / (Prefix<Statistics> + std::to_string(character) + ".tsv");
}

template<class Statistics> bool OptionStore<Statistics>::save(typename Pending::iterator entry) {
    const auto& path = entry->first;
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if(error) return false;
    auto lockPath = path;
    lockPath += L".lock";
    const File lock{CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if(!lock.valid()) return false;

    // Merge only unsaved rolls into the latest disk state while holding the writer lock.
    auto statistics = load<Statistics>(path);
    if(!statistics) return false;
    for(const auto& roll : entry->second) statistics->record(roll.item, roll.bonuses());
    if(!replace(path, *statistics)) return false;
    if(cachedPath_ == path) {
        cached_ = *statistics;
        loaded_ = true;
    }
    return true;
}

template<class Statistics> void OptionStore<Statistics>::record(std::uint32_t character,std::uint32_t item,std::span<const Roll> rolls) {
    if(rolls.empty() || rolls.size()>Statistics::maxBonuses) return;
    Entry result{item,{},rolls.size()};
    std::copy(rolls.begin(),rolls.end(),result.rolls.begin());
    const auto entry = pending_.try_emplace(pathFor(character)).first;
    entry->second.push_back(result);
    if(save(entry)) pending_.erase(entry);
}

template<class Statistics> void OptionStore<Statistics>::flush() {
    for(auto entry = pending_.begin(); entry != pending_.end();) {
        if(save(entry)) entry = pending_.erase(entry);
        else ++entry;
    }
}

template<class Statistics> bool OptionStore<Statistics>::read(std::uint32_t character, Statistics& statistics) {
    auto path = pathFor(character);
    if(cachedPath_ != path) {
        cachedPath_ = std::move(path);
        cached_ = {};
        loaded_ = false;
    }
    if(!loaded_) {
        if(const auto saved = load<Statistics>(cachedPath_)) {
            cached_ = *saved;
            loaded_ = true;
        }
    }
    statistics = cached_;
    const auto pending = pending_.find(cachedPath_);
    if(pending != pending_.end())
        for(const auto& roll : pending->second) statistics.record(roll.item, roll.bonuses());
    return loaded_ && pending == pending_.end();
}
template class OptionStore<TouchStatistics>;
template class OptionStore<AwakeningStatistics>;
}
