#pragma once
#include "touch_statistics.hpp"
#include <filesystem>
#include <map>
#include <vector>

namespace ftools {
class TouchStore {
public:
    void setDirectory(const std::filesystem::path& directory);
    void record(std::uint32_t character, std::uint32_t item, TouchRoll roll);
    bool read(std::uint32_t character, TouchStatistics& statistics);
    void flush();

private:
    struct Entry { std::uint32_t item; TouchRoll roll; };
    using Pending = std::map<std::filesystem::path, std::vector<Entry>>;

    std::filesystem::path pathFor(std::uint32_t character) const;
    bool save(Pending::iterator entry);

    std::filesystem::path directory_, cachedPath_;
    TouchStatistics cached_;
    bool loaded_ = false;
    Pending pending_;
};
}
