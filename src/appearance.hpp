#pragma once
#include "trade.hpp"
#include <memory>
namespace ftools {
inline constexpr std::array<std::uint32_t,8> AppearanceParts={8,12,31,26,27,28,29,10};
inline constexpr std::size_t AppearanceWeaponSlot=7;
inline constexpr std::size_t AppearanceLimit=32768;
struct AppearanceGlow {
    int element=0; // 0: native; 1..5: fire, water, wind, lightning, earth
    int level=1;
    bool active() const {return element>=1 && element<=5;}
    int nativeLevel() const {return std::clamp(level,3,20);}
    std::uint32_t flag() const {
        // Native arcane order is fire, lightning, water, wind, earth.
        constexpr std::array<std::uint32_t,6> flags={0,0x8000,0x20000,0x40000,0x10000,0x80000};
        return active() ? flags[element]:0;
    }
    bool operator==(const AppearanceGlow&) const = default;
};
struct AppearanceOptions {
    bool enabled=false;
    std::array<std::uint32_t,AppearanceParts.size()> items{}; // zero preserves the game's appearance
    AppearanceGlow weaponGlow;
    bool operator==(const AppearanceOptions&) const = default;
};
struct AppearanceItem {
    std::uint32_t id=0;
    int slot=-1,gender=-1;
    std::string name,icon,folded;
};
inline int appearanceSlot(std::uint32_t part) {
    auto it=std::ranges::find(AppearanceParts,part);
    return it==AppearanceParts.end() ? -1 : static_cast<int>(it-AppearanceParts.begin());
}
enum class AppearanceStatus { Unavailable, Loading, Ready, Error };
enum class AppearancePreviewStatus { Waiting, Ready, Unsupported, Error };
enum class AppearanceApply { Off, Waiting, Applied, Unsupported, Error };
struct AppearanceCatalog {
    AppearanceStatus status=AppearanceStatus::Unavailable;
    std::uint32_t scanned=0,total=0;
    std::uint64_t revision=0;
    std::vector<AppearanceItem> items;
};
struct AppearanceState {
    std::shared_ptr<const AppearanceCatalog> catalog;
    AppearanceApply applied=AppearanceApply::Off;
    int slot=0,gender=-1;
    std::uint64_t previewTexture=0;
    int previewWidth=0,previewHeight=0;
    bool previewRequested=false,previewWasOpen=false;
    float previewRotation=0;
    AppearancePreviewStatus previewStatus=AppearancePreviewStatus::Waiting;
    bool compatibleOnly=true,dirty=true,reload=false;
    std::array<char,128> search{};
    std::vector<std::size_t> visible;
    std::uint64_t revision=UINT64_MAX;
    void filter() {
        if(!catalog) {visible.clear();return;}
        if(!dirty && revision==catalog->revision) return;
        dirty=false;revision=catalog->revision;visible.clear();
        const auto query=tradeFold(search.data());
        for(std::size_t i=0;i<catalog->items.size();++i) {
            const auto& item=catalog->items[i];
            if(item.slot==slot && (!compatibleOnly || item.gender<0 || gender<0 || item.gender==gender) &&
               (tradeContains(item.folded,query) || std::to_string(item.id)==query)) visible.push_back(i);
        }
    }
};
}
