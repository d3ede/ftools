#pragma once
#include <cstdint>

namespace ftools {
// A gesture belongs to the side that received its press, through its release.
// Hovering a control must not steal a game release or leak a UI release.
class MouseOwnership {
public:
    bool pointer(bool hit) const { return owned_ || (!forwarded_ && hit); }
    bool press(std::uint32_t button,bool hit) {
        if(!button) return pointer(hit);
        if(forwarded_ || !pointer(hit)) { forwarded_|=button; return false; }
        owned_|=button; return true;
    }
    bool release(std::uint32_t button) {
        const bool consumed=(owned_&button)!=0;
        owned_&=~button; forwarded_&=~button;
        return consumed;
    }
    bool captured() const { return owned_!=0; }
    void reset() { owned_=forwarded_=0; }
private:
    std::uint32_t owned_=0,forwarded_=0;
};
}
