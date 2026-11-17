#pragma once
#include "leash.hpp"
#include <cstring>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

namespace ftools {
// Only world names and height tiles are read. No client code runs during sampling.
class TerrainHeight {
    struct Tile {std::vector<float> heights;std::uint64_t use=0;};
    std::filesystem::path directory_;
    std::string folder_;
    TerrainWorld world_;
    std::map<std::uint32_t,Tile> tiles_;
    std::uint64_t clock_=0;
    static std::map<std::string,std::string> resources(const std::filesystem::path& path) {
        std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)return {};
        const auto size=file.tellg();if(size<6)return {};file.seekg(0);
        unsigned char header[6]{};if(!file.read(reinterpret_cast<char*>(header),6))return {};
        std::uint32_t length=0;std::memcpy(&length,header+2,4);
        if(length<9 || length>1048576 || std::uint64_t(length)+6>std::uint64_t(size))return {};
        auto decode=[&](std::uint32_t offset,std::uint32_t count) {
            std::vector<unsigned char> bytes;
            if(!count || count>4*1024*1024 || std::uint64_t(offset)+count>std::uint64_t(size))return bytes;
            bytes.resize(count);file.clear();file.seekg(offset);
            if(!file.read(reinterpret_cast<char*>(bytes.data()),count)){bytes.clear();return bytes;}
            for(auto& value:bytes){const auto b=static_cast<unsigned char>((~value)^header[0]);value=static_cast<unsigned char>((b>>4)|(b<<4));}return bytes;
        };
        const auto index=decode(6,length);if(index.size()<9)return {};
        std::uint16_t count=0;std::memcpy(&count,index.data()+7,2);std::size_t at=9;
        std::map<std::string,std::string> out;
        for(unsigned i=0;i<count;++i) {
            if(at+2>index.size())return {};std::uint16_t n=0;std::memcpy(&n,index.data()+at,2);at+=2;
            if(!n || n>256 || at+n+12>index.size())return {};
            const std::string name(reinterpret_cast<const char*>(index.data()+at),n);at+=n;
            std::uint32_t bytes=0,offset=0;std::memcpy(&bytes,index.data()+at,4);std::memcpy(&offset,index.data()+at+8,4);at+=12;
            if(name!="World.inc" && name!="defineWorld.h")continue;
            const auto data=decode(offset,bytes);if(data.empty() || out.contains(name))return {};
            std::string text;
            if(data.size()>=2 && data[0]==255 && data[1]==254) {
                if(data.size()%2)return {};
                for(std::size_t j=2;j<data.size();j+=2)text+=data[j+1]?'?':static_cast<char>(data[j]);
            }else text.assign(data.begin(),data.end());
            out.emplace(name,std::move(text));
        }
        return at==index.size()?out:std::map<std::string,std::string>{};
    }
    const Tile* tile(unsigned x,unsigned z) {
        if(x>=world_.width || z>=world_.depth)return nullptr;
        const auto key=z*world_.width+x;
        if(auto it=tiles_.find(key);it!=tiles_.end()){it->second.use=++clock_;return it->second.heights.empty()?nullptr:&it->second;}
        if(tiles_.size()==64) {
            auto oldest=tiles_.begin();for(auto it=tiles_.begin();it!=tiles_.end();++it)if(it->second.use<oldest->second.use)oldest=it;
            tiles_.erase(oldest);
        }
        auto& result=tiles_[key];result.use=++clock_;char suffix[32];std::snprintf(suffix,sizeof suffix,"%02u-%02u.lnd",x,z);
        std::ifstream file(directory_/(folder_+suffix),std::ios::binary);std::array<std::uint32_t,3> header{};
        if(!file.read(reinterpret_cast<char*>(header.data()),12) || header[0]<1 || header[0]>3 || header[1]!=x || header[2]!=z)return nullptr;
        result.heights.resize(129*129);
        if(!file.read(reinterpret_cast<char*>(result.heights.data()),result.heights.size()*4)){result.heights.clear();return nullptr;}
        for(float value:result.heights)if(!std::isfinite(value) || value< -1000 || value>=5000){result.heights.clear();return nullptr;}
        return &result;
    }
public:
    void clear(){world_={};tiles_.clear();folder_.clear();directory_.clear();clock_=0;}
    void directory(std::filesystem::path path,std::string folder,TerrainWorld world) {
        clear();directory_=std::move(path);folder_=std::move(folder);world_=world;
    }
    bool open(const std::filesystem::path& root,TerrainWorld world) {
        clear();if(!world.valid())return false;
        const auto files=resources(root/L"Data.res");if(!files.contains("World.inc") || !files.contains("defineWorld.h"))return false;
        std::map<std::string,std::uint32_t> ids;std::istringstream lines(files.at("defineWorld.h"));std::string line;std::smatch match;
        const std::regex definition(R"(^\s*#define\s+(WI_\w+)\s+(0[xX][0-9a-fA-F]+|[0-9]+)\b)");
        while(std::getline(lines,line))if(std::regex_search(line,match,definition)) {
            try{const auto id=std::stoull(match[2].str(),nullptr,0);if(id<=UINT32_MAX)ids[match[1].str()]=static_cast<std::uint32_t>(id);}catch(...){}
        }
        lines=std::istringstream(files.at("World.inc"));const std::regex entry("^\\s*(WI_\\w+)\\s+\"([A-Za-z0-9_]+)\"");
        while(std::getline(lines,line))if(std::regex_search(line,match,entry)) {
            const auto found=ids.find(match[1].str());if(found!=ids.end() && found->second==world.id){directory(root/L"World"/match[2].str(),match[2].str(),world);return true;}
        }
        return false;
    }
    bool height(LeashPoint point,float& out) {
        if(!world_.valid() || !ftools::valid(point) || point.x<0 || point.z<0 || point.x>=world_.width*128.f*world_.scale || point.z>=world_.depth*128.f*world_.scale)return false;
        const float gx=point.x/world_.scale,gz=point.z/world_.scale;const unsigned tx=unsigned(gx)/128,tz=unsigned(gz)/128;
        const auto* data=tile(tx,tz);if(!data)return false;
        const float lx=gx-tx*128,lz=gz-tz*128;const unsigned ix=unsigned(lx),iz=unsigned(lz);float h[4];
        for(unsigned i=0;i<4;++i){const float value=data->heights[ix+(i&1)+(iz+(i>>1))*129];h[i]=value>=1000?value-int(value/1000)*1000:value;}
        const float dx=lx-ix,dz=lz-iz;
        out=dx+dz<=1?h[0]+dx*(h[1]-h[0])+dz*(h[2]-h[0]):h[3]+(1-dx)*(h[2]-h[3])+(1-dz)*(h[1]-h[3]);
        return std::isfinite(out);
    }
};
struct GroundSegment {LeashPoint a{},b{};float ay=0,by=0;};
struct GroundContour {
    std::array<GroundSegment,2048> segments{};
    std::size_t count=0;
    bool incomplete=false;
    bool available=false;
};
template<class Height> GroundContour groundContour(const LeashFrame& frame,float radius,Height&& height) {
    GroundContour out;out.available=true;const auto region=leashRegion(frame,radius);if(region.count<3)return out;
    float perimeter=0;for(std::size_t i=0;i<region.count;++i)perimeter+=distance(region.points[i],region.points[(i+1)%region.count]);
    const float spacing=std::max(1.f,perimeter/std::max(1.f,float(out.segments.size()-region.count)));
    for(std::size_t i=0;i<region.count;++i) {
        const auto a=region.points[i],b=region.points[(i+1)%region.count];
        const unsigned steps=std::max(1u,unsigned(std::ceil(distance(a,b)/spacing)));
        LeashPoint previous=a;float py=0;bool known=height(a,py);
        for(unsigned j=1;j<=steps;++j) {
            const float t=float(j)/steps;const LeashPoint next{a.x+(b.x-a.x)*t,a.z+(b.z-a.z)*t};float y=0;const bool valid=height(next,y);
            if(known && valid && std::isfinite(py) && std::isfinite(y)) {
                if(out.count==out.segments.size()){out.incomplete=true;return out;}
                out.segments[out.count++]={previous,next,py+.12f,y+.12f};
            }else out.incomplete=true;
            previous=next;py=y;known=valid;
        }
    }
    return out;
}
}
