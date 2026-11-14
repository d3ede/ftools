#pragma once
#include <algorithm>
#include <cmath>
namespace ftools {
struct Layout {
    float scale, width, height;
    bool narrow;
};
inline Layout layout(float width, float height, float requested) {
    // At small resolutions reflow/scroll rather than shrinking text indefinitely.
    const float scale = std::min(requested, std::max(.75f,
        std::min((width - 20.f) / 670.f,(height - 20.f) / 530.f)));
    const float w = std::min(900.f * scale, std::max(1.f, width - 20.f));
    const float h = std::min(590.f * scale, std::max(1.f, height - 20.f));
    return {scale, w, h, w / scale < 850};
}
inline float approach(float value, float target, float dt, bool animate) {
    return animate ? value + (target - value) * (1.f - std::exp(-16.f * std::clamp(dt, 0.f, .1f))) : target;
}
inline float keepOnScreen(float position, float extent, float available, float margin = 8) {
    return std::clamp(position, std::min(margin, std::max(0.f, available - extent)),
                      std::max(margin, available - extent - margin));
}
}
