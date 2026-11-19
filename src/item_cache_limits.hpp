#pragma once
#include <cstddef>
#include "touch_statistics.hpp"
namespace ftools {
inline constexpr std::size_t ItemVisualCapacity=256+TouchItemCapacity;
// Every retained item can own a texture, plus the separate loot currency icon.
inline constexpr std::size_t ItemTextureCapacity=ItemVisualCapacity+1;
}
