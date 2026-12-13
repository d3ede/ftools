#pragma once
#include "client_layout.hpp"
#include "personal_item_frame.hpp"

namespace ftools::source {
PersonalItemFrameStatus updateNativePersonalItemFrame(const ClientLayout&, bool enabled, bool preserveCounters=false) noexcept;
void stopNativePersonalItemFrame() noexcept;
}
