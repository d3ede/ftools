#include "history.hpp"
#include <windows.h>
#include <array>
#include <charconv>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <algorithm>
#include <tuple>
namespace ftools {
namespace {
constexpr const char* Header="FTools farm history\t4";
bool valid(const FarmRecord& r) { return validFarmRecord(r); }
bool integer(const std::string& field,uint64_t& value) {
    auto result=std::from_chars(field.data(),field.data()+field.size(),value);
    return result.ec==std::errc{} && result.ptr==field.data()+field.size();
}
bool real(const std::string& field,double& value) {
    std::istringstream in(field); in.imbue(std::locale::classic());
    in>>value; return in && in.peek()==EOF && std::isfinite(value);
}
std::string encodeName(const std::array<char,128>& name) {
    if(!name[0]) return "-";
    constexpr char hex[]="0123456789abcdef";
    std::string result;
    for(const auto c:name) {
        if(!c) break;
        const auto byte=static_cast<unsigned char>(c);
        result+=hex[byte>>4]; result+=hex[byte&15];
    }
    return result;
}
bool decodeName(const std::string& text,std::array<char,128>& name) {
    name={};
    if(text=="-") return true;
    if(text.empty() || text.size()>254 || text.size()%2) return false;
    auto digit=[](char c)->int {
        if(c>='0' && c<='9') return c-'0';
        if(c>='a' && c<='f') return c-'a'+10;
        if(c>='A' && c<='F') return c-'A'+10;
        return -1;
    };
    for(size_t i=0;i<text.size();i+=2) {
        const int high=digit(text[i]),low=digit(text[i+1]);
        if(high<0 || low<0 || !(high || low)) return false;
        name[i/2]=static_cast<char>(high*16+low);
    }
    return validLootName(name);
}
}
void appendHistory(FarmHistory& records,const FarmRecord& record) {
    records.push_back(record);
}
std::optional<std::string> encodeFarmRecord(const FarmRecord& r) {
    if(!valid(r)) return std::nullopt;
    std::ostringstream file; file.imbue(std::locale::classic()); file<<std::setprecision(17);
    file<<r.startedMs<<'\t'<<r.endedMs<<'\t'<<r.activeSeconds<<'\t'<<r.damage<<'\t'
        <<r.experience<<'\t'<<r.experiencePercent<<'\t'<<r.penya<<'\t'<<r.hits<<'\t'<<r.misses<<'\t'
        <<r.criticalHits<<'\t'<<r.killedMobs<<'\t'<<r.capabilities<<'\t'<<r.incomingDamage<<'\t'
        <<r.incomingHits<<'\t'<<r.dodges<<'\t'<<r.blocks<<'\t'<<r.incomingAttempts<<'\t'<<r.peakHit<<'\t'<<r.lootItems<<'\t'<<r.penyaSpent;
    for(uint32_t i=0;i<r.lootItems;++i)
        file<<'\t'<<r.loot[i].itemId<<'\t'<<r.loot[i].quantity<<'\t'<<encodeName(r.loot[i].name);
    auto row=file.str();
    if(row.size()>65536) return std::nullopt;
    return row;
}
std::optional<FarmRecord> decodeFarmRecord(const std::string& line,unsigned version) {
    if(version<1 || version>4) return std::nullopt;
    const bool legacy=version==1,version2=version==2,detailed=version>=3;
    const size_t columns=version==4 ? 20 : 19;
    if(line.size()>(detailed ? 65536u : 2048u)) return std::nullopt;
    std::vector<std::string> fields;
    std::istringstream input(line);
    std::string field;
    while(std::getline(input,field,'\t')) fields.push_back(field);
    if(fields.size()<(detailed ? columns : 12u) || (!detailed && fields.size()!=12)) return std::nullopt;
    FarmRecord r; uint64_t capabilities=0;
    if(!integer(fields[0],r.startedMs) || !integer(fields[1],r.endedMs) || !real(fields[2],r.activeSeconds) ||
       !real(fields[3],r.damage) || !real(fields[4],r.experience) || !real(fields[5],r.experiencePercent) ||
       !integer(fields[6],r.penya) || !integer(fields[7],r.hits) || !integer(fields[8],r.misses) ||
       !integer(fields[9],r.criticalHits) || !integer(fields[10],r.killedMobs) ||
       !integer(fields[11],capabilities) || capabilities>UINT32_MAX) return std::nullopt;
    if(legacy) {
        if(capabilities>2047) return std::nullopt;
        capabilities=(capabilities&1023u)|((capabilities&1024u) ? FarmDataAvailable : 0u);
    }
    r.capabilities=static_cast<uint32_t>(capabilities);
    if(version2 && (r.capabilities&~(1023u|FarmDataAvailable))) return std::nullopt;
    if(version==3 && (r.capabilities&~(131071u|FarmDataAvailable))) return std::nullopt;
    if(detailed) {
        uint64_t count=0;
        if(!integer(fields[12],r.incomingDamage) || !integer(fields[13],r.incomingHits) ||
           !integer(fields[14],r.dodges) || !integer(fields[15],r.blocks) ||
           !integer(fields[16],r.incomingAttempts) || !real(fields[17],r.peakHit) || !integer(fields[18],count) || count>r.loot.size() ||
           fields.size()!=columns+3*count) return std::nullopt;
        if(version==4 && !integer(fields[19],r.penyaSpent)) return std::nullopt;
        r.lootItems=static_cast<uint32_t>(count);
        for(uint32_t i=0;i<r.lootItems;++i) {
            if(!integer(fields[columns+3*i],r.loot[i].itemId) || !integer(fields[columns+1+3*i],r.loot[i].quantity) ||
               !decodeName(fields[columns+2+3*i],r.loot[i].name)) return std::nullopt;
        }
    }
    if(!valid(r)) return std::nullopt;
    return r;
}
std::optional<FarmHistory> loadHistory(const std::filesystem::path& path) {
    std::error_code error;
    const bool exists=std::filesystem::exists(path,error);
    if(error) return std::nullopt;
    if(!exists) return FarmHistory{};
    if(std::filesystem::file_size(path,error)>16*1024*1024 || error) return std::nullopt;
    std::ifstream file(path,std::ios::binary);
    std::string line;
    if(!std::getline(file,line)) return std::nullopt;
    if(!line.empty() && line.back()=='\r') line.pop_back();
    const bool legacy=line=="FTools farm history\t1";
    const bool version2=line=="FTools farm history\t2";
    const bool version3=line=="FTools farm history\t3",version4=line==Header;
    if(!legacy && !version2 && !version3 && !version4) return std::nullopt;
    FarmHistory history;
    while(std::getline(file,line)) {
        if(!line.empty() && line.back()=='\r') line.pop_back();
        const auto record=decodeFarmRecord(line,legacy ? 1 : (version2 ? 2 : (version3 ? 3 : 4)));
        if(!record) return std::nullopt;
        appendHistory(history,*record);
    }
    if(file.bad()) return std::nullopt;
    return history;
}
bool saveHistory(const std::filesystem::path& path,const FarmHistory& records) {
    if(path.empty()) return false;
    for(const auto& record:records) if(!valid(record)) return false;
    std::error_code error;
    if(!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(),error);
    if(error) return false;
    auto temporary=path; temporary+=L".tmp";
    std::ofstream file(temporary,std::ios::binary|std::ios::trunc);
    if(!file) return false;
    file.imbue(std::locale::classic()); file<<Header<<'\n'<<std::setprecision(17);
    for(const auto& r:records) {
        file<<*encodeFarmRecord(r)<<'\n';
    }
    if(file.tellp()>16*1024*1024) return false; // keep the original on unsupported size
    file.flush(); if(!file) return false; file.close(); if(file.fail()) return false;
    return MoveFileExW(temporary.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)!=FALSE;
}
bool mergeHistory(const std::filesystem::path& path,FarmHistory& records) {
    std::error_code error;
    if(!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(),error);
    if(error) return false;
    auto lockPath=path; lockPath+=L".lock";
    struct Lock {
        HANDLE handle;
        ~Lock() { if(handle!=INVALID_HANDLE_VALUE) CloseHandle(handle); }
    } lock{CreateFileW(lockPath.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr)};
    if(lock.handle==INVALID_HANDLE_VALUE) return false;
    const auto loaded=loadHistory(path);
    if(!loaded) return false;
    auto merged=*loaded;
    merged.insert(merged.end(),records.begin(),records.end());
    auto key=[](const FarmRecord& r) {
        return std::tie(r.startedMs,r.endedMs,r.activeSeconds,r.damage,r.experience,r.experiencePercent,
                        r.penya,r.hits,r.misses,r.criticalHits,r.killedMobs,r.capabilities,
                        r.incomingDamage,r.incomingHits,r.dodges,r.blocks,r.incomingAttempts,r.peakHit,r.lootItems,r.loot,r.penyaSpent);
    };
    std::sort(merged.begin(),merged.end(),[&](const auto& a,const auto& b) { return key(a)<key(b); });
    merged.erase(std::unique(merged.begin(),merged.end()),merged.end());
    if(!saveHistory(path,merged)) return false;
    records=std::move(merged);
    return true;
}
}
