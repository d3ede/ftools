#pragma once

namespace ftools {
// The client paints an icon and its outlined quantity together. Track that
// synchronous draw across both native text and DX9, including nested slots.
class ItemSlotDraw {
    static inline thread_local bool drawing_=false;
    bool previous_=drawing_;
public:
    ItemSlotDraw() noexcept {drawing_=true;}
    ~ItemSlotDraw(){drawing_=previous_;}
    ItemSlotDraw(const ItemSlotDraw&)=delete;
    ItemSlotDraw& operator=(const ItemSlotDraw&)=delete;
    static bool active() noexcept {return drawing_;}
};
}
