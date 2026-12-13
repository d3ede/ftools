#include "touch_store.hpp"
#include <windows.h>
#include <charconv>
#include <condition_variable>
#include <fstream>
#include <list>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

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
template<class Statistics,class Entries>
std::optional<Statistics> save(const std::filesystem::path& path,const Entries& rolls) {
    std::error_code error;
    std::filesystem::create_directories(path.parent_path(), error);
    if(error) return std::nullopt;
    auto lockPath = path;
    lockPath += L".lock";
    const File lock{CreateFileW(lockPath.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr)};
    if(!lock.valid()) return std::nullopt;

    // Merge only unsaved rolls into the latest disk state while holding the writer lock.
    auto statistics = load<Statistics>(path);
    if(!statistics) return std::nullopt;
    for(const auto& roll:rolls) statistics->record(roll.item, roll.bonuses());
    if(!replace(path,*statistics)) return std::nullopt;
    return statistics;
}

using Clock=std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr auto BatchWindow=20ms;
constexpr auto RetryDelay=1s;

template<class Statistics> struct OptionStore {
    using Roll=typename Statistics::Roll;
    struct Entry {
        std::uint32_t item;
        std::array<Roll,Statistics::maxBonuses> rolls;
        std::size_t count;
        auto bonuses() const { return std::span(rolls).first(count); }
    };
    struct State {
        Statistics displayed;
        std::list<Entry> pending;
        Clock::time_point retryAt{};
        std::uint64_t session=0;
        bool reload=false,loaded=false,error=false;
    };
    std::map<std::filesystem::path,State> files;

    State& stateFor(const std::filesystem::path& directory,std::uint32_t character,std::uint64_t session,bool& changed) {
        auto& state=files[directory/(Prefix<Statistics>+std::to_string(character)+".tsv")];
        if(state.session!=session) {
            state.session=session;
            state.reload=true;
            state.retryAt={};
            changed=true;
        }
        return state;
    }

    bool service(std::unique_lock<std::mutex>& lock,bool force) {
        bool retry=false;
        for(auto& [path,state]:files) {
            if(!state.reload && state.pending.empty()) continue;
            if(!force && Clock::now()<state.retryAt) { retry=true; continue; }
            std::list<Entry> batch;
            batch.splice(batch.end(),state.pending);
            state.reload=false;
            lock.unlock();
            std::optional<Statistics> snapshot;
            try { snapshot=batch.empty() ? load<Statistics>(path) : save<Statistics>(path,batch); }
            catch(...) {}
            if(snapshot) batch.clear();
            lock.lock();
            state.error=!snapshot;
            if(!snapshot) {
                state.pending.splice(state.pending.begin(),batch);
                state.reload=true;
                state.retryAt=Clock::now()+RetryDelay;
                retry=true;
                continue;
            }
            // Reconcile the new disk snapshot with rolls received during I/O.
            // The hook sees its running total throughout this work.
            while(!state.pending.empty()) {
                const auto first=state.pending.begin();
                batch.splice(batch.end(),state.pending);
                lock.unlock();
                for(auto roll=first;roll!=batch.end();++roll) snapshot->record(roll->item,roll->bonuses());
                lock.lock();
            }
            state.pending.splice(state.pending.end(),batch);
            state.displayed=*snapshot;
            state.loaded=true;
            state.retryAt={};
        }
        return retry;
    }
};
}

struct OptionStorage::Impl {
    std::mutex mutex;
    std::condition_variable wake;
    std::filesystem::path directory;
    std::uint64_t session=1,requested=0,completed=0;
    bool changed=false,stopping=false;
    OptionStore<TouchStatistics> touches;
    OptionStore<AwakeningStatistics> awakenings;
    std::thread worker;

    Impl():worker([this] {run();}) {}
    ~Impl() {
        {
            std::lock_guard lock(mutex);
            stopping=true;
            wake.notify_all();
        }
        worker.join();
    }

    void run() {
        std::unique_lock lock(mutex);
        bool retry=false;
        const auto force=[&] {return stopping || requested!=completed;};
        const auto work=[&] {return changed || force();};
        for(;;) {
            if(retry) wake.wait_for(lock,RetryDelay,work);
            else wake.wait(lock,work);
            if(changed && !force()) wake.wait_for(lock,BatchWindow,force);
            const auto request=requested;
            const bool flush=force(),stop=stopping;
            changed=false;
            const bool retryTouches=touches.service(lock,flush);
            const bool retryAwakenings=awakenings.service(lock,flush);
            retry=retryTouches || retryAwakenings;
            completed=request;
            wake.notify_all();
            if(stop) return;
        }
    }

    template<class Statistics> void record(OptionStore<Statistics>& store,std::uint32_t character,std::uint32_t item,
        std::span<const typename Statistics::Roll> rolls) {
        if(rolls.empty() || rolls.size()>Statistics::maxBonuses) return;
        typename OptionStore<Statistics>::Entry entry{item,{},rolls.size()};
        std::copy(rolls.begin(),rolls.end(),entry.rolls.begin());
        std::lock_guard lock(mutex);
        auto& state=store.stateFor(directory,character,session,changed);
        state.pending.push_back(entry);
        state.displayed.record(item,rolls);
        changed=true;
        wake.notify_all();
    }

    template<class Statistics> OptionRead read(OptionStore<Statistics>& store,std::uint32_t character,Statistics& output) {
        std::lock_guard lock(mutex);
        auto& state=store.stateFor(directory,character,session,changed);
        output=state.displayed;
        if(changed) wake.notify_all();
        if(state.error) return OptionRead::Error;
        return state.loaded || output.total ? OptionRead::Ready : OptionRead::Loading;
    }
};

OptionStorage::OptionStorage():impl_(std::make_unique<Impl>()) {}
OptionStorage::~OptionStorage()=default;
void OptionStorage::setDirectory(const std::filesystem::path& directory) {
    auto path=std::filesystem::absolute(directory.empty() ? std::filesystem::path(L".") : directory).lexically_normal();
    std::lock_guard lock(impl_->mutex);
    impl_->directory=std::move(path);
    ++impl_->session;
}
void OptionStorage::record(std::uint32_t character,std::uint32_t item,TouchRoll roll) {
    impl_->record(impl_->touches,character,item,{&roll,1});
}
void OptionStorage::record(std::uint32_t character,std::uint32_t item,std::span<const AwakeningRoll> rolls) {
    impl_->record(impl_->awakenings,character,item,rolls);
}
OptionRead OptionStorage::read(std::uint32_t character,TouchStatistics& output) {
    return impl_->read(impl_->touches,character,output);
}
OptionRead OptionStorage::read(std::uint32_t character,AwakeningStatistics& output) {
    return impl_->read(impl_->awakenings,character,output);
}
bool OptionStorage::flush(std::chrono::milliseconds timeout) {
    std::unique_lock lock(impl_->mutex);
    const auto request=++impl_->requested;
    impl_->wake.notify_all();
    return impl_->wake.wait_for(lock,timeout,[&] {return impl_->completed>=request;});
}
}
