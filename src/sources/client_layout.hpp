#pragma once
#include <array>
#include <cstdint>
#include <string_view>

namespace ftools::source {
struct Memory;
inline constexpr std::size_t ClientHandlerCount = 8;
// Absolute addresses discovered in the loaded image; no legacy address fallback.
struct ClientLayout {
    std::uint32_t base = 0, size = 0;
    std::array<std::uint32_t, ClientHandlerCount> handlers{};
    std::uint32_t player = 0, experience = 0, windows = 0, farmVtable = 0;
    std::uint32_t items = 0, itemCount = 0, objects = 0, lookup = 0;
    std::uint32_t notification = 0, centerText = 0, floatingText = 0;
    std::uint32_t receiptNotificationReturn = 0, moneyNotificationReturn = 0;
    std::uint32_t worldView=0,worldProjection=0,worldViewport=0;
    struct Camera {
        std::uint32_t object=0,update=0,setupProjection=0,projection=0,player=0,world=0,pickObjects=0,pickGround=0,pickActors=0;
        bool operator==(const Camera&) const = default;
    } camera{};
    struct QuickCast {
        std::uint32_t shortcut=0, inputReturn=0, retryReturn=0, manager=0;
        std::uint32_t world=0, skillProperties=0, skillCount=0, mouseWindow=0, activeMover=0;
        bool operator==(const QuickCast&) const = default;
    } quickCast{};
    std::uint32_t randomOptionUpdate=0;
    std::uint32_t appearanceBuild=0,appearanceActive=0;
    struct AppearancePreview {
        std::uint32_t create=0,motion=0,render=0,initialize=0,models=0,manager=0,device=0,matrices=0,camera=0;
        bool operator==(const AppearancePreview&) const = default;
    } appearancePreview;
    struct AppearanceWeapon {
        std::uint32_t load=0,name=0,models=0;
        bool operator==(const AppearanceWeapon&) const = default;
    } appearanceWeapon{};
    struct AppearancePose {
        std::uint32_t hand=0,dual=0;
        std::uint32_t render=0,effects=0,parts=0,parent=0,animate=0,weaponEffect=0,effectCreate=0,modelElement=0,wings=0;
        bool operator==(const AppearancePose&) const = default;
    } appearancePose{};
    std::uint32_t onlineGiftWorld=0, onlineGiftWorldVtable=0;
    struct Shops {
        std::uint32_t boards=0, vendorVtable=0, activePlayer=0, textReturn=0, fontReturn=0;
        std::array<std::uint32_t,2> drawReturns{};
        std::uint32_t fontHandler=0,closeHandler=0;
        bool operator==(const Shops&) const = default;
    } shops{};
    struct Trade {
        std::uint32_t vtable=0,manager=0,open=0,notify=0,findWhisper=0,createWhisper=0,jobs=0,receive=0;
        std::uint32_t tooltipBuild=0,richCreate=0,richDestroy=0;
        std::uint32_t offers=0x1098;
        bool validOffers() const noexcept {return offers>=0x1000 && offers<=0x2000 && !(offers&3);}
        bool operator==(const Trade&) const = default;
    } trade{};
    struct Chat {
        std::uint32_t parser=0,rebuild=0,manager=0,deliveryReturn=0;
        std::uint32_t channels=0; // Native history channel vector, followed by its count.
        std::uint32_t richMessage=0; // Expanded client's message wrapper, before item-link splitting.
        bool operator==(const Chat&) const = default;
    } chat{};
    struct PersonalItems {
        std::uint32_t slot=0,icon=0,iconReturn=0,fill=0,inventoryWindow=0;
        std::array<std::uint32_t,4> slotReturns{};
        bool operator==(const PersonalItems&) const = default;
    } personalItems{};
    struct Channel {
        std::uint32_t server=0,instance=0,selection=0;
        bool operator==(const Channel&)const=default;
    } channel{};
    struct ThemeLayout {
        std::uint32_t chatVtable=0,chatSize=0,chatInitialize=0,baseRect=0,setTexture=0,chatRect=0,chatDraw=0,chatNotify=0;
        std::uint32_t actionX=0,actionY=0;
        std::uint32_t outline=0,textOut=0,hotkeyReturn=0,actionButtonOffset=0;
        std::uint32_t activeEdit=0,editFocus=0,editBlur=0;
        bool operator==(const ThemeLayout&) const = default;
    } themeLayout{};
    // Discovered ABI variant; older fixtures/hosts retain their original layout.
    bool expandedWindows=false;
    bool operator==(const ClientLayout&) const = default;
};
// Discovery reads bounded PE sections once per connection, never per frame/hit.
bool discoverClientLayout(const Memory&, std::uint32_t base, ClientLayout&);
}
