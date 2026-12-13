#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <span>
#include <string_view>
namespace ftools {
inline constexpr unsigned CrossbowStandMotion=2385;
inline constexpr unsigned BowRunMotion=2333;
using AppearanceMotionName=std::array<char,32>;
inline std::string_view appearanceMotionName(const AppearanceMotionName& name) {
    const auto end=std::find(name.begin(),name.end(),'\0');
    return end==name.end() ? std::string_view{}:std::string_view(name.data(),end-name.begin());
}
// Select animation resources, never action IDs or motion-event attributes.
inline unsigned crossbowVisualMotion(unsigned natural,unsigned action,std::span<const AppearanceMotionName> names) {
    const auto valid=[&](unsigned id){return id<names.size() && !appearanceMotionName(names[id]).empty();};
    // Use the ordinary bow's armed run while retaining the crossbow attachment.
    if(action==5 && valid(BowRunMotion) && appearanceMotionName(names[BowRunMotion])=="AtkRun-13")return BowRunMotion;
    if(action<=28 && valid(CrossbowStandMotion+action))return CrossbowStandMotion+action;
    if(!valid(natural))return natural;
    const auto name=appearanceMotionName(names[natural]);
    if(!name.starts_with("Skl") || name.starts_with("SklCracks"))return natural;
    constexpr std::array pairs={
        std::pair{"SklAcrBow","SklCracksBow"},std::pair{"SklAcrAimed","SklCracksAimed"},
        std::pair{"SklAcrSilent","SklCracksSilent"},std::pair{"SklAcrRain","SklCracksRain"},
        std::pair{"SklRagIceArr","SklCracksIceArr"},std::pair{"SklRagFlamea","SklCracksFlamea"},
        std::pair{"SklRagPierci","SklCracksPierci"},std::pair{"SklRagPoison","SklCracksPoison"},
        std::pair{"SklRagSltaro","SklCracksSltaro"},std::pair{"SklRagTriple","SklCracksFlamea"},
        std::pair{"SklBowControlInc","SklCracksControlIncrease01"},std::pair{"SklBowHakeEye","SklCracksHwakEye01"},
        std::pair{"SklBowPowerInc","SklCracksPowerIncrease01"},std::pair{"SklBowRangeStrike","SklCracksRangeStrike01"}
    };
    std::string_view wanted="SklCracksBow";
    for(auto [from,to]:pairs)if(name==from){wanted=to;break;}
    for(unsigned id=0;id<names.size();++id)if(appearanceMotionName(names[id])==wanted)return id;
    return natural;
}
inline float appearanceVisualFrame(float frame,int realFrames,int visualFrames) {
    if(!std::isfinite(frame) || realFrames<=1 || visualFrames<=1)return 0;
    return std::clamp(frame/static_cast<float>(realFrames-1),0.f,1.f)*static_cast<float>(visualFrames-1);
}
// All five levels of normal, fire, water, wind, electricity and earth effects.
inline unsigned crossbowVisualEffect(unsigned resource) {
    return resource>=2225 && resource<2255 ? resource-30:resource;
}
inline std::array<char,96> crossbowVisualEffectName(unsigned resource) {
    std::array<char,96> result{};
    if(resource<2195 || resource>=2225)return result;
    const unsigned family=(resource-2195)/5,level=(resource-2195)%5+1;
    constexpr std::array normal={"white","fire","water","wind","electronic","ground"};
    std::snprintf(result.data(),result.size(),"fly_wfx_%s_crossbow_lv_%u",normal[family],level);
    return result;
}
}
