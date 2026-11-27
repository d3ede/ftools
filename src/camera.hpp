#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace ftools {
enum class CameraStatus { Off, Waiting, Active, Unsupported, Error, Initializing };
using CameraPoint=std::array<float,3>;
struct CameraPose {
    CameraPoint eye{},target{};
    float zoom=0;
    std::uint32_t player=0,world=0;
};
inline float cameraDistance(CameraPoint a,CameraPoint b) {
    return std::hypot(a[0]-b[0],a[1]-b[1],a[2]-b[2]);
}
inline bool validCameraPose(const CameraPose& p) {
    for(auto point:{p.eye,p.target})for(float v:point)if(!std::isfinite(v) || std::abs(v)>10000000)return false;
    const float distance=cameraDistance(p.eye,p.target);
    return p.player && p.world && std::isfinite(p.zoom) && p.zoom>=0 && p.zoom<=1000 && distance>.05f && distance<1000;
}
struct CameraController {
    CameraPose previous{};
    double time=0;
    float radius=0,shift=0;
    bool ready=false;
    void reset(){*this={};}
    CameraPoint update(const CameraPose& pose,double now) {
        if(!validCameraPose(pose) || !std::isfinite(now)){reset();return pose.eye;}
        const float allowed=cameraDistance(pose.eye,pose.target);
        const double elapsed=now-time;
        const bool discontinuity=!ready || elapsed<=0 || elapsed>.25 || previous.player!=pose.player || previous.world!=pose.world ||
            cameraDistance(previous.target,pose.target)>20;
        const float dt=discontinuity ? 1.f/60:static_cast<float>(elapsed);
        // Keep the native collision direction and never extend beyond its result.
        // Manual zoom remains immediate; only recovery of the available radius lags.
        if(discontinuity || std::abs(previous.zoom-pose.zoom)>.0001f || allowed<=radius)radius=allowed;
        else radius=std::min(allowed,radius+(allowed-radius)*(-std::expm1(-dt/.22f)));
        const float horizontal=std::hypot(pose.eye[0]-pose.target[0],pose.eye[2]-pose.target[2])/allowed;
        const float proximity=std::clamp((radius-.7f)/3.f,0.f,1.f);
        const float desired=.18f*(proximity*proximity*(3-2*proximity))*std::clamp(horizontal*1.4f,0.f,1.f);
        if(discontinuity)shift=0;
        shift+=(desired-shift)*(-std::expm1(-dt/.15f));
        CameraPoint eye{};
        for(unsigned i=0;i<3;++i)eye[i]=pose.target[i]+(pose.eye[i]-pose.target[i])*(radius/allowed);
        previous=pose;time=now;ready=true;return eye;
    }
};
// Off-axis perspective: shift the composition without rotating or moving the
// camera. Shared native projection drives world geometry and labels. Legacy
// centered mouse rays need the matching viewport-coordinate correction below.
inline bool offsetCameraProjection(std::array<float,16>& matrix,float shift) {
    for(float v:matrix)if(!std::isfinite(v))return false;
    if(!std::isfinite(shift) || shift<0 || shift>.2f || std::abs(matrix[11]-1)>.0001f ||
       std::abs(matrix[15])>.0001f || matrix[0]<=0 || matrix[5]<=0 || std::abs(matrix[9])>.001f)return false;
    matrix[9]-=shift;return true;
}
inline int cameraPickY(int y,long height,float offset) {
    if(height<=0 || height>32768 || !std::isfinite(offset) || std::abs(offset)>.2f || y<-65536 || y>65536)return y;
    return y+static_cast<int>(std::lround(offset*height*.5f));
}
}
