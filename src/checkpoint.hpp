#pragma once
#include "history.hpp"
namespace ftools {
enum class CheckpointPhase { Running=1, Paused=2, Finished=3 };
struct FarmCheckpoint {
    uint32_t characterId=0;
    CheckpointPhase phase=CheckpointPhase::Running;
    FarmRecord record;
};
struct CheckpointLoad { bool ok=false; std::optional<FarmCheckpoint> value; };
CheckpointLoad loadCheckpoint(const std::filesystem::path& path);
bool saveCheckpoint(const std::filesystem::path& path,const FarmCheckpoint& checkpoint);
bool clearCheckpoint(const std::filesystem::path& path);
}
