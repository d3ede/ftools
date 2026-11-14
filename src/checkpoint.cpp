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
}
