#pragma once
#include "placement.hpp"
namespace ftools {
struct HudBounds {
    float width=0,height=0,leftTop=0,leftBottom=0;
    bool known=false;
};
struct AutoLeftLayout {
    std::array<OverlayPosition,3> positions{};
    std::array<float,3> heights{};
    bool limited=false;
};
inline AutoLeftLayout autoLeftLayout(float width,float height,float scale,std::array<float,3> requested,
                                    std::array<bool,3> visible,const HudBounds& hud) {
    AutoLeftLayout result;
    if(width<=0 || height<=0 || !std::isfinite(width) || !std::isfinite(height) || !std::isfinite(scale) || scale<=0) return result;
    const float gap=8*scale;
    const bool measured=hud.known && std::isfinite(hud.width) && std::isfinite(hud.height) && std::isfinite(hud.leftTop) && std::isfinite(hud.leftBottom) &&
        hud.width>0 && hud.height>0 && hud.leftTop>=0 && hud.leftBottom>hud.leftTop && hud.leftBottom<=hud.height;
    const float hudTop=std::clamp(measured ? hud.leftTop/hud.height*height+gap : 96*scale,0.f,height);
    float top=std::clamp(std::max(height*.32f,hudTop),0.f,height);
    const float bottom=std::clamp(measured ? hud.leftBottom/hud.height*height-gap : height-gap,hudTop,height);
    float total=0; unsigned count=0;
    for(size_t i=0;i<3;++i) if(visible[i]) { requested[i]=std::max(0.f,requested[i]); total+=requested[i]; ++count; }
    const float gaps=count>1 ? gap*(count-1) : 0;
    if(total+gaps>bottom-top) top=std::max(hudTop,bottom-total-gaps);
    const float available=std::max(0.f,bottom-top-gaps);
    const float ratio=total>0 ? std::min(1.f,available/total) : 0;
    result.limited=ratio<1 && count;
    float y=top;
    for(size_t i:{size_t(2),size_t(0),size_t(1)}) {
        result.positions[i]={std::min(4*scale,width*.5f)/width,y/height};
        if(!visible[i]) continue;
        result.heights[i]=requested[i]*ratio;
        if(result.heights[i]<(i==2 ? 24 : 29)*scale) result.heights[i]=0;
        y+=result.heights[i]+gap;
    }
    return result;
}
}
