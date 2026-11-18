#pragma once
#include <array>
#include <cmath>

namespace ftools {
inline bool perspectiveProjection(const std::array<float,16>& m) {
    for(float value:m)if(!std::isfinite(value))return false;
    return std::abs(m[11])>.5f && std::abs(m[15])<.01f;
}
inline bool orthographicProjection(const std::array<float,16>& m) {
    for(float value:m)if(!std::isfinite(value))return false;
    return std::abs(m[11])<.0001f && std::abs(m[15]-1)<.0001f;
}
// Observe depth-writing 3D work, then use the first validated world-to-UI
// transition. A present overlay or an unrelated offscreen pass cannot arm it.
struct WorldPass {
    bool open=false,perspective=false,depth=false,writes=true,geometry=false,handled=false,pretransformed=false;
    unsigned attempts=0;
    void begin(){open=true;geometry=false;}
    void end(){open=false;}
    void frame(){open=false;geometry=handled=false;attempts=0;}
    void clear(bool target,bool z){if(target){geometry=false;handled=false;}if(z)geometry=false;}
    void drawn(){if(open && (!perspective || pretransformed))geometry=false;else if(open && depth && writes)geometry=true;}
    bool candidate()const{return open && geometry && !handled && attempts<32;}
};
}
