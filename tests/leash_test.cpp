#include "leash.hpp"
#include "leash_world.hpp"
#include "settings.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
using namespace ftools;
int main(int argc,char** argv) {
    assert(argc==2);
    LeashTracker tracker;
    assert(!tracker.hit(0,1,{0,0},0));
    assert(!tracker.hit(1,1,{std::numeric_limits<float>::infinity(),0},0));
    assert(tracker.hit(1,101,{0,0},10));
    auto& frame=tracker.frame();frame.available=true;
    frame.mobs[0].position={110,0};
    auto summary=summarize(frame,120);assert(summary.known && summary.remaining==10);
    assert(tracker.hit(1,101,{110,0},11));
    assert(frame.count==1 && frame.mobs[0].anchor.x==0 && summarize(frame,120).remaining==10);
    assert(tracker.hit(1,101,{110,0},11,true));frame.player={110,0};
    assert(summarize(frame,120).remaining==120);
    assert(tracker.hit(2,102,{170,0},11));
    frame.mobs[1].position={295,0};
    summary=summarize(frame,120);assert(summary.limiting==1 && summary.remaining==-5);
    auto region=leashRegion(frame,120);assert(region.count>=3);
    for(std::size_t i=0;i<region.count;++i)assert(distance(region.points[i],region.points[(i+1)%region.count])>=.0001f);
    for(std::size_t i=0;i<region.count;++i)
        for(std::size_t m=0;m<frame.count;++m) assert(distance(region.points[i],frame.mobs[m].anchor)<=120.001f);
    frame.mobs[1].anchor={1000,0};assert(leashRegion(frame,120).count==0);
    tracker.remove(2);assert(frame.count==1);
    assert(tracker.hit(1,999,{5,6},12));assert(frame.count==1 && frame.mobs[0].pointer==999 && frame.mobs[0].anchor.x==5);
    tracker.touch(1,123,40);tracker.expire(42,30);assert(frame.count==1);
    tracker.touch(2,999,42);assert(frame.count==1); // Incoming attacks cannot create targets.
    tracker.touch(1,999,42);tracker.expire(60,30);assert(frame.count==1 && frame.mobs[0].anchor.x==5);
    assert(!tracker.missing(1,60) && frame.count==1 && frame.mobs[0].observed);
    frame.mobs[0].missingAt=-1;assert(!tracker.missing(1,61));
    assert(tracker.missing(1,63) && !frame.count);
    tracker.hit(1,1,{0,0},10);tracker.touch(1,1,39);tracker.expire(69,30);assert(frame.count==1);
    tracker.expire(69.01,30);assert(frame.count==0);
    for(std::uint32_t i=1;i<=64;++i) assert(tracker.hit(i,i,{float(i),0},50));
    assert(!tracker.hit(65,65,{65,0},50) && frame.incomplete);
    tracker.clear();assert(!frame.count && !frame.incomplete && !frame.available);
    tracker.hit(1,1,{0,0},90);tracker.expire(89,30);assert(!frame.count);
    LeashFrame absent;absent.count=1;assert(!summarize(absent,120).known);
    tracker.clear();assert(tracker.encounter(7,107,{20,0},100,true));frame.available=true;
    assert(frame.count==1 && summarize(frame,120).unanchored==1 && !summarize(frame,120).known);
    assert(tracker.hit(7,107,{23,0},101));assert(frame.mobs[0].anchorKnown && frame.mobs[0].anchor.x==23);
    tracker.clear();tracker.hit(1,1,{0,0},0);frame.player={40,0};frame.mobs[0].position=frame.mobs[0].lastSample={30,0};
    assert(!tracker.movement(1,{27,0},3,true,0,99,true));
    assert(!tracker.movement(1,{24,0},4,true,0,99,true));
    assert(!tracker.movement(1,{21,0},5,true,0,99,true));
    assert(tracker.movement(1,{18,0},6,true,0,99,true) && !frame.count);
    assert(!tracker.hit(1,1,{15,0},7));assert(tracker.encounter(1,1,{15,0},7,true) && frame.count==1);
    tracker.clear();tracker.hit(1,1,{0,0},0);frame.player={40,0};
    for(int t=3;t<10;++t)assert(!tracker.movement(1,{float(t*3),0},t,true,99,99,true));
    assert(frame.count==1);tracker.clear();
    tracker.hit(1,1,{0,0},100);frame.available=true;frame.player={119,0};
    assert(summarize(frame,120).remaining==1); // Mob lag must not hide the player's distance.
    frame.count=2;frame.mobs[1]={2,2,{10,0},{15,0},0,true};frame.mobs[0].observed=false;
    region=leashRegion(frame,120);assert(region.count>=3);
    for(std::size_t i=0;i<region.count;++i)assert(distance(region.points[i],{10,0})<=120.001f);
    LeashProjection camera;camera.available=true;camera.width=camera.outputWidth=800;camera.height=camera.outputHeight=600;
    camera.matrix={1,0,0,0, 0,1,0,0, 0,0,1,1, 0,0,-1,0};
    LeashScreenPoint first,last;
    assert(leashProjectSegment(camera,{-10,2},{0,2},0,first,last));
    assert(std::abs(first.x)<.01f && std::abs(last.x-400)<.01f && first.y==300);
    assert(leashProjectSegment(camera,{0,-1},{0,2},0,first,last)); // Crosses the near plane.
    assert(!leashProjectSegment(camera,{0,-2},{0,-1},0,first,last));
    camera.matrix[0]=std::numeric_limits<float>::quiet_NaN();assert(!leashProjectSegment(camera,{0,2},{1,2},0,first,last));
    auto root=std::filesystem::path(argv[1]);std::filesystem::create_directories(root);auto path=root/"settings.ini";
    Settings settings;assert(!settings.leash.enabled);
    settings.language=Language::Russian;settings.leash={true,false,true,true,false,220,45,65,.4f,250,.2f,.7f};
    settings.leash.autoRight=false;settings.leash.worldBoundary=true;settings.leash.followHits=true;
    settings.leash.forgetReturning=false;
    settings.leash.worldWidth=1.25f;settings.leash.worldGlow=.4f;settings.leash.worldPulse=false;
    assert(saveSettings(path,settings));auto loaded=loadSettings(path);
    assert(loaded.language==Language::Russian && loaded.leash.enabled && !loaded.leash.indicator && loaded.leash.map);
    assert(loaded.leash.warningOnly && !loaded.leash.highlight && loaded.leash.radius==220 && loaded.leash.warning==45);
    assert(loaded.leash.retention==65 && loaded.leash.mapSize==250 && std::abs(loaded.leash.opacity-.4f)<.001f);
    assert(std::abs(loaded.leash.x-.2f)<.001f && std::abs(loaded.leash.y-.7f)<.001f);
    assert(!loaded.leash.autoRight && loaded.leash.worldBoundary && loaded.leash.followHits);
    assert(!loaded.leash.forgetReturning);
    assert(loaded.leash.worldWidth==1.25f && loaded.leash.worldGlow==.4f && !loaded.leash.worldPulse);
    {std::ofstream out(path);out<<"language=ru\nleash.enabled=broken\nleash.radius=-5\nleash.warning=5000\nleash.retention=999\nleash.opacity=-1\nleash.mapSize=9999\n";}
    loaded=loadSettings(path);assert(!loaded.leash.enabled && loaded.language==Language::Russian);
    assert(loaded.leash.radius==10 && loaded.leash.warning==10 && loaded.leash.retention==120 && loaded.leash.mapSize==300);
    loaded.leash.radius=std::numeric_limits<float>::quiet_NaN();sanitize(loaded);assert(loaded.leash.radius==120);
    std::cout<<"Pack anchors, combat retention, read grace, conservative margins, region, clipped projection and persistence passed\n";
}
