#pragma once
#include "client_layout.hpp"
#include "camera.hpp"
namespace ftools::source {
CameraStatus updateNativeCamera(const ClientLayout&,bool enabled) noexcept;
void stopNativeCamera() noexcept;
}
