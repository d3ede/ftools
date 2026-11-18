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
    bool forgetReturning=true;
    float worldWidth=.75f,worldGlow=.7f;
    bool worldPulse=true;
};
struct LeashPoint { float x=0,z=0; };
struct TerrainWorld {
    std::uint32_t id=0,width=0,depth=0,scale=0;
    bool valid() const {return width && width<=128 && depth && depth<=128 && scale && scale<=32;}
    bool operator==(const TerrainWorld&) const=default;
};
inline bool valid(LeashPoint p) { return std::isfinite(p.x) && std::isfinite(p.z) && std::abs(p.x)<1000000 && std::abs(p.z)<1000000; }
inline float distance(LeashPoint a,LeashPoint b) { return std::hypot(a.x-b.x,a.z-b.z); }
struct LeashMob {
    std::uint32_t id=0,pointer=0;
    LeashPoint anchor{},position{};
    double hitAt=0;
    bool observed=false;
    double activityAt=0, missingAt=-1;
    bool anchorKnown=true;
    double incomingAt=0,returnSince=-1;
    LeashPoint lastSample{},returnStart{},returnPlayer{};
};
struct LeashFrame {
    static constexpr std::size_t Capacity=64;
    std::array<LeashMob,Capacity> mobs{};
    std::size_t count=0;
    LeashPoint player{};
    float height=0;
    LeashPoint facing{};
    bool facingKnown=false;
    TerrainWorld world{};
    bool available=false, incomplete=false,positionGap=false;
};
struct LeashSummary { std::size_t limiting=0; float remaining=0; bool known=false;std::size_t unanchored=0; };
inline LeashSummary summarize(const LeashFrame& frame,float radius) {
    LeashSummary result;
    if(!frame.available || !std::isfinite(radius) || radius<=0) return result;
    for(std::size_t i=0;i<frame.count && i<frame.mobs.size();++i) {
        const auto& mob=frame.mobs[i];
        if(!mob.observed || !valid(mob.position) || !valid(mob.anchor)) continue;
        if(!mob.anchorKnown){++result.unanchored;continue;}
        const float margin=radius-std::max(distance(mob.position,mob.anchor),distance(frame.player,mob.anchor));
        if(!result.known || margin<result.remaining) {result.limiting=i;result.remaining=margin;result.known=true;}
    }
    return result;
}
// Bounded combat observations and confirmed hit anchors, never inferred spawns.
class LeashTracker {
    LeashFrame frame_;
    struct Departed {std::uint32_t id=0,pointer=0;double until=0;};
    std::array<Departed,64> departed_{};
    std::size_t departure_=0;
    bool ignored(std::uint32_t id,std::uint32_t pointer,double now) const {
        for(const auto& entry:departed_)if(entry.id==id && entry.pointer==pointer && now<entry.until)return true;
        return false;
    }
public:
    void clear() { frame_={};departed_={};departure_=0; }
    void allow(std::uint32_t id){for(auto& entry:departed_)if(entry.id==id)entry={};}
    bool hit(std::uint32_t id,std::uint32_t pointer,LeashPoint point,double now,bool followHits=false) {
        if(!id || !pointer || !valid(point) || !std::isfinite(now)) return false;
        if(ignored(id,pointer,now))return false;
        for(std::size_t i=0;i<frame_.count;++i) if(frame_.mobs[i].id==id) {
            auto& mob=frame_.mobs[i];
            if(mob.pointer==pointer) {
                if(followHits || !mob.anchorKnown)mob.anchor=point;
                mob.position=point;mob.hitAt=now;mob.activityAt=std::max(mob.activityAt,now);mob.anchorKnown=mob.observed=true;mob.missingAt=-1;
                return true;
            }
            mob={id,pointer,point,point,now,true,now};mob.incomingAt=now;mob.lastSample=point;return true;
        }
        if(frame_.count==frame_.mobs.size()) { frame_.incomplete=true; return false; }
        auto& mob=frame_.mobs[frame_.count++];mob={id,pointer,point,point,now,true,now};mob.incomingAt=now;mob.lastSample=point;return true;
    }
    bool encounter(std::uint32_t id,std::uint32_t pointer,LeashPoint point,double now,bool incoming=false) {
        if(incoming)allow(id);
        for(std::size_t i=0;i<frame_.count;++i)if(frame_.mobs[i].id==id && frame_.mobs[i].pointer==pointer){
            if(incoming)touch(id,pointer,now);
            else if(std::isfinite(now))frame_.mobs[i].activityAt=std::max(frame_.mobs[i].activityAt,now);
            return true;
        }
        if(!hit(id,pointer,point,now))return false;
        for(std::size_t i=0;i<frame_.count;++i)if(frame_.mobs[i].id==id)frame_.mobs[i].anchorKnown=false;
        return true;
    }
    // Incoming combat keeps an existing observation alive without moving its anchor
    // or registering an unrelated attacker as a newly pulled target.
    void touch(std::uint32_t id,std::uint32_t pointer,double now) {
        if(!std::isfinite(now)) return;
        for(std::size_t i=0;i<frame_.count;++i) {
            auto& mob=frame_.mobs[i];
            if(mob.id==id && mob.pointer==pointer) {mob.activityAt=std::max(mob.activityAt,now);mob.incomingAt=std::max(mob.incomingAt,now);mob.returnSince=-1;}
        }
    }
    // Conservative departure evidence, not a server aggro flag. Require sustained
    // motion away from a fixed player position and back toward the hit anchor.
    bool movement(std::uint32_t id,LeashPoint point,double now,bool destinationKnown,std::uint32_t destination,std::uint32_t player,bool removeReturning) {
        for(std::size_t i=0;i<frame_.count;++i)if(frame_.mobs[i].id==id) {
            auto& mob=frame_.mobs[i];const auto previous=mob.lastSample;mob.lastSample=mob.position=point;
            const float moved=distance(previous,point),away=distance(point,frame_.player)-distance(previous,frame_.player);
            const bool home=!mob.anchorKnown || distance(point,mob.anchor)<=distance(previous,mob.anchor)+.02f;
            if(!removeReturning || !destinationKnown || destination==player || distance(point,frame_.player)<10 || now-mob.incomingAt<2 ||
               (moved>.05f && (away<-.02f || !home))) {mob.returnSince=-1;return false;}
            if(moved>.05f && away>.02f && home && mob.returnSince<0) {mob.returnSince=now;mob.returnStart=previous;mob.returnPlayer=frame_.player;}
            if(mob.returnSince>=0 && now-mob.returnSince>=2.5 && distance(point,mob.returnStart)>=3 &&
               distance(point,mob.returnPlayer)-distance(mob.returnStart,mob.returnPlayer)>=2) {
                departed_[departure_++%departed_.size()]={mob.id,mob.pointer,now+10};remove(id);return true;
            }
            return false;
        }
        return false;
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
    const auto summary=summarize(frame,radius);
    if(!summary.known) return region;
    constexpr int Edges=64;
    constexpr float Pi=3.14159265358979323846f;
    const auto origin=frame.mobs[summary.limiting].anchor;
    for(int k=0;k<Edges;++k) {const float a=2*Pi*k/Edges;region.points[region.count++]={origin.x+radius*std::cos(a),origin.z+radius*std::sin(a)};}
    for(std::size_t m=0;m<frame.count && region.count;++m) {
        if(!frame.mobs[m].observed || !frame.mobs[m].anchorKnown) continue;
        const auto anchor=frame.mobs[m].anchor;
        if(anchor.x==origin.x && anchor.z==origin.z)continue;
        for(int edge=0;edge<Edges && region.count;++edge) {
            const float a=2*Pi*(edge+.5f)/Edges,nx=std::cos(a),nz=std::sin(a);
            const float limit=radius*std::cos(Pi/Edges);
            const auto signedDistance=[&](LeashPoint p){return nx*(p.x-anchor.x)+nz*(p.z-anchor.z)-limit;};
            LeashRegion next;
            auto append=[&](LeashPoint p) {
                if(next.count && distance(next.points[next.count-1],p)<.0001f)return true;
                if(next.count==next.points.size())return false;
                next.points[next.count++]=p;return true;
            };
            auto previous=region.points[region.count-1];float pd=signedDistance(previous);
            for(std::size_t i=0;i<region.count;++i) {
                const auto current=region.points[i];const float cd=signedDistance(current);
                if((pd<=0)!=(cd<=0)) {
                    const float t=pd/(pd-cd);
                    if(!append({previous.x+(current.x-previous.x)*t,previous.z+(current.z-previous.z)*t}))return {};
                }
                if(cd<=0 && !append(current))return {};
                previous=current;pd=cd;
            }
            if(next.count>1 && distance(next.points[0],next.points[next.count-1])<.0001f)--next.count;
            region=next;
        }
    }
    return region;
}
}
