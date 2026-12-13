#pragma once
#include <array>
#include <cstdint>
struct IDirect3DBaseTexture9;
namespace ftools {
// Item tabs may submit the stack text after all icon draws. Common bank
// shows three independent tabs at once. Never include the spaces between.
struct NativeItemGrids {
    using Box=std::array<float,4>;
    std::array<Box,3> boxes{};
    bool empty() const noexcept {return boxes[0][2]<=boxes[0][0];}
    static bool itemTab(unsigned window,unsigned child) noexcept {
        // ResData window/control pairs. WIDC_TABCTRL1 alone also matches
        // character, guild, mail and other text-only tabs.
        switch(window) {
            case 204: case 280: case 887: return child==105; // Bank, shop, inventory
            case 336: case 398: case 948: case 1025: return child==580; // Guild bank, items, chest, collector
            case 396: return child==583 || child==628 || child==629; // Common bank
            case 689: return child==582 || child==757; // Extra bags
            default: return false;
        }
    }
    void addTab(Box tab) noexcept {
        // The scroll bar is on the right, the tab caption below the rows.
        // Do not change their contrast, particularly in a scrolled grid.
        if(tab[2]-tab[0]<46 || tab[3]-tab[1]<50)return;
        tab[2]-=14;tab[3]-=18;
        for(auto& box:boxes)if(box[2]<=box[0]){box=tab;break;}
    }
};
struct NativeSkinTextPanel {
    IDirect3DBaseTexture9* texture=nullptr;
    std::array<float,4> bounds{};
    NativeItemGrids grids{};
};
struct NativeSkinSurface {
    std::array<float,4> bounds{};
    std::uint32_t color=0;
    bool outline=false;
};
}
