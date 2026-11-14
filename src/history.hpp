#pragma once
#include "farm_session.hpp"
#include <filesystem>
#include <optional>
#include <vector>
namespace ftools {
inline constexpr size_t HistoryLimit=100; // visible recent entries; saved records are retained
using FarmHistory=std::vector<FarmRecord>;
std::optional<std::string> encodeFarmRecord(const FarmRecord& record);
std::optional<FarmRecord> decodeFarmRecord(const std::string& line,unsigned version=4);
std::optional<FarmHistory> loadHistory(const std::filesystem::path& path);
bool saveHistory(const std::filesystem::path& path,const FarmHistory& records);
bool mergeHistory(const std::filesystem::path& path,FarmHistory& records);
void appendHistory(FarmHistory& records,const FarmRecord& record);
}
