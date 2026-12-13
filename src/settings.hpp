#pragma once
#include "localization.hpp"
#include "game_skin.hpp"
#include "guild_chat.hpp"
#include "leash.hpp"
#include "shop_visits.hpp"
#include "appearance.hpp"
#include <filesystem>
namespace ftools {
struct OverlaySettings {
    bool visible = true;
    bool expanded = true;
    float x = .025f, y = .15f;
    float opacity = 1.f;
};
struct Settings {
    Language language = Language::English;
    GameSkin gameSkin = GameSkin::Homesickness;
    float scale = 1.f;
    float opacity = .78f;
    float bodyOpacity = 0.f;
    bool animations = true;
    bool automaticUpdates = false;
    bool cursor = true;
    bool hideLootNotifications = false;
    bool chatTimestamps = false;
    bool quickCast = false;
    bool contrastGuildChat = false;
    int guildChatColor = DefaultGuildChatColor;
    bool alternativeCamera = false;
    bool onlineGiftNotifications = false;
    bool markViewedShops = false;
    bool personalItemFrame = false;
    int viewedShopResetMinutes = DefaultShopResetMinutes;
    bool convertCurrency = true;
    bool autoLeft = true;
    LeashOptions leash;
    AppearanceOptions appearance;
    OverlaySettings damage;
    OverlaySettings experience{true, true, .025f, .34f};
    // Loot stores the bottom-right anchor; older widgets store their top-left.
    OverlaySettings loot{true, false, 1.f, 1.f};
    OverlaySettings timer{true, false, .5f, .04f}; // top-center anchor
    OverlaySettings bosses{true,true,1.f,.15f}; // top-right anchor
    bool bossesFollowDamage=true,bossesIcons=true,bossesHideExpired=true;
};
Settings loadSettings(const std::filesystem::path& path);
bool saveSettings(const std::filesystem::path& path, const Settings& settings);
void sanitize(Settings& settings);
}
