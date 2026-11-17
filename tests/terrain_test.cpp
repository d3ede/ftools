#include "terrain.hpp"
#include "leash_world.hpp"
#include <cassert>
#include <iostream>
using namespace ftools;
template<class T> void append(std::vector<unsigned char>& data,const T& value) {
    const auto* first=reinterpret_cast<const unsigned char*>(&value);data.insert(data.end(),first,first+sizeof value);
}
void resource(const std::filesystem::path& path) {
    const std::array<std::string,2> names{"defineWorld.h","World.inc"},texts{"#define WI_TEST 1\n","WI_TEST \"Test\"\n"};
    std::vector<unsigned char> index(7);append(index,std::uint16_t{2});
    const unsigned length=9+2*(2+12)+names[0].size()+names[1].size();unsigned offset=6+length;
    for(unsigned i=0;i<2;++i){append(index,std::uint16_t(names[i].size()));index.insert(index.end(),names[i].begin(),names[i].end());append(index,unsigned(texts[i].size()));append(index,0u);append(index,offset);offset+=texts[i].size();}
    assert(index.size()==length);std::vector<unsigned char> bytes{0x6b,1};append(bytes,length);
    auto encode=[&](unsigned char value){const auto swapped=static_cast<unsigned char>((value>>4)|(value<<4));return static_cast<unsigned char>(~(swapped^0x6b));};
    for(auto value:index)bytes.push_back(encode(value));for(const auto& text:texts)for(unsigned char value:text)bytes.push_back(encode(value));
    std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
}
int main(int argc,char** argv) {
    assert(argc==2 || argc==3);const auto root=std::filesystem::path(argv[1]);std::filesystem::create_directories(root/"World"/"Test");
    auto save=[&](float flags=0){std::ofstream file(root/"World"/"Test"/"Test00-00.lnd",std::ios::binary|std::ios::trunc);std::array<unsigned,3> header{3,0,0};file.write(reinterpret_cast<const char*>(header.data()),12);
        for(unsigned z=0;z<129;++z)for(unsigned x=0;x<129;++x){const float y=100+.1f*x+.2f*z+flags;file.write(reinterpret_cast<const char*>(&y),4);}};
    resource(root/"Data.res");save();TerrainHeight terrain;const TerrainWorld world{1,1,1,4};assert(terrain.open(root,world));float y=0;
    assert(terrain.height({10,14},y) && std::abs(y-100.95f)<.0001f);
    assert(terrain.height({11,15},y) && std::abs(y-101.025f)<.0001f);
    assert(!terrain.height({512,10},y) && !terrain.height({-1,0},y));
    for(float flags:{1000.f,2000.f,3000.f}){save(flags);assert(terrain.open(root,world));assert(terrain.height({10,14},y) && std::abs(y-100.95f)<.001f);}
    assert(!terrain.open(root,{1,0,1,4}));assert(!terrain.open(root,{2,1,1,4}));
    {std::ofstream file(root/"World"/"Test"/"Test00-00.lnd",std::ios::binary|std::ios::trunc);file<<"invalid";}
    assert(terrain.open(root,world));assert(!terrain.height({10,14},y));
    LeashFrame frame;frame.available=true;frame.count=1;frame.mobs[0]={1,1,{200,200},{200,200},0,true};frame.player={200,200};
    auto slope=[](LeashPoint p,float& height){height=p.x*.1f+p.z*.2f;return true;};
    const auto contour=groundContour(frame,120,slope);assert(contour.count>300 && !contour.incomplete);
    for(std::size_t i=0;i<contour.count;++i){const auto& edge=contour.segments[i];assert(std::abs(edge.ay-edge.a.x*.1f-edge.a.z*.2f-.12f)<.0001f);assert(std::abs(edge.by-edge.b.x*.1f-edge.b.z*.2f-.12f)<.0001f);assert(distance(edge.a,edge.b)<1.01f);}
    const auto holes=groundContour(frame,120,[](LeashPoint p,float& height){height=10;return p.x>200;});assert(holes.count>0 && holes.count<contour.count && holes.incomplete);
    const auto maximum=groundContour(frame,500,slope);assert(maximum.count>1000 && maximum.count<=maximum.segments.size() && !maximum.incomplete);
    LeashProjection camera;camera.available=true;camera.width=camera.outputWidth=800;camera.height=camera.outputHeight=600;camera.matrix={1,0,0,0,0,1,0,0,0,0,1,1,0,0,-1,0};
    LeashScreenPoint a,b;assert(leashProjectSegment(camera,{0,2},{0,2},0,1,a,b) && a.y>b.y);
    if(argc==3){TerrainHeight actual;assert(actual.open(argv[2],{1,30,30,4}));assert(actual.height({6971.15f,3215.15f},y) && std::abs(y-100)<.1f);frame.player={8430.43f,3478.52f};frame.mobs[0].anchor=frame.mobs[0].position=frame.player;const auto real=groundContour(frame,120,[&](LeashPoint p,float& height){return actual.height(p,height);});assert(real.count>300 && !real.incomplete);float low=1e6f,high=-1e6f;for(std::size_t i=0;i<real.count;++i){low=std::min(low,real.segments[i].ay);high=std::max(high,real.segments[i].ay);}assert(high-low>1);std::cout<<"Actual client ground contour: "<<real.count<<" segments, height range "<<low<<".."<<high<<"\n";}
    std::cout<<"Ground resources, triangle interpolation, terrain flags, missing tiles, contour sampling and sloped projection passed\n";
}
