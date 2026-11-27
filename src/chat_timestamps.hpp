#pragma once
#include <array>
#include <cstdio>
namespace ftools {
enum class ChatTimestampStatus { Off, Active, Waiting, Unsupported, Error };
inline constexpr unsigned ChatTimestampLength=8;
using ChatTimestamp=std::array<char,ChatTimestampLength+1>;
inline ChatTimestamp chatTimestamp(unsigned hour,unsigned minute) {
    ChatTimestamp result{};
    if(hour<24 && minute<60)std::snprintf(result.data(),result.size(),"[%02u:%02u] ",hour,minute);
    return result;
}
}
