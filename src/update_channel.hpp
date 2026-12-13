#pragma once
#include <string_view>
namespace ftools {
inline constexpr std::string_view UpdateRepository = "https://github.com/d3ede/ftools";
inline constexpr std::string_view UpdateManifestUrl = "https://github.com/d3ede/ftools/releases/latest/download/FTools-update.ini";
// Separate from the legacy pair installer. This feed is informational only.
inline constexpr std::string_view ModUpdateManifestUrl = "https://github.com/d3ede/ftools/releases/latest/download/FTools-mod-update.ini";
inline constexpr wchar_t ModloaderUpdateManifestUrl[] = L"https://github.com/d3ede/ftools/releases/latest/download/FTools-modloader-update.ini";
}
