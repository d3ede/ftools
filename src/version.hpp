#pragma once
#include <string_view>
#include <cstdint>
namespace ftools {
inline constexpr std::string_view Version = "t3";
inline constexpr bool Unreleased = false;
// The public tN sequence also supplies the monotonic modloader release counter.
inline constexpr uint64_t ReleaseBuild = [] {
    if(Version.size()<2 || Version.front()!='t' || Version[1]=='0') return uint64_t{0};
    uint64_t value=0;
    for(size_t i=1;i<Version.size();++i) {
        if(Version[i]<'0' || Version[i]>'9') return uint64_t{0};
        value=value*10+uint64_t(Version[i]-'0');
        if(value>UINT32_MAX) return uint64_t{0};
    }
    return value;
}();
static_assert(ReleaseBuild>0);
}
