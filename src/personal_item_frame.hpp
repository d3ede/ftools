#pragma once
#include <array>
#include <cstdint>

namespace ftools {
enum class PersonalItemFrameStatus { Off, Waiting, Active, Unsupported, Error };

struct PersonalItemFrameStrip {
    int left, top, right, bottom;
    std::array<std::uint32_t,4> colors; // ARGB, in row order.
};

// Native slot background is 31 by 31. Leave the rounded corners and slot gap clear.
inline constexpr std::array<PersonalItemFrameStrip,4> PersonalItemFrame{{
    {3,0,28,2,  {0xffbd4538,0xffbd4538,0x80ef977e,0x80ef977e}},
    {3,29,28,31,{0x80dc7764,0x80dc7764,0xff9f382c,0xff9f382c}},
    {0,2,2,29,  {0xffbd4538,0x80ef977e,0xff9f382c,0x80dc7764}},
    {29,2,31,29,{0x80ef977e,0xffb54235,0x80dc7764,0xff9f382c}},
}};
}
