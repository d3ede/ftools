#include "placement.hpp"
#include <cassert>
#include <filesystem>
#include <iostream>
#include <limits>

using namespace ftools;
int main(int argc,char** argv) {
    assert(argc==2);
    auto root=std::filesystem::path(argv[1]); std::filesystem::create_directories(root);
    auto path=root/"settings.ini";
    Settings settings; settings.damage.x=.7f; settings.damage.y=.6f;
    settings.experience.x=.4f; settings.experience.y=.5f;
    settings.damage.visible=false; settings.experience.expanded=true;
    settings.damage.opacity=.37f; settings.loot.opacity=0;
    assert(saveSettings(path,settings));
    OverlayPlacement draft;
    assert(!draft.active() && !draft.move(0,{.1f,.2f}) && !draft.apply(settings));
    assert(draft.begin(settings) && !draft.begin(Settings{}));
    assert(draft.move(0,{.1f,.2f}) && draft.move(1,{.8f,.3f}));
    assert(draft.move(4,{.9f,.2f}) && !draft.move(5,{.1f,.2f}));
    assert(!draft.move(0,{std::numeric_limits<float>::quiet_NaN(),.2f}));
    // Other preferences may save while placement is open. They never write the draft.
    settings.language=Language::Russian; settings.scale=1.2f; settings.opacity=.32f;
    assert(saveSettings(path,settings));
    auto disk=loadSettings(path);
    assert(disk.damage.x==.7f && disk.experience.x==.4f);
    assert(disk.language==Language::Russian && disk.scale==1.2f && disk.opacity==.32f);
    draft.cancel();
    assert(!draft.active() && settings.damage.x==.7f && settings.damage.y==.6f);
    assert(settings.language==Language::Russian && !settings.damage.visible && settings.experience.expanded);
    assert(settings.autoLeft && settings.damage.opacity==.37f && settings.loot.opacity==0);
    assert(draft.position(0,settings.damage)==(OverlayPosition{.7f,.6f}));
    // Reset is also a draft, so cancellation keeps the previously saved layout.
    assert(draft.begin(settings)); draft.reset();
    assert(draft.position(0,settings.damage)==(OverlayPosition{Settings{}.damage.x,Settings{}.damage.y}));
    assert(draft.position(1,settings.experience)==(OverlayPosition{Settings{}.experience.x,Settings{}.experience.y}));
    draft.cancel(); assert(settings.damage.x==.7f && settings.experience.x==.4f);
    assert(draft.begin(settings)); draft.move(0,{.2f,.3f}); draft.move(1,{.6f,.7f});
    settings.cursor=false; settings.convertCurrency=false;
    assert(draft.apply(settings)); assert(saveSettings(path,settings));
    assert(!settings.autoLeft);
    disk=loadSettings(path);
    assert(disk.damage.x==.2f && disk.damage.y==.3f && disk.experience.x==.6f && disk.experience.y==.7f);
    assert(disk.language==Language::Russian && disk.scale==1.2f && disk.opacity==.32f);
    assert(!disk.damage.visible && disk.experience.expanded && !disk.cursor && !disk.convertCurrency);
    assert(disk.damage.opacity==.37f && disk.loot.opacity==0 && !disk.autoLeft);
    assert(!disk.bossesFollowDamage);
    // An uncommitted draft can go out of scope on shutdown without touching saved coordinates.
    { OverlayPlacement abandoned; abandoned.begin(settings); abandoned.move(0,{.9f,.9f}); }
    assert(loadSettings(path).damage.x==.2f);
    // Save failures remain observable and leave the existing settings intact.
    assert(draft.begin(settings)); draft.reset(); assert(draft.apply(settings));
    assert(!saveSettings(root,settings));
    assert(loadSettings(path).damage.x==.2f);
    assert(saveSettings(path,settings));
    assert(loadSettings(path).damage.x==Settings{}.damage.x);
    for(const float width:{64.f,256.f,384.f,640.f,1920.f}) {
        for(const float height:{64.f,240.f,320.f,480.f,1080.f}) {
            for(const auto position:{OverlayPosition{-1,-1},OverlayPosition{2,2},OverlayPosition{.5f,.4f}}) {
                const float extentX=std::min(286.f,width),extentY=std::min(266.f,height);
                const auto fitted=fitOverlayPosition(position,width,height,extentX,extentY);
                assert(fitted.x>=0 && fitted.y>=0);
                assert(fitted.x*width+extentX<=width+.001f && fitted.y*height+extentY<=height+.001f);
            }
        }
    }
    assert(draft.begin(settings)); draft.move(0,{1,1});
    draft.constrain(0,384,320,286,266);
    auto narrow=draft.position(0,settings.damage);
    assert(narrow.x*384+286<=376.001f && narrow.y*320+266<=312.001f);
    draft.constrain(0,1920,1080,286,266);
    assert(draft.position(0,settings.damage)==narrow); // widening preserves the normalized draft
    assert((fitOverlayPosition({.5f,.5f},0,0,286,266)==OverlayPosition{}));
    draft.move(2,{1,1}); draft.constrain(2,384,320,286,221,OverlayAnchor::BottomRight);
    const auto anchor=draft.position(2,settings.loot);
    assert(anchor.x*384<=376.001f && anchor.y*320<=312.001f);
    assert(anchor.x*384>=286 && anchor.y*320>=221);
    draft.move(4,{1,1});draft.constrain(4,384,320,360,200,OverlayAnchor::TopRight);
    const auto boss=draft.position(4,settings.bosses);
    assert(boss.x*384>=360 && boss.x*384<=376.001f && boss.y*320+200<=312.001f);
    draft.apply(settings); assert(saveSettings(path,settings));
    assert(loadSettings(path).loot.x==settings.loot.x && loadSettings(path).loot.y==settings.loot.y);
    std::cout<<"Placement drafts, cancellation, reset, preference isolation, persistence, failures and viewport bounds passed\n";
}
