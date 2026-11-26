#pragma once
#include "touch_statistics.hpp"
#include <filesystem>
#include <map>
#include <vector>

namespace ftools {
template<class Statistics> class OptionStore {
public:
    using Roll=typename Statistics::Roll;
    void setDirectory(const std::filesystem::path& directory);
    void record(std::uint32_t character,std::uint32_t item,std::span<const Roll> rolls);
    void record(std::uint32_t character,std::uint32_t item,Roll roll) requires (Statistics::maxBonuses==1) {
        record(character,item,std::span(&roll,1));
    }
    bool read(std::uint32_t character, Statistics& statistics);
    void flush();

private:
    struct Entry {
        std::uint32_t item;
        std::array<Roll,Statistics::maxBonuses> rolls;
        std::size_t count;
        auto bonuses() const { return std::span(rolls).first(count); }
    };
    using Pending = std::map<std::filesystem::path, std::vector<Entry>>;

    std::filesystem::path pathFor(std::uint32_t character) const;
    bool save(Pending::iterator entry);

    std::filesystem::path directory_, cachedPath_;
    Statistics cached_;
    bool loaded_ = false;
    Pending pending_;
};
using TouchStore=OptionStore<TouchStatistics>;
using AwakeningStore=OptionStore<AwakeningStatistics>;
}
