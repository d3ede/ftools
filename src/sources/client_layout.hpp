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
    std::uint32_t randomOptionUpdate=0;
    std::uint32_t appearanceBuild=0,appearanceActive=0;
    struct AppearancePreview {
        std::uint32_t create=0,motion=0,render=0,initialize=0,models=0,manager=0,device=0,matrices=0,camera=0;
        bool operator==(const AppearancePreview&) const = default;
    } appearancePreview;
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
        bool operator==(const Trade&) const = default;
    } trade{};
    struct Chat {
        std::uint32_t parser=0,rebuild=0,manager=0,deliveryReturn=0;
        bool operator==(const Chat&) const = default;
    } chat{};
    bool operator==(const ClientLayout&) const = default;
};
// Discovery reads bounded PE sections once per connection, never per frame/hit.
bool discoverClientLayout(const Memory&, std::uint32_t base, ClientLayout&);
}
