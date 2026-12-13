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
// Own a journal for this client until the character is unbound. Unreadable
// journals stay intact; another slot lets a fresh session start safely.
class CheckpointSlot {
    void* owner_=nullptr;
    std::filesystem::path path_;
public:
    CheckpointSlot()=default;
    CheckpointSlot(const CheckpointSlot&)=delete;
    CheckpointSlot& operator=(const CheckpointSlot&)=delete;
    ~CheckpointSlot();
    bool acquire(const std::filesystem::path& settings,uint32_t character);
    void release();
    const std::filesystem::path& path() const { return path_; }
};
}
