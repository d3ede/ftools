#pragma once
#include "terrain.hpp"
#include <bit>
#include <numbers>
#include <vector>

namespace ftools {
struct BoundaryVertex {
    float x=0,y=0,z=0;
    std::uint32_t color=0;
    float core=0,glow=0,along=0;
};
struct BoundaryStyle {float red=0,green=0,blue=0,intensity=1,glow=.7f,phase=0;bool pulse=true;};
inline BoundaryStyle boundaryStyle(float remaining,float warning,float opacity,float glow,bool pulse,double time) {
    warning=std::max(1.f,warning);
    const float caution=std::clamp((2*warning-remaining)/warning,0.f,1.f),danger=std::clamp((warning-remaining)/warning,0.f,1.f);
    const auto channel=[&](float green,float amber,float red){return (green+(amber-green)*caution)*(1-danger)+red*danger;};
    constexpr double period=2*std::numbers::pi/1.2;
    return {channel(.52f,1.f,1.f),channel(.94f,.73f,.26f),channel(.30f,.16f,.12f),std::clamp(opacity,0.f,1.f),std::clamp(glow,0.f,1.f),static_cast<float>(std::fmod(std::max(0.,time),period)*1.2),pulse};
}
class BoundaryMesh {
    static constexpr std::array Offsets{-.27f,-.14f,0.f,.13f,.30f,.53f,.83f};
    static constexpr std::array Core{0.f,.16f,.80f,.47f,.05f,0.f,0.f};
    static constexpr std::array Glow{0.f,.04f,.16f,.25f,.18f,.06f,0.f};
    static constexpr std::size_t VerticesPerSegment=(Offsets.size()-1)*6;
    std::uint64_t signature_=0;
    float phasePerUnit_=0;

    static LeashPoint normal(const GroundSegment& segment,float length) {
        if(length<.0001f || !std::isfinite(length))return {};
        return {-(segment.b.z-segment.a.z)/length,(segment.b.x-segment.a.x)/length};
    }

    static LeashPoint join(LeashPoint a,LeashPoint b) {
        LeashPoint n{a.x+b.x,a.z+b.z};
        const float length=std::hypot(n.x,n.z);
        if(length<.001f)return b;
        n.x/=length;
        n.z/=length;
        const float scale=std::min(1.5f,1/std::max(.2f,n.x*b.x+n.z*b.z));
        return {n.x*scale,n.z*scale};
    }

public:
    static constexpr std::size_t MaxVertices=GroundContour{}.segments.size()*VerticesPerSegment;
    std::vector<BoundaryVertex> vertices;
    bool incomplete=false;

    void clear() {
        vertices.clear();
        signature_=0;
        phasePerUnit_=0;
        incomplete=false;
    }

    template<class Height> void update(const GroundContour& contour,float width,Height&& height) {
        if(contour.count>contour.segments.size() || !std::isfinite(width) || width<.1f || width>4 || !contour.available || !contour.count) {
            clear();
            return;
        }

        std::uint64_t signature=1469598103934665603ull;
        auto hash=[&](float value){signature^=std::bit_cast<std::uint32_t>(value);signature*=1099511628211ull;};
        hash(width);
        hash(float(contour.incomplete));
        for(std::size_t i=0;i<contour.count;++i) {
            const auto& line=contour.segments[i];
            for(float value:{line.a.x,line.a.z,line.b.x,line.b.z,line.ay,line.by}) {
                if(!std::isfinite(value)){clear();return;}
                hash(value);
            }
        }
        if(signature==signature_)return;
        clear();
        signature_=signature;
        incomplete=contour.incomplete;
        vertices.reserve(contour.count*VerticesPerSegment);

        // Put the bright edge on the boundary and fade gently into the area.
        const auto sample=[&](LeashPoint point,LeashPoint direction,float along,std::size_t lane,BoundaryVertex& vertex) {
            const float offset=Offsets[lane]*width;
            const LeashPoint p{point.x+direction.x*offset,point.z+direction.z*offset};
            float altitude=0;
            if(!height(p,altitude) || !std::isfinite(altitude))return false;
            vertex={p.x,altitude+.035f,p.z,0,Core[lane],Glow[lane],along};
            return true;
        };

        float along=0;
        for(std::size_t i=0;i<contour.count;++i) {
            const auto& line=contour.segments[i];
            const float length=distance(line.a,line.b);
            if(!std::isfinite(along+length)){clear();return;}
            if(length<.0001f)continue;
            const auto perpendicular=normal(line,length);
            auto left=perpendicular,right=perpendicular;
            const auto& prior=contour.segments[(i+contour.count-1)%contour.count];
            const auto& next=contour.segments[(i+1)%contour.count];
            if(distance(prior.b,line.a)<.001f)left=join(normal(prior,distance(prior.a,prior.b)),perpendicular);
            if(distance(line.b,next.a)<.001f)right=join(perpendicular,normal(next,distance(next.a,next.b)));

            std::array<BoundaryVertex,Offsets.size()> a{},b{};
            std::array<bool,Offsets.size()> validA{},validB{};
            for(std::size_t k=0;k<Offsets.size();++k) {
                validA[k]=sample(line.a,left,along,k,a[k]);
                validB[k]=sample(line.b,right,along+length,k,b[k]);
            }
            for(std::size_t k=0;k+1<Offsets.size();++k) {
                if(!validA[k] || !validA[k+1] || !validB[k] || !validB[k+1]) {
                    incomplete=true;
                    continue;
                }
                for(const auto& vertex:{a[k],b[k],b[k+1],a[k],b[k+1],a[k+1]})vertices.push_back(vertex);
            }
            along+=length;
        }
        if(along>0) {
            // Whole periods keep the glints continuous across a closed contour's seam.
            const float count=std::clamp(std::round(along/12),3.f,64.f);
            phasePerUnit_=2*std::numbers::pi_v<float>*count/along;
        }
    }

    void tint(const BoundaryStyle& style) {
        const auto byte=[](float value){return std::uint32_t(std::lround(std::clamp(value,0.f,1.f)*255));};
        std::array<float,2> positions{-1,-2},highlights{};
        std::size_t next=0;
        auto highlightAt=[&](float along) {
            for(std::size_t i=0;i<positions.size();++i)if(positions[i]==along)return highlights[i];
            const float phase=along*phasePerUnit_;
            const float wave=.5f+.5f*std::cos(phase+(style.pulse?style.phase:0.f));
            const float peak=wave*wave*wave;
            const float variation=.72f+.28f*std::cos(phase*2);
            positions[next]=along;
            highlights[next]=peak*variation;
            next=1-next;
            return peak*variation;
        };

        for(auto& vertex:vertices) {
            const float highlight=highlightAt(vertex.along)*style.glow;
            const float alpha=style.intensity*(vertex.core*(.51f+.29f*highlight)+vertex.glow*style.glow);
            const float white=vertex.core*(.12f+.24f*highlight);
            vertex.color=(byte(alpha)<<24)|(byte(style.red+(1-style.red)*white)<<16)|
                (byte(style.green+(1-style.green)*white)<<8)|byte(style.blue+(1-style.blue)*white);
        }
    }
};
}
