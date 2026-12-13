#pragma once
#include "source_core.hpp"
#include "appearance_animation.hpp"
namespace ftools::source {
inline constexpr std::uint32_t AppearanceCrossbowItem=5495;
inline constexpr unsigned AppearanceCrossbowStand=CrossbowStandMotion;
// Restrict a filename substitution to one synchronous character-model build.
// Equipment and native look IDs remain authentic. Render-only animation and
// attachment scopes never participate in the character's gameplay updates.
struct WeaponAppearanceScope {
    WeaponAppearanceScope(const Memory&,const ClientLayout&,std::uint32_t model,std::uint32_t item) noexcept;
    ~WeaponAppearanceScope();
    WeaponAppearanceScope(const WeaponAppearanceScope&)=delete;
    WeaponAppearanceScope& operator=(const WeaponAppearanceScope&)=delete;
    WeaponAppearanceScope* previous=nullptr;
    std::uint32_t model=0;
    std::array<char,128> filename{};
    bool ready=true,failed=false;
};
void watchWeaponAppearanceModel(std::uint32_t model) noexcept;
std::uint64_t weaponAppearanceRevision() noexcept;
bool updateWeaponAppearancePose(const Memory&,const ClientLayout&,std::uint32_t player,std::uint32_t item,const AppearanceGlow& = {}) noexcept;
void stopWeaponAppearancePose() noexcept;
bool prepareWeaponAppearanceGrip(const Memory&,const ClientLayout&,std::uint32_t model,std::uint32_t item) noexcept;
}
