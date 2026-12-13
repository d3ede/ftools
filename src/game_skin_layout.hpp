#pragma once
#include <array>
#include <cstdint>

namespace ftools {
struct SkinRect {
    int left=0,top=0,right=0,bottom=0;
    bool operator==(const SkinRect&) const = default;
    int width() const noexcept {return right-left;}
    int height() const noexcept {return bottom-top;}
};
struct SkinControlLayout {
    std::uint32_t id=0;
    SkinRect rect{};
    bool hidden=false;
};
// Client-relative coordinates, shared by native window resizing and tests.
// Six pixels of non-client frame remain outside these rectangles. They are
// genuine native resize targets, not a border painted over interactive content.
inline SkinRect goldChatClient(SkinRect window) noexcept {
    return {window.left+6,window.top+6,window.right-6,window.bottom-6};
}
inline SkinRect goldChatAboveTaskbar(SkinRect chat,SkinRect bar) noexcept {
    if(bar.height()<32 || bar.height()>128 || bar.width()<300 ||
       chat.right<=bar.left || chat.left>=bar.right || chat.bottom<=bar.top || chat.top>=bar.bottom)return chat;
    const int bottom=bar.top-4;
    if(bottom<chat.height())return chat;
    return {chat.left,bottom-chat.height(),chat.right,bottom};
}
inline std::array<SkinControlLayout,15> goldChatLayout(int width,int height,bool send=false) noexcept {
    if(width<300 || width>8192 || height<60 || height>8192)return {};
    const int row=height-(send?46:40);
    return {{
        {113,{6,8,width-2,row-4}}, // history clears the rounded frame and its inner bevel
        {107,{26,height-(send?22:20),width-(send?74:28),height-(send?6:4)}}, // edit and caret
        {162,{4,height-(send?22:20),24,height-(send?6:4)}}, // macro
        {549,{2,row,28,row+16}},
        {348,{33,row,59,row+16}},
        {325,{64,row,90,row+16}},
        {335,{95,row,121,row+16}},
        {338,{126,row,152,row+16}},
        {239,{width-68,row-2,width-48,row+18}},
        {570,{width-44,row-2,width-24,row+18}},
        {116,{width-20,row-2,width,row+18}},
        {525,{width-(send?70:24),height-(send?22:20),width-(send?50:4),height-(send?6:4)}}, // native IME indicator
        {512,{},true}, // old text lock control
        {324,{},true}, // old move-lock control
        {304,send ? SkinRect{width-46,height-25,width,height-2}:SkinRect{},!send}, // original 46x23 send artwork
    }};
}
}
