#pragma once
#include "source_core.hpp"
namespace ftools::source {
bool startEventTap(std::uint32_t base) noexcept;
void stopEventTap() noexcept;
Status drainEventTap(std::uint32_t playerId, std::uint32_t characterId, EventTotals& totals) noexcept;
}
