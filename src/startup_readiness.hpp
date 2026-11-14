#pragma once
#include "sources/client_source.hpp"
namespace ftools {
// A visible login/loading window is not evidence that graphics initialization
// has finished. Require a verified character sample and the native in-world HUD.
inline bool startupReady(source::Status status,const source::Sample& sample) {
    const auto& hud=sample.hud;
    return status==source::Status::Ok && sample.characterId && sample.level &&
        sample.xpForLevel && sample.xpIntoLevel<sample.xpForLevel && hud.known &&
        hud.width>=128 && hud.height>=128 && hud.leftTop>0 &&
        hud.leftBottom>hud.leftTop && hud.leftBottom<=hud.height;
}
}
