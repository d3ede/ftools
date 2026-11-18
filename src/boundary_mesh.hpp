#pragma once
#include "terrain.hpp"
#include <bit>
#include <vector>

namespace ftools {
struct BoundaryVertex {
    float x=0,y=0,z=0;
    std::uint32_t color=0;
    float core=0,glow=0,along=0;
};
struct BoundaryStyle {float red=0,green=0,blue=0,intensity=1,glow=.7f,time=0;bool pulse=true;};
inline BoundaryStyle boundaryStyle(float remaining,float warning,float opacity,float glow,bool pulse,double time) {
    warning=std::max(1.f,warning);
    const float caution=std::clamp((2*warning-remaining)/warning,0.f,1.f),danger=std::clamp((warning-remaining)/warning,0.f,1.f);
    const auto channel=[&](float green,float amber,float red){return (green+(amber-green)*caution)*(1-danger)+red*danger;};
    return {channel(.40f,.98f,1.f),channel(.91f,.72f,.24f),channel(.68f,.22f,.20f),std::clamp(opacity,0.f,1.f),std::clamp(glow,0.f,1.f),static_cast<float>(std::fmod(std::max(0.,time),1000.)),pulse};
}
class BoundaryMesh {
    std::uint64_t signature_=0;
public:
    std::vector<BoundaryVertex> vertices;
    bool incomplete=false;
    void clear(){vertices.clear();signature_=0;incomplete=false;}
    template<class Height> void update(const GroundContour& contour,float width,Height&& height) {
        if(contour.count>contour.segments.size() || !std::isfinite(width) || width<=0){clear();return;}
        if(!std::isfinite(width) || width<.1f || width>4 || !contour.available || !contour.count){clear();return;}
        std::uint64_t signature=1469598103934665603ull;
        auto hash=[&](float value){signature^=std::bit_cast<std::uint32_t>(value);signature*=1099511628211ull;};
        hash(width);for(std::size_t i=0;i<contour.count;++i){const auto& line=contour.segments[i];for(float value:{line.a.x,line.a.z,line.b.x,line.b.z,line.ay,line.by})hash(value);}
        if(signature==signature_)return;
        clear();signature_=signature;incomplete=contour.incomplete;vertices.reserve(contour.count*36);
        constexpr std::array offsets{-2.4f,-.5f,-.22f,0.f,.22f,.5f,2.4f};
        constexpr std::array core{0.f,0.f,.65f,1.f,.65f,0.f,0.f},glow{0.f,.22f,.10f,0.f,.10f,.22f,0.f};
        auto normal=[](const GroundSegment& line){const float length=distance(line.a,line.b);return length>.0001f?LeashPoint{-(line.b.z-line.a.z)/length,(line.b.x-line.a.x)/length}:LeashPoint{};};
        auto join=[](LeashPoint a,LeashPoint b) {LeashPoint n{a.x+b.x,a.z+b.z};const float length=std::hypot(n.x,n.z);
            if(length<.001f)return b;n.x/=length;n.z/=length;const float scale=std::min(1.5f,1/std::max(.2f,n.x*b.x+n.z*b.z));return LeashPoint{n.x*scale,n.z*scale};};
        float along=0;
        for(std::size_t i=0;i<contour.count;++i) {
            const auto& line=contour.segments[i];const float length=distance(line.a,line.b);if(length<.0001f)continue;
            auto left=normal(line),right=left;
            const auto& previous=contour.segments[(i+contour.count-1)%contour.count];const auto& next=contour.segments[(i+1)%contour.count];
            if(distance(previous.b,line.a)<.001f)left=join(normal(previous),left);
            if(distance(line.b,next.a)<.001f)right=join(right,normal(next));
            std::array<BoundaryVertex,7> a{},b{};std::array<bool,7> validA{},validB{};
            for(unsigned n=0;n<7;++n) {
                const float offset=offsets[n]*width;const LeashPoint pa{line.a.x+left.x*offset,line.a.z+left.z*offset},pb{line.b.x+right.x*offset,line.b.z+right.z*offset};float ay=0,by=0;
                validA[n]=height(pa,ay) && std::isfinite(ay);validB[n]=height(pb,by) && std::isfinite(by);
                a[n]={pa.x,ay+.035f,pa.z,0,core[n],glow[n],along};b[n]={pb.x,by+.035f,pb.z,0,core[n],glow[n],along+length};
            }
            for(unsigned n=0;n<6;++n) {
                if(!validA[n] || !validA[n+1] || !validB[n] || !validB[n+1]){incomplete=true;continue;}
                for(const auto& vertex:{a[n],b[n],b[n+1],a[n],b[n+1],a[n+1]})vertices.push_back(vertex);
            }
            along+=length;
        }
    }
    void tint(const BoundaryStyle& style) {
        auto byte=[](float value){return std::uint32_t(std::lround(std::clamp(value,0.f,1.f)*255));};
        std::array<float,2> positions{-1,-2},waves{};unsigned slot=0;
        auto pulse=[&](float along){
            if(!style.pulse)return 1.f;
            for(unsigned i=0;i<2;++i)if(positions[i]==along)return waves[i];
            const auto i=slot++%2;positions[i]=along;waves[i]=.78f+.22f*std::sin(along*.10f-style.time*2.6f);return waves[i];
        };
        for(auto& vertex:vertices) {
            const float wave=pulse(vertex.along);
            const float alpha=style.intensity*wave*(vertex.core*.9f+vertex.glow*style.glow);
            const float white=vertex.core*.27f;
            vertex.color=(byte(alpha)<<24)|(byte(style.red+(1-style.red)*white)<<16)|(byte(style.green+(1-style.green)*white)<<8)|byte(style.blue+(1-style.blue)*white);
        }
    }
};
}
