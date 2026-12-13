#pragma once
#include "touch_statistics.hpp"
#include <chrono>
#include <filesystem>
#include <memory>

namespace ftools {
enum class OptionRead { Loading, Ready, Error };

class OptionStorage {
public:
    OptionStorage();
    ~OptionStorage();
    OptionStorage(const OptionStorage&)=delete;
    OptionStorage& operator=(const OptionStorage&)=delete;

    void setDirectory(const std::filesystem::path& directory);
    void record(std::uint32_t character,std::uint32_t item,TouchRoll roll);
    void record(std::uint32_t character,std::uint32_t item,std::span<const AwakeningRoll> rolls);
    OptionRead read(std::uint32_t character,TouchStatistics& statistics);
    OptionRead read(std::uint32_t character,AwakeningStatistics& statistics);
    // Wait for a background save pass. A failed write stays queued for retry.
    bool flush(std::chrono::milliseconds timeout);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
