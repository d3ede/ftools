#include "settings.hpp"
#include "guild_chat.hpp"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <windows.h>
#include <charconv>
namespace ftools {
namespace {
float bounded(float v, float lo, float hi, float fallback) {
    return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback;
}
void position(OverlaySettings& o,const OverlaySettings& defaults) {
    o.x = bounded(o.x, 0, 1, defaults.x);
    o.y = bounded(o.y, 0, 1, defaults.y);
    o.opacity = bounded(o.opacity,0,1,1);
}
}
void sanitize(Settings& s) {
    s.gameSkin=validGameSkin(static_cast<int>(s.gameSkin));
    s.guildChatColor=guildChatPreset(s.guildChatColor);
    s.scale = bounded(s.scale, .8f, 1.4f, 1);
    s.opacity = bounded(s.opacity, 0, 1, .78f);
    s.bodyOpacity = bounded(s.bodyOpacity,0,1,0);
    s.appearance.weaponGlow.element=std::clamp(s.appearance.weaponGlow.element,0,5);
    s.appearance.weaponGlow.level=std::clamp(s.appearance.weaponGlow.level,1,20);
    s.viewedShopResetMinutes=shopResetMinutes(s.viewedShopResetMinutes);
    const Settings defaults;
    s.leash.radius=bounded(s.leash.radius,10,500,120);
    s.leash.warning=bounded(s.leash.warning,1,s.leash.radius,25);
    s.leash.retention=bounded(s.leash.retention,5,120,30);
    s.leash.opacity=bounded(s.leash.opacity,.1f,1,.9f);
    s.leash.mapSize=bounded(s.leash.mapSize,120,300,180);
    s.leash.worldWidth=bounded(s.leash.worldWidth,.15f,3,.75f);s.leash.worldGlow=bounded(s.leash.worldGlow,0,1,.7f);
    s.leash.x=bounded(s.leash.x,0,1,.78f);s.leash.y=bounded(s.leash.y,0,1,.20f);
    position(s.bosses,defaults.bosses);
    position(s.damage,defaults.damage); position(s.experience,defaults.experience); position(s.loot,defaults.loot); position(s.timer,defaults.timer);
}
Settings loadSettings(const std::filesystem::path& path) {
    Settings s;
    std::ifstream file(path);
    std::string line;
    while (std::getline(file, line)) {
        if (line.size() > 256) continue;
        auto split = line.find('=');
        if (split == std::string::npos) continue;
        auto key = line.substr(0, split), value = line.substr(split + 1);
        if (key == "language") { s.language = value == "ru" ? Language::Russian : Language::English; continue; }
        if (key == "gameSkin") {
            s.gameSkin=GameSkin::Homesickness;
            for(auto skin:{GameSkin::Original,GameSkin::Gold,GameSkin::Mint})if(value==gameSkinKey(skin))s.gameSkin=skin;
            continue;
        }
        std::istringstream input(value);
        if (key == "scale") input >> s.scale;
        else if (key == "opacity") input >> s.opacity;
        else if (key == "bodyOpacity") input >> s.bodyOpacity;
        else if (key == "animations") input >> s.animations;
        else if (key == "automaticUpdates") { if(value=="0" || value=="1") s.automaticUpdates=value=="1"; }
        else if (key == "cursor") input >> s.cursor;
        else if (key == "hideLootNotifications") { if(value=="0" || value=="1") s.hideLootNotifications=value=="1"; }
        else if (key == "chatTimestamps") { if(value=="0" || value=="1") s.chatTimestamps=value=="1"; }
        else if (key == "quickCast") { if(value=="0" || value=="1") s.quickCast=value=="1"; }
        else if (key == "contrastGuildChat") {if(value=="0" || value=="1")s.contrastGuildChat=value=="1";}
        else if (key == "guildChatColor") {
            int preset=0;const auto parsed=std::from_chars(value.data(),value.data()+value.size(),preset);
            if(parsed.ec==std::errc{} && parsed.ptr==value.data()+value.size())s.guildChatColor=guildChatPreset(preset);
        }
        else if (key == "alternativeCamera") { if(value=="0" || value=="1") s.alternativeCamera=value=="1"; }
        else if (key == "onlineGiftNotifications") { if(value=="0" || value=="1") s.onlineGiftNotifications=value=="1"; }
        else if (key == "markViewedShops") { if(value=="0" || value=="1") s.markViewedShops=value=="1"; }
        else if (key == "personalItemFrame") { if(value=="0" || value=="1") s.personalItemFrame=value=="1"; }
        else if (key == "viewedShopResetMinutes") {
            int minutes=0;
            if(input>>minutes) s.viewedShopResetMinutes=minutes;
        }
        else if (key == "appearance.enabled") {if(value=="0" || value=="1") s.appearance.enabled=value=="1";}
        else if (key == "appearance.weaponGlow.element") {int v=0;if(input>>v && v>=0 && v<=5)s.appearance.weaponGlow.element=v;}
        else if (key == "appearance.weaponGlow.level") {int v=1;if(input>>v && v>=1 && v<=20)s.appearance.weaponGlow.level=v;}
        else if (key.starts_with("appearance.item.")) {
            for(std::size_t i=0;i<s.appearance.items.size();++i) if(key=="appearance.item."+std::to_string(i)) {
                std::uint64_t id=0; if(input>>id && id<1000000) s.appearance.items[i]=static_cast<std::uint32_t>(id);
            }
        }
        else if (key == "convertCurrency") input >> s.convertCurrency;
        else if (key == "autoLeft") input >> s.autoLeft;
        else if (key == "leash.enabled") {if(value=="0" || value=="1") s.leash.enabled=value=="1";}
        else if (key == "leash.indicator") {if(value=="0" || value=="1") s.leash.indicator=value=="1";}
        else if (key == "leash.map") {if(value=="0" || value=="1") s.leash.map=value=="1";}
        else if (key == "leash.warningOnly") {if(value=="0" || value=="1") s.leash.warningOnly=value=="1";}
        else if (key == "leash.highlight") {if(value=="0" || value=="1") s.leash.highlight=value=="1";}
        else if (key == "leash.autoRight") {if(value=="0" || value=="1") s.leash.autoRight=value=="1";}
        else if (key == "leash.worldBoundary") {if(value=="0" || value=="1") s.leash.worldBoundary=value=="1";}
        else if (key == "leash.followHits") {if(value=="0" || value=="1") s.leash.followHits=value=="1";}
        else if (key == "leash.forgetReturning") {if(value=="0" || value=="1") s.leash.forgetReturning=value=="1";}
        else if (key == "leash.worldWidth") input >> s.leash.worldWidth;
        else if (key == "leash.worldGlow") input >> s.leash.worldGlow;
        else if (key == "leash.worldPulse") {if(value=="0" || value=="1") s.leash.worldPulse=value=="1";}
        else if (key == "leash.radius") input >> s.leash.radius;
        else if (key == "leash.warning") input >> s.leash.warning;
        else if (key == "leash.retention") input >> s.leash.retention;
        else if (key == "leash.opacity") input >> s.leash.opacity;
        else if (key == "leash.mapSize") input >> s.leash.mapSize;
        else if (key == "leash.x") input >> s.leash.x;
        else if (key == "leash.y") input >> s.leash.y;
        else if (key == "bosses.visible") input >> s.bosses.visible;
        else if (key == "bosses.expanded") input >> s.bosses.expanded;
        else if (key == "bosses.x") input >> s.bosses.x;
        else if (key == "bosses.y") input >> s.bosses.y;
        else if (key == "bosses.opacity") input >> s.bosses.opacity;
        else if (key == "bossesFollowDamage") input >> s.bossesFollowDamage;
        else if (key == "bossesIcons") input >> s.bossesIcons;
        else if (key == "bossesHideExpired") input >> s.bossesHideExpired;
        else if (key == "damage.visible") input >> s.damage.visible;
        else if (key == "damage.open") input >> s.damage.expanded;
        else if (key == "damage.x") input >> s.damage.x;
        else if (key == "damage.y") input >> s.damage.y;
        else if (key == "damage.opacity") input >> s.damage.opacity;
        else if (key == "experience.visible") input >> s.experience.visible;
        else if (key == "experience.open") input >> s.experience.expanded;
        else if (key == "experience.x") input >> s.experience.x;
        else if (key == "experience.y") input >> s.experience.y;
        else if (key == "experience.opacity") input >> s.experience.opacity;
        else if (key == "loot.visible") input >> s.loot.visible;
        else if (key == "loot.expanded") input >> s.loot.expanded;
        else if (key == "loot.x") input >> s.loot.x;
        else if (key == "loot.y") input >> s.loot.y;
        else if (key == "loot.opacity") input >> s.loot.opacity;
        else if (key == "timer.visible") input >> s.timer.visible;
        else if (key == "timer.expanded") input >> s.timer.expanded;
        else if (key == "timer.x") input >> s.timer.x;
        else if (key == "timer.y") input >> s.timer.y;
        else if (key == "timer.opacity") input >> s.timer.opacity;
    }
    sanitize(s);
    return s;
}
bool saveSettings(const std::filesystem::path& path, const Settings& settings) {
    if (path.empty()) return false;
    auto s = settings;
    sanitize(s);
    std::error_code error;
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), error);
    if (error) return false;
    auto temp = path; temp += L".tmp";
    std::ofstream file(temp, std::ios::trunc);
    if (!file) return false;
    file << "format=1\nlanguage=" << (s.language == Language::Russian ? "ru" : "en")
         << "\ngameSkin=" << gameSkinKey(s.gameSkin)
         << std::setprecision(7) << "\nscale=" << s.scale << "\nopacity=" << s.opacity
         << "\nbodyOpacity=" << s.bodyOpacity << "\nanimations=" << s.animations << "\ncursor=" << s.cursor << "\nconvertCurrency=" << s.convertCurrency << "\nautoLeft=" << s.autoLeft;
    file << "\nautomaticUpdates=" << s.automaticUpdates
         << "\nhideLootNotifications=" << s.hideLootNotifications
         << "\nchatTimestamps=" << s.chatTimestamps
         << "\nquickCast=" << s.quickCast
         << "\ncontrastGuildChat=" << s.contrastGuildChat
         << "\nguildChatColor=" << s.guildChatColor
         << "\nalternativeCamera=" << s.alternativeCamera
         << "\nonlineGiftNotifications=" << s.onlineGiftNotifications
         << "\nmarkViewedShops=" << s.markViewedShops
         << "\npersonalItemFrame=" << s.personalItemFrame
         << "\nviewedShopResetMinutes=" << s.viewedShopResetMinutes;
    file << "\nappearance.enabled=" << s.appearance.enabled;
    file << "\nappearance.weaponGlow.element=" << s.appearance.weaponGlow.element
         << "\nappearance.weaponGlow.level=" << s.appearance.weaponGlow.level;
    for(std::size_t i=0;i<s.appearance.items.size();++i) file << "\nappearance.item." << i << '=' << s.appearance.items[i];
    const auto& l=s.leash;
    file << "\nleash.enabled=" << l.enabled << "\nleash.indicator=" << l.indicator << "\nleash.map=" << l.map
         << "\nleash.warningOnly=" << l.warningOnly << "\nleash.highlight=" << l.highlight
         << "\nleash.radius=" << l.radius << "\nleash.warning=" << l.warning << "\nleash.retention=" << l.retention
         << "\nleash.opacity=" << l.opacity << "\nleash.mapSize=" << l.mapSize << "\nleash.x=" << l.x << "\nleash.y=" << l.y
         << "\nleash.autoRight=" << l.autoRight << "\nleash.worldBoundary=" << l.worldBoundary << "\nleash.followHits=" << l.followHits
         << "\nleash.forgetReturning=" << l.forgetReturning
         << "\nleash.worldWidth=" << l.worldWidth << "\nleash.worldGlow=" << l.worldGlow << "\nleash.worldPulse=" << l.worldPulse;
    auto overlay = [&](const char* name, const OverlaySettings& o, bool legacy = false) {
        file << '\n' << name << ".visible=" << o.visible << '\n' << name << (legacy ? ".open=" : ".expanded=") << o.expanded
             << '\n' << name << ".x=" << o.x << '\n' << name << ".y=" << o.y << '\n' << name << ".opacity=" << o.opacity;
    };
    overlay("bosses",s.bosses);
    file << "\nbossesFollowDamage=" << s.bossesFollowDamage << "\nbossesIcons=" << s.bossesIcons << "\nbossesHideExpired=" << s.bossesHideExpired;
    overlay("damage", s.damage,true); overlay("experience", s.experience,true); overlay("loot",s.loot); overlay("timer",s.timer);
    file << '\n'; file.flush();
    if (!file) return false;
    file.close();
    return MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
}
}
