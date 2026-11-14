#pragma once
#include <cstdint>
#include <string>
namespace ftools {
inline constexpr uint64_t PenyaPerPerin=100000000;
struct Currency { uint64_t perin, penya; };
inline Currency splitCurrency(uint64_t penya) { return {penya/PenyaPerPerin,penya%PenyaPerPerin}; }
inline std::string grouped(uint64_t n) {
    auto text=std::to_string(n);
    for(int i=static_cast<int>(text.size())-3;i>0;i-=3) text.insert(static_cast<size_t>(i)," ");
    return text;
}
// Display shortening uses integer arithmetic; stored amounts remain exact.
inline std::string compactCurrency(uint64_t n) {
    uint64_t divisor=1; const char* suffix="";
    if(n>=1000000000) {divisor=1000000000;suffix="kkk";}
    else if(n>=1000000) {divisor=1000000;suffix="kk";}
    else if(n>=1000) {divisor=1000;suffix="k";}
    if(divisor==1) return std::to_string(n);
    auto text=std::to_string(n/divisor);
    const auto fraction=(n%divisor)*100/divisor;
    if(fraction) {
        auto decimals=std::to_string(100+fraction).substr(1);
        while(decimals.back()=='0') decimals.pop_back();
        text+='.';text+=decimals;
    }
    return text+suffix;
}
}
