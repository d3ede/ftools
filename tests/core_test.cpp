#include "settings.hpp"
#include "layout.hpp"
#include "currency.hpp"
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>

int main(int argc,char** argv) {
    assert(argc==2);
    auto root=std::filesystem::path(argv[1]);
    std::filesystem::create_directories(root);
    auto path=root/"settings.ini";
    ftools::Settings s;
    assert(s.language==ftools::Language::English && !s.hideLootNotifications && !s.chatTimestamps && !s.quickCast);
    s.chatTimestamps=true;
    s.quickCast=true;
    s.hideLootNotifications=true;
    assert(!s.onlineGiftNotifications);
    s.onlineGiftNotifications=true;
    assert(!s.markViewedShops && s.viewedShopResetMinutes==ftools::DefaultShopResetMinutes);
    s.markViewedShops=true; s.viewedShopResetMinutes=45;
    assert(!s.personalItemFrame);s.personalItemFrame=true;
    assert(s.damage.expanded && s.experience.expanded);
    assert(s.loot.opacity==1 && s.timer.opacity==1 && s.autoLeft);
    s.language=ftools::Language::Russian; s.opacity=.27f; s.bodyOpacity=.42f;
    s.damage.expanded=true; s.experience.visible=false; s.damage.x=.72f;
    assert(ftools::saveSettings(path,s));
    auto loaded=ftools::loadSettings(path);
    assert(loaded.hideLootNotifications && loaded.onlineGiftNotifications && loaded.chatTimestamps);
    assert(loaded.quickCast);
    assert(loaded.markViewedShops && loaded.viewedShopResetMinutes==45);
    assert(loaded.personalItemFrame);
    assert(loaded.language==s.language && std::abs(loaded.opacity-.27f)<.0001f);
    assert(std::abs(loaded.bodyOpacity-.42f)<.0001f);
    assert(loaded.damage.expanded && !loaded.experience.visible && std::abs(loaded.damage.x-.72f)<.0001f);
    {
        std::ofstream out(path);
        out<<"language=ru\ndamage.expanded=0\nexperience.expanded=0\ndamage.x=0.72\nviewedShopResetMinutes=9999\n";
    }
    loaded=ftools::loadSettings(path);
    assert(!loaded.hideLootNotifications && !loaded.onlineGiftNotifications && !loaded.chatTimestamps);
    assert(!loaded.markViewedShops && loaded.viewedShopResetMinutes==ftools::MaxShopResetMinutes);
    assert(!loaded.personalItemFrame && !loaded.quickCast);
    assert(loaded.damage.expanded && loaded.experience.expanded);
    assert(loaded.language==ftools::Language::Russian && std::abs(loaded.damage.x-.72f)<.0001f);
    for(const auto* value:{"0","1","garbage","2","-1"}) {
        {std::ofstream out(path);out<<"language=ru\nhideLootNotifications="<<value<<"\nchatTimestamps="<<value
            <<"\npersonalItemFrame="<<value<<"\nquickCast="<<value<<'\n';}
        loaded=ftools::loadSettings(path);
        assert(loaded.hideLootNotifications==(std::string_view(value)=="1"));
        assert(loaded.chatTimestamps==(std::string_view(value)=="1"));
        assert(loaded.personalItemFrame==(std::string_view(value)=="1"));
        assert(loaded.quickCast==(std::string_view(value)=="1"));
        assert(loaded.language==ftools::Language::Russian);
    }
    loaded.hideLootNotifications=false;
    loaded.damage.expanded=false; loaded.experience.expanded=false;
    assert(ftools::saveSettings(path,loaded));
    loaded=ftools::loadSettings(path);
    assert(!loaded.damage.expanded && !loaded.experience.expanded && !loaded.hideLootNotifications);
    {
        std::ofstream out(path);
        out<<"format=999\nlanguage=ru\nscale=900\nopacity=-5\ndamage.x=100\ndamage.y=-50\nunknown=hello\n";
    }
    loaded=ftools::loadSettings(path);
    assert(loaded.loot.opacity==1 && loaded.timer.opacity==1); // missing legacy keys keep compatible defaults
    assert(loaded.language==ftools::Language::Russian);
    assert(loaded.scale==1.4f && loaded.opacity==0 && loaded.damage.x==1 && loaded.damage.y==0);
    s.scale=std::numeric_limits<float>::quiet_NaN();
    s.opacity=std::numeric_limits<float>::infinity();
    ftools::sanitize(s);
    assert(s.scale==1 && s.opacity==.78f);
    // An unwritable destination is observable; existing configuration is retained.
    assert(!ftools::saveSettings(root,s));
    assert(std::filesystem::exists(path));
    for(auto width:{384.f,640.f,960.f,1280.f,2560.f}) {
        for(auto height:{320.f,480.f,800.f,1440.f}) {
            for(auto scale:{.8f,1.f,1.4f}) {
                auto l=ftools::layout(width,height,scale);
                assert(l.width<=width-19 && l.height<=height-19);
                assert(l.scale>0 && l.scale<=scale);
                float p=ftools::keepOnScreen(10000,270*l.scale,width);
                assert(p>=0 && p+270*l.scale<=width);
            }
        }
    }
    auto full=ftools::approach(0,1,1.f/30,true);
    auto half=ftools::approach(ftools::approach(0,1,1.f/60,true),1,1.f/60,true);
    assert(std::abs(full-half)<.00001f);
    assert(ftools::approach(0,1,.01f,false)==1);
    for(const auto& t:ftools::Catalog) assert(t.en && *t.en && t.ru && *t.ru);
    for(auto n:{uint64_t(0),uint64_t(99999999),uint64_t(100000000),uint64_t(100000001),UINT64_MAX}) {
        auto c=ftools::splitCurrency(n);
        assert(c.penya<ftools::PenyaPerPerin);
        assert(c.perin*ftools::PenyaPerPerin+c.penya==n);
    }
    assert(ftools::grouped(184250)=="184 250");
    assert(ftools::grouped(0)=="0");
    assert(ftools::compactCurrency(80)=="80");
    assert(ftools::compactCurrency(1000)=="1k");
    assert(ftools::compactCurrency(12500)=="12.5k");
    assert(ftools::compactCurrency(999999)=="999.99k");
    assert(ftools::compactCurrency(1250000)=="1.25kk");
    assert(ftools::compactCurrency(1000000000)=="1kkk");
    assert(ftools::compactCurrency(UINT64_MAX)=="18446744073.7kkk");
    std::cout<<"Settings, persistence, bounds, responsive layout, animation, currency and catalog checks passed\n";
}
