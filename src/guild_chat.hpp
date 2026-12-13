#pragma once
#include <array>
#include <cstdint>
namespace ftools {
inline constexpr std::array<std::uint32_t,3> GuildChatColors{0xff5fffd2,0xff66d9ff,0xfff2d28c};
inline constexpr int DefaultGuildChatColor=2;
inline constexpr std::uint32_t GuildChatChannel=0x10;
inline constexpr int guildChatPreset(int value) noexcept {return value>=0 && value<static_cast<int>(GuildChatColors.size()) ? value:DefaultGuildChatColor;}
}
