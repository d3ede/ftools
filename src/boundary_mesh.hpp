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
    return {channel(.52f,1.f,1.f),channel(.94f,.73f,.20f),channel(.18f,.12f,.08f),std::clamp(opacity,0.f,1.f),std::clamp(glow,0.f,1.f),static_cast<float>(std::fmod(std::max(0.,time),1000.)),pulse};
}
class BoundaryMesh {
    std::uint64_t signature_=0;
public:
    static constexpr std::size_t MaxVertices=131040;
    std::vector<BoundaryVertex> vertices;
    bool incomplete=false;
    void clear(){vertices.clear();signature_=0;incomplete=false;}
    template<class Height> void update(const GroundContour& contour,float width,Height&& height) {
        if(contour.count>contour.segments.size() || !std::isfinite(width) || width<.1f || width>4 || !contour.available || !contour.count){clear();return;}
        std::uint64_t signature=1469598103934665603ull;
        auto hash=[&](float value){signature^=std::bit_cast<std::uint32_t>(value);signature*=1099511628211ull;};
        hash(width);hash(float(contour.incomplete));for(std::size_t i=0;i<contour.count;++i){const auto& line=contour.segments[i];for(float value:{line.a.x,line.a.z,line.b.x,line.b.z,line.ay,line.by}){if(!std::isfinite(value)){clear();return;}hash(value);}}
        if(signature==signature_)return;
        clear();signature_=signature;incomplete=contour.incomplete;vertices.reserve(contour.count*36);
        // A narrow double rule encloses the glyphs, like a ground spell seal.
        constexpr std::array offsets{-1.08f,-.82f,-.69f,0.f,.69f,.82f,1.08f};
        constexpr std::array core{0.f,.82f,.04f,0.f,.04f,.82f,0.f},glow{0.f,.08f,.06f,.15f,.06f,.08f,0.f};
        auto normal=[](const GroundSegment& line){const float length=distance(line.a,line.b);return length>.0001f?LeashPoint{-(line.b.z-line.a.z)/length,(line.b.x-line.a.x)/length}:LeashPoint{};};
        auto join=[](LeashPoint a,LeashPoint b) {LeashPoint n{a.x+b.x,a.z+b.z};const float length=std::hypot(n.x,n.z);
            if(length<.001f)return b;n.x/=length;n.z/=length;const float scale=std::min(1.5f,1/std::max(.2f,n.x*b.x+n.z*b.z));return LeashPoint{n.x*scale,n.z*scale};};
        struct Sweep {float start,length;LeashPoint left,right;std::size_t index;};
        std::vector<Sweep> sweep;sweep.reserve(contour.count);float along=0;
        for(std::size_t i=0;i<contour.count;++i) {
            const auto& line=contour.segments[i];const float length=distance(line.a,line.b);
            if(!std::isfinite(length) || !std::isfinite(along+length)){clear();return;}if(length<.0001f)continue;
            auto left=normal(line),right=left;
            const auto& previous=contour.segments[(i+contour.count-1)%contour.count];const auto& next=contour.segments[(i+1)%contour.count];
            if(distance(previous.b,line.a)<.001f)left=join(normal(previous),left);
            if(distance(line.b,next.a)<.001f)right=join(right,normal(next));
            sweep.push_back({along,length,left,right,i});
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
        if(sweep.empty())return;
        // Map original vector ornaments along the actual path. Every stroke edge
        // samples terrain, including at bends; gaps never acquire a flat decal.
        auto surface=[&](LeashPoint uv,float coreWeight,BoundaryVertex& vertex,std::size_t& index) {
            if(uv.x<0 || uv.x>along)return false;
            auto found=std::lower_bound(sweep.begin(),sweep.end(),uv.x,[](const Sweep& step,float s){return step.start+step.length<s;});
            if(found==sweep.end())return false;
            const float t=std::clamp((uv.x-found->start)/found->length,0.f,1.f);const auto& line=contour.segments[found->index];
            const LeashPoint p{line.a.x+(line.b.x-line.a.x)*t+(found->left.x+(found->right.x-found->left.x)*t)*uv.z,
                line.a.z+(line.b.z-line.a.z)*t+(found->left.z+(found->right.z-found->left.z)*t)*uv.z};
            float y=0;if(!height(p,y) || !std::isfinite(y)){incomplete=true;return false;}
            vertex={p.x,y+.035f,p.z,0,coreWeight,0,uv.x};index=found->index;return true;
        };
        auto connected=[&](std::size_t first,std::size_t last) {
            if(first>last)std::swap(first,last);
            for(auto i=first;i<last;++i)if(distance(contour.segments[i].b,contour.segments[i+1].a)>.001f)return false;
            return true;
        };
        auto stroke=[&](LeashPoint a,LeashPoint b,float strength=.7f) {
            const float length=distance(a,b);if(length<.0001f)return;
            const unsigned steps=unsigned(std::clamp(std::ceil(length/std::max(.15f,width*.5f)),1.f,16.f));
            const LeashPoint n{-(b.z-a.z)/length*width*.075f,(b.x-a.x)/length*width*.075f};
            constexpr std::array edge{-1.f,-.3f,.3f,1.f},ink{0.f,1.f,1.f,0.f};
            for(unsigned step=0;step<steps;++step) {
                std::array<BoundaryVertex,4> left{},right{};std::array<bool,4> validL{},validR{};std::array<std::size_t,4> indexL{},indexR{};
                const float t=float(step)/steps,u=float(step+1)/steps;
                for(unsigned k=0;k<4;++k){validL[k]=surface({a.x+(b.x-a.x)*t+n.x*edge[k],a.z+(b.z-a.z)*t+n.z*edge[k]},ink[k]*strength,left[k],indexL[k]);
                    validR[k]=surface({a.x+(b.x-a.x)*u+n.x*edge[k],a.z+(b.z-a.z)*u+n.z*edge[k]},ink[k]*strength,right[k],indexR[k]);}
                for(unsigned k=0;k<3;++k) {
                    if(!validL[k] || !validL[k+1] || !validR[k] || !validR[k+1])continue;
                    const auto first=std::min({indexL[k],indexL[k+1],indexR[k],indexR[k+1]}),last=std::max({indexL[k],indexL[k+1],indexR[k],indexR[k+1]});
                    if(!connected(first,last)){incomplete=true;continue;}
                    if(vertices.size()+6>MaxVertices)return;
                    for(const auto& vertex:{left[k],right[k],right[k+1],left[k],right[k+1],left[k+1]})vertices.push_back(vertex);
                }
            }
        };
        const unsigned glyphs=unsigned(std::clamp(along/(width*2.4f),1.f,128.f));const float spacing=along/glyphs;
        for(unsigned i=0;i<glyphs;++i) {
            const float center=(i+.5f)*spacing,sx=std::min(width*.52f,spacing*.28f),sz=width*.47f;
            auto mark=[&](float ax,float az,float bx,float bz){stroke({center+ax*sx,az*sz},{center+bx*sx,bz*sz},.68f);};
            switch(i%4) {
            case 0:mark(-1,-1,-1,1);mark(-1,1,1,.15f);mark(-1,-.15f,1,-1);break;
            case 1:mark(0,-1,-1,0);mark(-1,0,0,1);mark(0,1,1,0);mark(1,0,0,-1);break;
            case 2:mark(-1,-1,1,-1);mark(1,-1,-.4f,1);mark(-.4f,1,1,1);break;
            case 3:mark(-1,-1,0,1);mark(0,1,1,-1);mark(-.5f,0,.5f,0);break;
            }
        }
        if(along>=width*20)for(unsigned i=0;i<8;++i) {
            const float center=(i+.5f)*along/8,sx=std::min(width*1.45f,along/40);
            auto accent=[&](float ax,float az,float bx,float bz){stroke({center+ax*sx,az*width},{center+bx*sx,bz*width},.82f);};
            accent(-1,-.82f,0,-2.65f);accent(0,-2.65f,1,-.82f);accent(-1,-.82f,1,-.82f);
            accent(-.48f,-1.12f,0,-2.03f);accent(0,-2.03f,.48f,-1.12f);
        }
    }
    void tint(const BoundaryStyle& style) {
        auto byte=[](float value){return std::uint32_t(std::lround(std::clamp(value,0.f,1.f)*255));};
        const float wave=style.pulse?.9f+.1f*std::sin(style.time*1.5f):1.f;
        for(auto& vertex:vertices) {
            const float alpha=style.intensity*wave*(vertex.core*.78f+vertex.glow*style.glow);
            const float white=vertex.core*.10f;
            vertex.color=(byte(alpha)<<24)|(byte(style.red+(1-style.red)*white)<<16)|(byte(style.green+(1-style.green)*white)<<8)|byte(style.blue+(1-style.blue)*white);
        }
    }
};
}
