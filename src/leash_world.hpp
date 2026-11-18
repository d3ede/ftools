#pragma once
#include "leash.hpp"

namespace ftools {
// Coherent world-render snapshot, independent of later UI/device transforms.
struct LeashProjection {
    std::array<float,16> matrix{};
    std::array<float,16> view{},projection{};
    float x=0,y=0,width=0,height=0,outputWidth=0,outputHeight=0;
    float nearDepth=0,farDepth=1;
    bool available=false;
};
struct LeashScreenPoint {float x=0,y=0;};
inline bool leashProjectSegment(const LeashProjection& view,LeashPoint a,LeashPoint b,float height,float endHeight,
                                LeashScreenPoint& first,LeashScreenPoint& last) {
    if(!view.available || !valid(a) || !valid(b) || !std::isfinite(height) || !std::isfinite(endHeight) ||
       view.width<=0 || view.height<=0 || view.outputWidth<=0 || view.outputHeight<=0) return false;
    for(float value:{view.x,view.y,view.width,view.height,view.outputWidth,view.outputHeight})if(!std::isfinite(value))return false;
    using Clip=std::array<float,4>;
    auto transform=[&](LeashPoint p,float y) {Clip c{};for(int i=0;i<4;++i)c[i]=p.x*view.matrix[i]+y*view.matrix[4+i]+p.z*view.matrix[8+i]+view.matrix[12+i];return c;};
    auto start=transform(a,height),end=transform(b,endHeight);
    for(float value:start) if(!std::isfinite(value)) return false;
    for(float value:end) if(!std::isfinite(value)) return false;
    // Clip segments at the near/far planes and screen edges before dividing by W.
    auto plane=[](const Clip& p,int n) {
        switch(n){case 0:return p[3]-.001f;case 1:return p[2];case 2:return p[3]-p[2];
        case 3:return p[3]+p[0];case 4:return p[3]-p[0];case 5:return p[3]+p[1];default:return p[3]-p[1];}
    };
    for(int n=0;n<7;++n) {
        const float da=plane(start,n),db=plane(end,n);
        if(da<0 && db<0) return false;
        if((da<0)!=(db<0)) {const float t=da/(da-db);Clip hit{};
            for(int i=0;i<4;++i)hit[i]=start[i]+(end[i]-start[i])*t;
            if(da<0)start=hit;else end=hit;
        }
    }
    auto screen=[&](const Clip& p) {return LeashScreenPoint{view.x+(1+p[0]/p[3])*view.width*.5f,view.y+(1-p[1]/p[3])*view.height*.5f};};
    first=screen(start);last=screen(end);return true;
}
inline bool leashProjectSegment(const LeashProjection& view,LeashPoint a,LeashPoint b,float height,LeashScreenPoint& first,LeashScreenPoint& last) {
    return leashProjectSegment(view,a,b,height,height,first,last);
}
}
