#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>

namespace ftools {
struct LeashOptions {
    bool enabled=false, indicator=true, map=true, warningOnly=false, highlight=true;
    float radius=120, warning=25, retention=30, opacity=.9f, mapSize=180;
    float x=.78f, y=.20f;
    bool autoRight=true, worldBoundary=false;
    bool followHits=false;
};
struct LeashPoint { float x=0,z=0; };
inline bool valid(LeashPoint p) { return std::isfinite(p.x) && std::isfinite(p.z) && std::abs(p.x)<1000000 && std::abs(p.z)<1000000; }
inline float distance(LeashPoint a,LeashPoint b) { return std::hypot(a.x-b.x,a.z-b.z); }
struct LeashMob {
    std::uint32_t id=0,pointer=0;
    LeashPoint anchor{},position{};
    double hitAt=0;
    bool observed=false;
    double activityAt=0, missingAt=-1;
};
struct LeashFrame {
    static constexpr std::size_t Capacity=64;
    std::array<LeashMob,Capacity> mobs{};
    std::size_t count=0;
    LeashPoint player{};
    float height=0;
    LeashPoint facing{};
    bool facingKnown=false;
    bool available=false, incomplete=false;
};
struct LeashSummary { std::size_t limiting=0; float remaining=0; bool known=false; };
inline LeashSummary summarize(const LeashFrame& frame,float radius) {
    LeashSummary result;
    if(!frame.available || !std::isfinite(radius) || radius<=0) return result;
    for(std::size_t i=0;i<frame.count && i<frame.mobs.size();++i) {
        const auto& mob=frame.mobs[i];
        if(!mob.observed || !valid(mob.position) || !valid(mob.anchor)) continue;
        const float margin=radius-std::max(distance(mob.position,mob.anchor),distance(frame.player,mob.anchor));
        if(!result.known || margin<result.remaining) result={i,margin,true};
    }
    return result;
}
// Bounded history of this player's observed damaging hits, never inferred spawns.
class LeashTracker {
    LeashFrame frame_;
public:
    void clear() { frame_={}; }
    bool hit(std::uint32_t id,std::uint32_t pointer,LeashPoint point,double now,bool followHits=false) {
        if(!id || !pointer || !valid(point) || !std::isfinite(now)) return false;
        for(std::size_t i=0;i<frame_.count;++i) if(frame_.mobs[i].id==id) {
            auto& mob=frame_.mobs[i];
            const auto anchor=followHits || mob.pointer!=pointer ? point : mob.anchor;
            mob={id,pointer,anchor,point,now,true,now}; return true;
        }
        if(frame_.count==frame_.mobs.size()) { frame_.incomplete=true; return false; }
        frame_.mobs[frame_.count++]={id,pointer,point,point,now,true,now}; return true;
    }
    // Incoming combat keeps an existing observation alive without moving its anchor
    // or registering an unrelated attacker as a newly pulled target.
    void touch(std::uint32_t id,std::uint32_t pointer,double now) {
        if(!std::isfinite(now)) return;
        for(std::size_t i=0;i<frame_.count;++i) {
            auto& mob=frame_.mobs[i];
            if(mob.id==id && mob.pointer==pointer) mob.activityAt=std::max(mob.activityAt,now);
        }
    }
    bool missing(std::uint32_t id,double now,float grace=2) {
        for(std::size_t i=0;i<frame_.count;++i) {
            auto& mob=frame_.mobs[i];if(mob.id!=id) continue;
            if(mob.missingAt<0) mob.missingAt=now;
            if(now-mob.missingAt>=grace) {remove(id);return true;}
            break;
        }
        return false;
    }
    void remove(std::uint32_t id) {
        for(std::size_t i=0;i<frame_.count;++i) if(frame_.mobs[i].id==id) {
            frame_.mobs[i]=frame_.mobs[--frame_.count]; return;
        }
    }
    void expire(double now,float retention) {
        for(std::size_t i=0;i<frame_.count;) {
            if(!std::isfinite(now) || now<frame_.mobs[i].activityAt || now-frame_.mobs[i].activityAt>retention) remove(frame_.mobs[i].id);
            else ++i;
        }
    }
    LeashFrame& frame() { return frame_; }
};
// Inscribed polygon intersection: one conservative guide for the whole group.
// This describes possible destinations; it does not predict paths or server aggro.
struct LeashRegion { std::array<LeashPoint,192> points{}; std::size_t count=0; };
inline LeashRegion leashRegion(const LeashFrame& frame,float radius) {
    LeashRegion region;
    if(!summarize(frame,radius).known) return region;
    constexpr int Edges=32;
    constexpr float Pi=3.14159265358979323846f;
    const auto origin=frame.mobs[summarize(frame,radius).limiting].anchor;
    for(int k=0;k<Edges;++k) {const float a=2*Pi*k/Edges;region.points[region.count++]={origin.x+radius*std::cos(a),origin.z+radius*std::sin(a)};}
    for(std::size_t m=0;m<frame.count && region.count;++m) {
        if(!frame.mobs[m].observed) continue;
        const auto anchor=frame.mobs[m].anchor;
        for(int edge=0;edge<Edges && region.count;++edge) {
            const float a=2*Pi*(edge+.5f)/Edges,nx=std::cos(a),nz=std::sin(a);
            const float limit=radius*std::cos(Pi/Edges);
            const auto signedDistance=[&](LeashPoint p){return nx*(p.x-anchor.x)+nz*(p.z-anchor.z)-limit;};
            LeashRegion next;
            auto previous=region.points[region.count-1];float pd=signedDistance(previous);
            for(std::size_t i=0;i<region.count;++i) {
                const auto current=region.points[i];const float cd=signedDistance(current);
                if((pd<=0)!=(cd<=0)) {
                    const float t=pd/(pd-cd);
                    if(next.count==next.points.size()) return {};
                    next.points[next.count++]={previous.x+(current.x-previous.x)*t,previous.z+(current.z-previous.z)*t};
                }
                if(cd<=0) {if(next.count==next.points.size()) return {};next.points[next.count++]=current;}
                previous=current;pd=cd;
            }
            region=next;
        }
    }
    return region;
}
}
