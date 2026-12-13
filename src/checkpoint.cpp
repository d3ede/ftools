#include "checkpoint.hpp"
#include <windows.h>
#include <charconv>
#include <fstream>
#include <sstream>
namespace ftools {
namespace {
constexpr const char* Header="FTools active farm\t2";
bool line(std::istream& input,std::string& value) {
    if(!std::getline(input,value)) return false;
    if(!value.empty() && value.back()=='\r') value.pop_back();
    return value.size()<=65536;
}
bool replace(const std::filesystem::path& path,const std::string& body) {
    if(path.empty() || body.size()>128*1024) return false;
    std::error_code error;
    if(!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(),error);
    if(error) return false;
    auto lockPath=path; lockPath+=L".lock";
    struct Lock { HANDLE file; ~Lock() { if(file!=INVALID_HANDLE_VALUE) CloseHandle(file); } }
        lock{CreateFileW(lockPath.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(lock.file==INVALID_HANDLE_VALUE || !loadCheckpoint(path).ok) return false;
    auto temporary=path; temporary+=L".tmp";
    std::ofstream file(temporary,std::ios::binary|std::ios::trunc);
    if(!file || !file.write(body.data(),body.size())) return false;
    file.flush(); if(!file) return false; file.close(); if(file.fail()) return false;
    return MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
}
}
CheckpointLoad loadCheckpoint(const std::filesystem::path& path) {
    std::error_code error; const bool exists=std::filesystem::exists(path,error);
    if(error) return {};
    if(!exists) return {true,{}};
    if(std::filesystem::file_size(path,error)>128*1024 || error) return {};
    std::ifstream file(path,std::ios::binary);
    std::string header,state,record,extra;
    if(!line(file,header) || (header!=Header && header!="FTools active farm\t1") || !line(file,state)) return {};
    if(state=="none") return !std::getline(file,extra) && !file.bad() ? CheckpointLoad{true,{}} : CheckpointLoad{};
    const auto split=state.find('\t');
    if(split==std::string::npos) return {};
    uint32_t character=0,phase=0;
    auto parsed=std::from_chars(state.data(),state.data()+split,character);
    if(parsed.ec!=std::errc{} || parsed.ptr!=state.data()+split) return {};
    parsed=std::from_chars(state.data()+split+1,state.data()+state.size(),phase);
    if(parsed.ec!=std::errc{} || parsed.ptr!=state.data()+state.size() || phase<1 || phase>3 || !line(file,record)) return {};
    auto value=decodeFarmRecord(record,header==Header ? 4 : 3);
    if(!value || std::getline(file,extra) || file.bad()) return {};
    return {true,FarmCheckpoint{character,static_cast<CheckpointPhase>(phase),*value}};
}
bool saveCheckpoint(const std::filesystem::path& path,const FarmCheckpoint& checkpoint) {
    const auto phase=static_cast<unsigned>(checkpoint.phase);
    if(phase<1 || phase>3) return false;
    const auto record=encodeFarmRecord(checkpoint.record);
    if(!record) return false;
    return replace(path,std::string(Header)+"\n"+std::to_string(checkpoint.characterId)+"\t"+std::to_string(phase)+"\n"+*record+"\n");
}
bool clearCheckpoint(const std::filesystem::path& path) { return replace(path,std::string(Header)+"\nnone\n"); }
CheckpointSlot::~CheckpointSlot() { release(); }
void CheckpointSlot::release() {
    if(owner_) CloseHandle(owner_);
    owner_=nullptr;path_.clear();
}
bool CheckpointSlot::acquire(const std::filesystem::path& settings,uint32_t character) {
    if(!path_.empty()) return true;
    if(settings.empty() || !character) return false;
    for(unsigned slot=1;slot<=32;++slot) {
        const auto candidate=slot==1 ? settings.parent_path()/(L"active-"+std::to_wstring(character)+L".tsv")
            : settings.parent_path()/L"characters"/std::to_wstring(character)/(L"active-"+std::to_wstring(slot)+L".tsv");
        std::error_code error;
        if(!candidate.parent_path().empty()) std::filesystem::create_directories(candidate.parent_path(),error);
        if(error) return false;
        auto ownerPath=candidate;ownerPath+=L".owner";
        const auto owner=CreateFileW(ownerPath.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(owner==INVALID_HANDLE_VALUE) {
            const auto code=GetLastError();
            if(code==ERROR_SHARING_VIOLATION || code==ERROR_LOCK_VIOLATION) continue;
            return false;
        }
        const auto loaded=loadCheckpoint(candidate);
        if(loaded.ok && (!loaded.value || loaded.value->characterId==character)) {
            owner_=owner;path_=candidate;return true;
        }
        CloseHandle(owner);
    }
    return false;
}
}
