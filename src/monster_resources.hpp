#pragma once
#include "respawn.hpp"
#include <windows.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>
#include <set>

namespace ftools {
// Read-only client resources. No game assets or server schedules are shipped.
class MonsterResources {
public:
    struct Monster {std::string name;MonsterIcon icon;};
private:
    struct Spawn {std::uint32_t monster=0,seconds=0;float x=0,z=0,left=0,top=0,right=0,bottom=0;};
    std::map<std::uint32_t,Monster> monsters_;
    std::map<std::uint32_t,std::vector<Spawn>> worlds_;
    static std::string utf8(const std::vector<unsigned char>& bytes) {
        if(bytes.empty())return {};
        if(bytes.size()>=2 && bytes[0]==255 && bytes[1]==254) {
            if(bytes.size()%2)return {};
            std::wstring wide((bytes.size()-2)/2,L'\0');
            std::memcpy(wide.data(),bytes.data()+2,bytes.size()-2);
            const int n=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),nullptr,0,nullptr,nullptr);
            if(n<=0)return {};std::string out(n,'\0');
            WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,wide.data(),static_cast<int>(wide.size()),out.data(),n,nullptr,nullptr);return out;
        }
        const auto* data=reinterpret_cast<const char*>(bytes.data());const int size=static_cast<int>(bytes.size());
        if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data,size,nullptr,0)>0) {
            const std::size_t bom=bytes.size()>=3 && bytes[0]==239 && bytes[1]==187 && bytes[2]==191 ? 3:0;
            return std::string(data+bom,bytes.size()-bom);
        }
        const int n=MultiByteToWideChar(1251,0,data,size,nullptr,0);if(n<=0)return {};
        std::wstring wide(n,L'\0');MultiByteToWideChar(1251,0,data,size,wide.data(),n);
        const int count=WideCharToMultiByte(CP_UTF8,0,wide.data(),n,nullptr,0,nullptr,nullptr);
        std::string out(count,'\0');WideCharToMultiByte(CP_UTF8,0,wide.data(),n,out.data(),count,nullptr,nullptr);return out;
    }
    static std::string textFile(const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)return {};
        const auto size=file.tellg();if(size<=0 || size>8*1024*1024)return {};
        std::vector<unsigned char> data(static_cast<std::size_t>(size));file.seekg(0);
        return file.read(reinterpret_cast<char*>(data.data()),size) ? utf8(data):std::string{};
    }
    static std::map<std::string,std::string> resources(const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)return {};
        const auto size=file.tellg();if(size<6)return {};file.seekg(0);unsigned char header[6]{};
        if(!file.read(reinterpret_cast<char*>(header),6) || header[1]!=1)return {};
        std::uint32_t length=0;std::memcpy(&length,header+2,4);
        if(length<9 || length>1048576 || std::uint64_t(length)+6>std::uint64_t(size))return {};
        auto decode=[&](std::uint32_t offset,std::uint32_t count) {
            std::vector<unsigned char> data;
            if(!count || count>8*1024*1024 || std::uint64_t(offset)+count>std::uint64_t(size))return data;
            data.resize(count);file.clear();file.seekg(offset);
            if(!file.read(reinterpret_cast<char*>(data.data()),count)){data.clear();return data;}
            for(auto& value:data){const auto b=static_cast<unsigned char>((~value)^header[0]);value=static_cast<unsigned char>((b>>4)|(b<<4));}return data;
        };
        const auto index=decode(6,length);if(index.size()<9)return {};
        std::uint16_t count=0;std::memcpy(&count,index.data()+7,2);std::size_t at=9;
        std::map<std::string,std::string> out;
        for(unsigned i=0;i<count;++i) {
            if(at+2>index.size())return {};std::uint16_t n=0;std::memcpy(&n,index.data()+at,2);at+=2;
            if(!n || n>256 || at+n+12>index.size())return {};
            const std::string name(reinterpret_cast<const char*>(index.data()+at),n);at+=n;
            std::uint32_t bytes=0,offset=0;std::memcpy(&bytes,index.data()+at,4);std::memcpy(&offset,index.data()+at+8,4);at+=12;
            if(name!="defineObj.h" && name!="propMover.csv" && name!="propMover.txt.txt" && name!="World.inc" && name!="defineWorld.h")continue;
            const auto data=decode(offset,bytes);if(data.empty() || out.contains(name))return {};
            out.emplace(name,utf8(data));
        }
        return at==index.size() ? out:std::map<std::string,std::string>{};
    }
    static std::map<std::string,std::uint32_t> definitions(const std::string& text) {
        std::map<std::string,std::uint32_t> out;std::istringstream lines(text);std::string line;
        while(std::getline(lines,line)) {
            std::istringstream row(line);std::string directive,name,value;
            if(!(row>>directive>>name>>value) || directive!="#define")continue;
            try {std::size_t end=0;const auto id=std::stoull(value,&end,0);if(end==value.size() && id && id<1000000)out.emplace(name,static_cast<std::uint32_t>(id));}catch(...){}
        }return out;
    }
public:
    bool available=false;
    void load(const std::filesystem::path& root) {
        monsters_.clear();worlds_.clear();available=false;
        const auto files=resources(root/L"Data.res");
        for(const auto* name:{"defineObj.h","propMover.csv","propMover.txt.txt","World.inc","defineWorld.h"})if(!files.contains(name))return;
        const auto ids=definitions(files.at("defineObj.h")),worldIds=definitions(files.at("defineWorld.h"));
        std::map<std::string,std::string> names;std::string line;std::istringstream lines(files.at("propMover.txt.txt"));
        while(std::getline(lines,line)) {
            const auto tab=line.find('\t');if(tab==std::string::npos)continue;
            auto name=line.substr(tab+1);if(!name.empty() && name.back()=='\r')name.pop_back();
            if(!name.empty() && name.size()<=256 && name.find_first_of("\t\r\n")==std::string::npos)names.emplace(line.substr(0,tab),std::move(name));
        }
        lines=std::istringstream(files.at("propMover.csv"));
        while(std::getline(lines,line)) {
            std::istringstream row(line);std::array<std::string,16> fields{};for(auto& field:fields)std::getline(row,field,'\t');
            if(fields[15]!="RANK_BOSS" && fields[15]!="RANK_MIDBOSS" && fields[15]!="RANK_SUPER")continue;
            const auto id=ids.find(fields[0]);const auto name=names.find(fields[1]);
            if(id!=ids.end() && name!=names.end())monsters_.emplace(id->second,Monster{name->second,{}});
        }
        // The map's serialize rows assign one portrait to every listed variant.
        const auto theme=root/L"Theme"/L"Default";std::error_code ec;
        std::size_t scanned=0;
        for(const auto& file:std::filesystem::directory_iterator(theme,ec)) {
            if(++scanned>4096)break;const auto filename=file.path().filename().string();
            if(!filename.starts_with("TexMapMonster_") && !filename.starts_with("texMapMonster_"))continue;
            if(file.path().extension()!=L".inc")continue;
            std::istringstream map(textFile(file.path()));MonsterIcon icon;unsigned count=0,column=0;
            while(std::getline(map,line)) {
                std::istringstream row(line);std::string command;if(!(row>>command))continue;
                if(command=="texture") {
                    const auto a=line.find('"'),b=line.find('"',a+1);
                    if(a!=std::string::npos && b!=std::string::npos)icon.file=line.substr(a+1,b-a-1);
                }else if(command=="serialize") {row>>count>>icon.width>>icon.height>>icon.x>>icon.y;column=0;}
                else {
                    unsigned variants=0;try{std::size_t end=0;variants=std::stoul(command,&end);if(end!=command.size())continue;}catch(...){continue;}
                    if(!variants || variants>16 || column>=count)continue;
                    for(unsigned i=0;i<variants;++i) {
                        std::string symbol;row>>symbol;const auto found=ids.find(symbol);
                        if(found!=ids.end())if(auto mob=monsters_.find(found->second);mob!=monsters_.end()) {
                            mob->second.icon=icon;mob->second.icon.x+=column*icon.width;
                        }
                    }++column;
                }
            }
        }
        lines=std::istringstream(files.at("World.inc"));
        const std::regex world(R"re(^\s*(WI_\w+)\s+"([A-Za-z0-9_]+)")re");std::smatch match;
        while(std::getline(lines,line))if(std::regex_search(line,match,world)) {
            const auto id=worldIds.find(match[1].str());if(id==worldIds.end())continue;
            auto& spawns=worlds_[id->second];std::istringstream region(textFile(root/L"World"/match[2].str()/(match[2].str()+".rgn")));
            std::string entry;
            while(std::getline(region,entry)) {
                std::istringstream row(entry);std::string kind;unsigned type=0,count=0,mode=0;float y=0;Spawn spawn;
                if(!(row>>kind>>type>>spawn.monster>>spawn.x>>y>>spawn.z>>count>>spawn.seconds>>mode>>spawn.left>>spawn.top>>spawn.right>>spawn.bottom) ||
                    kind!="respawn7" || type!=5 || !count || !spawn.seconds || spawn.seconds>7*24*3600 || !monsters_.contains(spawn.monster) ||
                    !std::isfinite(spawn.x) || !std::isfinite(spawn.z) || !std::isfinite(spawn.left) || !std::isfinite(spawn.top) ||
                    !std::isfinite(spawn.right) || !std::isfinite(spawn.bottom) || spawn.left>spawn.right || spawn.top>spawn.bottom)continue;
                if(spawns.size()<8192)spawns.push_back(spawn);
            }
        }
        available=!monsters_.empty() && std::any_of(worlds_.begin(),worlds_.end(),[](const auto& pair){return !pair.second.empty();});
    }
    bool resolve(const MonsterDeath& death,RespawnEntry& out) const {
        if(!std::isfinite(death.x) || !std::isfinite(death.z))return false;
        const auto mob=monsters_.find(death.monster);const auto world=worlds_.find(death.world);
        if(mob==monsters_.end() || world==worlds_.end())return false;
        const Spawn* best=nullptr;const Spawn* common=nullptr;
        float closest=500*500;bool ambiguous=false,uniform=true;
        for(const auto& spawn:world->second)if(spawn.monster==death.monster) {
            if(!common)common=&spawn;
            else if(common->seconds!=spawn.seconds)uniform=false;
            const float dx=death.x-std::clamp(death.x,spawn.left,spawn.right),dz=death.z-std::clamp(death.z,spawn.top,spawn.bottom);
            const float distance=dx*dx+dz*dz;
            if(distance<closest-.01f) {best=&spawn;closest=distance;ambiguous=false;}
            else if(best && std::abs(distance-closest)<.01f) {
                if(best->seconds!=spawn.seconds)ambiguous=true;
            }
        }
        // A type-wide interval does not depend on where a roaming boss died.
        if(common && uniform) {best=common;ambiguous=false;}
        if(!best || ambiguous)return false;
        out={death,mob->second.name,mob->second.icon,best->seconds,0};
        return true;
    }
};
}
