#include "auto_left.hpp"
#include <cassert>
#include <iostream>
using namespace ftools;
int main() {
    HudBounds hud{1920,1080,332,952,true};
    auto layout=autoLeftLayout(1920,1080,1,{142,142},{true,true},hud);
    assert(!layout.limited && layout.positions[0].x*1920==4);
    assert(layout.positions[0].y*1080>=340 && layout.positions[1].y*1080>=490);
    assert(layout.positions[0].y*1080+layout.heights[0]+8<=layout.positions[1].y*1080+.001f);
    assert(layout.positions[1].y*1080+layout.heights[1]<=944.001f);
    auto expanded=autoLeftLayout(1920,1080,1,{242,242},{true,true},hud);
    assert(expanded.positions[1].y>layout.positions[1].y && !expanded.limited);
    auto onlyFarm=autoLeftLayout(1920,1080,1,{142,142},{false,true},hud);
    assert(onlyFarm.heights[0]==0 && onlyFarm.positions[1].y==layout.positions[0].y);
    for(float width:{384.f,640.f,1920.f}) for(float height:{320.f,480.f,1080.f}) {
        for(float top:{0.f,height*.3f,height*.8f}) {
            HudBounds scaled{width,height,top,height-30,true};
            auto result=autoLeftLayout(width,height,.75f,{182,182},{true,true},scaled);
            const float start=result.positions[0].y*height,end=result.positions[1].y*height+result.heights[1];
            assert(start>=top && end<=height-30+.001f);
            assert(result.positions[0].y*height+result.heights[0]<=result.positions[1].y*height+.001f);
        }
    }
    auto tight=autoLeftLayout(640,480,1,{242,242},{true,true},{640,480,300,450,true});
    assert(tight.limited && tight.heights[0]<242 && tight.heights[1]<242);
    assert(tight.positions[1].y*480+tight.heights[1]<=442.001f);
    auto unknown=autoLeftLayout(1280,800,1,{142,142},{true,true},{});
    assert(unknown.positions[0].y*800==256 && !unknown.limited);
    auto lowHud=autoLeftLayout(1920,1080,1,{190,166,28},{true,true,true},{1920,1080,112,952,true});
    assert(lowHud.positions[2].y*1080>=345);
    assert(lowHud.positions[2].y<lowHud.positions[0].y && lowHud.positions[0].y<lowHud.positions[1].y);
    std::cout<<"HUD clearance, left stacking, expansion, hidden widgets and constrained viewport checks passed\n";
}
