#pragma once
#include "client_layout.hpp"
#include <windows.h>

namespace ftools::source {
bool updateNativeQuickCast(const ClientLayout&, bool enabled, HWND window) noexcept;
void stopNativeQuickCast() noexcept;
}
