#pragma once
#include "client_layout.hpp"
#include "source_core.hpp"
namespace ftools::source {
AppearanceApply updateNativeAppearance(const Memory&,const ClientLayout&,const AppearanceOptions&,int& gender);
void stopNativeAppearance() noexcept;
}
