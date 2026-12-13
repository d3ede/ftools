#pragma once
#include "settings.hpp"
#include "layout.hpp"
#include <array>
#include <cstddef>

namespace ftools {
struct OverlayPosition {
    float x=0, y=0;
    bool operator==(const OverlayPosition&) const=default;
};
enum class OverlayAnchor { TopLeft, BottomRight, TopCenter, TopRight };
inline bool farmFollowsDamage(const Settings& s,float tolerance) {
    return s.damage.visible && s.damage.opacity>0 && s.experience.visible &&
        std::abs(s.damage.x-s.experience.x)<=tolerance && s.experience.y>s.damage.y;
}
inline OverlayPosition fitOverlayPosition(OverlayPosition position,float width,float height,float extentX,float extentY,OverlayAnchor anchor=OverlayAnchor::TopLeft) {
    if(!std::isfinite(width) || !std::isfinite(height) || width<=0 || height<=0) return {};
    extentX=std::clamp(std::isfinite(extentX) ? extentX : width,0.f,width);
    extentY=std::clamp(std::isfinite(extentY) ? extentY : height,0.f,height);
    const float offsetX=(anchor==OverlayAnchor::BottomRight || anchor==OverlayAnchor::TopRight) ? extentX : (anchor==OverlayAnchor::TopCenter ? extentX*.5f : 0);
    const float offsetY=anchor==OverlayAnchor::BottomRight ? extentY : 0;
    const float x=(std::isfinite(position.x) ? position.x*width : 0)-offsetX;
    const float y=(std::isfinite(position.y) ? position.y*height : 0)-offsetY;
    // Reduce the margin when an overlay nearly fills the viewport.
    const float marginX=std::min(8.f,(width-extentX)*.5f);
    const float marginY=std::min(8.f,(height-extentY)*.5f);
    return {(keepOnScreen(x,extentX,width,marginX)+offsetX)/width,
            (keepOnScreen(y,extentY,height,marginY)+offsetY)/height};
}
class OverlayPlacement {
public:
    bool active() const { return active_; }
    bool begin(const Settings& settings) {
        if(active_) return false;
        positions_={OverlayPosition{settings.damage.x,settings.damage.y},
                    OverlayPosition{settings.experience.x,settings.experience.y},
                    OverlayPosition{settings.loot.x,settings.loot.y},OverlayPosition{settings.timer.x,settings.timer.y},OverlayPosition{settings.bosses.x,settings.bosses.y}};
        active_=true; return true;
    }
    OverlayPosition position(size_t index,const OverlaySettings& saved) const {
        return active_ && index<positions_.size() ? positions_[index] : OverlayPosition{saved.x,saved.y};
    }
    bool move(size_t index,OverlayPosition position) {
        if(!active_ || index>=positions_.size() || !std::isfinite(position.x) || !std::isfinite(position.y)) return false;
        positions_[index]={std::clamp(position.x,0.f,1.f),std::clamp(position.y,0.f,1.f)};
        return true;
    }
    void constrain(size_t index,float width,float height,float extentX,float extentY,OverlayAnchor anchor=OverlayAnchor::TopLeft) {
        if(active_ && index<positions_.size()) positions_[index]=fitOverlayPosition(positions_[index],width,height,extentX,extentY,anchor);
    }
    void reset() {
        if(!active_) return;
        const Settings defaults;
        positions_={OverlayPosition{defaults.damage.x,defaults.damage.y},
                    OverlayPosition{defaults.experience.x,defaults.experience.y},
                    OverlayPosition{defaults.loot.x,defaults.loot.y},OverlayPosition{defaults.timer.x,defaults.timer.y},OverlayPosition{defaults.bosses.x,defaults.bosses.y}};
    }
    bool apply(Settings& settings,float damageReduction=0,float horizontalTolerance=0) {
        if(!active_) return false;
        settings.damage.x=positions_[0].x; settings.damage.y=positions_[0].y;
        settings.experience.x=positions_[1].x; settings.experience.y=positions_[1].y;
        settings.loot.x=positions_[2].x; settings.loot.y=positions_[2].y;
        settings.timer.x=positions_[3].x; settings.timer.y=positions_[3].y;
        settings.bosses.x=positions_[4].x; settings.bosses.y=positions_[4].y;
        settings.bossesFollowDamage=false;
        settings.autoLeft=false;
        if(horizontalTolerance>0 && farmFollowsDamage(settings,horizontalTolerance))
            settings.experience.y=std::min(1.f,settings.experience.y+std::max(0.f,damageReduction));
        active_=false; return true;
    }
    void cancel() { active_=false; }
private:
    bool active_=false;
    std::array<OverlayPosition,5> positions_{};
};
}
