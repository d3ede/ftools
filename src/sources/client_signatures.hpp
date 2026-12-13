#pragma once
#include <array>
#include <cstdint>
#include <string_view>

// Instruction anchors for the supported x86 ABI. Masked layout operands are
// accepted only after independent constructor/receiver/control cross-checks.
namespace ftools::source::signatures {
inline constexpr std::string_view quickCastShortcut =
    "55 8B EC 51 53 56 8B 75 0C 8B D9 8B C6 57 8B 3D ?? ?? ?? ?? 83 FE 33 7C 17";
inline constexpr std::string_view quickCastInput =
    "FF 76 10 51 8B CB E8 ?? ?? ?? ?? E9 ?? ?? ?? ?? 83 F8 0B";
inline constexpr std::string_view quickCastRetry =
    "8B 86 6C 16 00 00 8B 79 20 3D FF FF FF 7F 75 0D 57 8B CE E8 ?? ?? ?? ?? "
    "E9 ?? ?? ?? ?? 83 F8 FF 74 11 50 51 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? E9";
inline constexpr std::string_view quickCastMouseWindow =
    "3B 35 ?? ?? ?? ?? 74 29 A1 ?? ?? ?? ?? 85 C0 74 0E 6A 00 50 8B CE E8 ?? ?? ?? ?? 85 C0 75 12 "
    "B8 F0 D8 FF FF 8B C8 51 50 8B CE E8 ?? ?? ?? ?? EB 21 8B 8E AC 00 00 00 "
    "8B 86 A8 00 00 00 51 50 8B CE E8 ?? ?? ?? ??";
inline constexpr std::string_view themeSetTexture =
    "55 8B EC 56 FF 75 10 8B F1 B9 ?? ?? ?? ?? 68 FF 00 FF FF FF 75 0C FF 75 08 E8 ?? ?? ?? ?? "
    "89 86 E4 00 00 00 5E 5D C2 0C 00";
inline constexpr std::string_view themeChatConstructor =
    "C7 07 ?? ?? ?? ?? E8 ?? ?? ?? ?? 8D B7 DC 10 00 00 C6 45 FC 01 8B CE";
inline constexpr std::string_view themeChatDestructor =
    "8B 8F 74 1B 00 00 C7 07 ?? ?? ?? ?? 85 C9 74 10 8B 01 6A 01 FF 10";
inline constexpr std::string_view themeChatSize =
    "55 8B EC 83 E4 F0 83 EC 78 A1 ?? ?? ?? ?? 33 C4 89 44 24 74 56 8B F1 57 "
    "8B 8E 74 1B 00 00 85 C9 74 05 E8 ?? ?? ?? ?? 8B 56 24 33 C9 85 D2 7E 11 "
    "8B 46 20 8B 04 88 83 78 30 71";
inline constexpr std::string_view themeChatInitialize =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 B8 CC 1E 00 00 E8 ?? ?? ?? ?? "
    "A1 ?? ?? ?? ?? 33 C5 89 45 F0 56 57 50 8D 45 F4 64 A3 00 00 00 00 8B F9";
inline constexpr std::string_view themeBaseRect =
    "55 8B EC 83 E4 F8 83 EC 0C 0F 10 45 08 53 56 8B F1 8D 8E 98 00 00 00 57 "
    "0F 11 01 8B 86 88 00 00 00 8B 96 8C 00 00 00 8B 9E 90 00 00 00 8B BE 94 00 00 00";
inline constexpr std::string_view serverChannelSelection =
    "8B 4F 08 89 0D ?? ?? ?? ?? 8B 4F 40 89 0D ?? ?? ?? ?? 8B 0F 3B 0D ?? ?? ?? ?? 74 55";
inline constexpr std::string_view serverChannelInitialize =
    "C7 05 ?? ?? ?? ?? 00 00 00 00 C7 05 ?? ?? ?? ?? 00 00 00 00 C7 05 ?? ?? ?? ?? FF FF FF FF C7 05 ?? ?? ?? ?? 00 00 00 00";
inline constexpr std::string_view serverChannelConnect =
    "FF 35 ?? ?? ?? ?? C7 05 ?? ?? ?? ?? FF FF FF FF 8B 49 40 8B C1 C1 E0 04 05 ?? ?? ?? ?? 50 FF 34 8D";
inline constexpr std::string_view personalItemGrid =
    "8B 45 A8 2B 45 80 99 F7 7D A0 8B CA 8B D0 C1 E1 05 C1 E2 05 8B C1 83 C8 1F 89 4D A4 "
    "89 45 C8 8B C2 83 C8 1F 89 55 9C 89 4D C0 89 55 C4 89 45 CC";
inline constexpr std::string_view personalItemBinding =
    "F6 46 72 02 A1 ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? 3D 46 10 00 00 7F ?? 68 46 10 00 00";
inline constexpr std::string_view personalItemFill =
    "55 8B EC 83 E4 F8 51 53 56 57 8B F9 83 7F 1C 00 0F 84 ?? ?? ?? ?? 83 7D 1C 00 75 ?? "
    "83 7D 24 00 75 ?? 83 7D 20 00 75 ?? 83 7D 28 00";
inline constexpr std::string_view chatRebuild =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 20 56 57 A1 ?? ?? ?? ?? 33 C5 50 8D 45 F4 64 A3 00 00 00 00 8B F1 89 75 F0 68 00 00 00 FF 8D 8E 90 13 00 00 68 ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr std::string_view appearanceModelCreate =
    "56 8B F1 8B 8E 7C 10 00 00 85 C9 74 10 8B 01 6A 01 FF 10 C7 86 7C 10 00 00 00 00 00 00 A1 ?? ?? ?? ?? B9 ?? ?? ?? ?? 53 33 DB 6A 01 38 98 9C 06 00 00 0F 95 C3 83 C3 0B 53 6A 05 FF 35 ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr std::string_view appearanceModelDraw =
    "68 B4 02 00 00 FF 76 30 E8 ?? ?? ?? ?? 8D 4D 98 8B D0 E8 ?? ?? ?? ?? FF 76 30 F3 0F 10 86 78 10 00 00 8B C1 50 52 FF 35 ?? ?? ?? ?? F3 0F 11 45 C8 B9 ?? ?? ?? ?? FF B6 7C 10 00 00 0F 28 05 ?? ?? ?? ?? FF 75 84 0F 11 45 B0 C7 45 C0 9A 99 19 BF C7 45 C4 00 00 00 00 E8 ?? ?? ?? ??";
inline constexpr std::string_view appearanceUpdate =
    "55 8B EC 56 FF 75 08 8B F1 FF B6 78 01 00 00 0F B6 86 9C 06 00 00 FF B6 B0 06 00 00 FF B6 A8 06 00 00 50 E8 ?? ?? ?? ?? 8B 8E 78 01 00 00 8B 01 FF 50 5C";
inline constexpr std::string_view appearancePose =
    "55 8B EC 83 E4 F8 83 EC 0C 53 56 8B F1 57 8B 7D 08 6A 0A 8B 9E 78 01 00 00 89 7C 24 14 E8 ?? ?? ?? ?? "
    "8B 8E 24 03 00 00 89 44 24 14 F6 41 08 01";
inline constexpr std::string_view appearanceRender =
    "55 8B EC 83 E4 F0 81 EC 28 02 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 24 02 00 00 "
    "8B 45 0C 56 8B 75 08 57 8B F9 89 74 24 0C 89 44 24 1C 8B 97 08 01 00 00";
inline constexpr std::string_view appearanceEffects =
    "55 8B EC 83 E4 F8 83 EC 0C 83 3D ?? ?? ?? ?? 00 53 56 57 8B F1 74 0A 83 7D 10 0B";
inline constexpr std::string_view appearanceWings =
    "55 8B EC 83 E4 F0 81 EC E8 00 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 E4 00 00 00 "
    "8B 55 0C 56 8B 75 08 57 8B F9 89 74 24 10 8B 4D 10 89 4C 24 1C 83 BF AC 12 00 00 00";
inline constexpr std::string_view tradeConstructor =
    "55 8B EC 51 56 8B F1 89 75 FC E8 ?? ?? ?? ?? C7 06 ?? ?? ?? ?? 8B C6 C7 86 ?? ?? ?? ?? 00 00 00 00 C7 86 ?? ?? ?? ?? 00 00 00 00";
inline constexpr std::string_view tradeResponse =
    "55 8B EC 83 E4 F8 68 BD 03 00 00 B9 ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 74 0A FF 75 08 8B C8 E8 ?? ?? ?? ?? 8B E5 5D C2 04 00";
inline constexpr std::string_view tradeNotify =
    "55 8B EC 83 E4 F8 51 53 8B 5D 08 56 8B F1 57 8B 7D 0C 83 FB 06 0F 85 ?? ?? ?? ?? 81 FF 3A 02 00 00 75 14 68 55 02 10 88 B9 ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr std::string_view tradePrice =
    "8B 85 88 FE FF FF 33 C9 8B 50 34 85 D2 74 08 33 C9 39 48 30 0F 95 C1";
inline constexpr std::string_view tradeTooltip =
    "B9 ?? ?? ?? ?? 52 56 8B B5 88 FE FF FF 68 BD 03 00 00 50 56 E8 ?? ?? ?? ??";
inline constexpr std::string_view hit =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 6A FF 68 ?? ?? ?? ?? 64 "
    "A1 00 00 00 00 50 53 83 EC 68 A1 ?? ?? ?? ?? 33 C5 89 45 EC 56 57 50 8D 45 F4 64 A3 00 00 "
    "00 00 89 4D 9C 8B 43 0C 89 45 90";
inline constexpr std::string_view death =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 18 A1 ?? ?? ?? ?? 33 C5 89 45 F0 "
    "56 57 50 8D 45 F4 64 A3 00 00 00 00 89 4D E0";
inline constexpr std::string_view receipt =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC E4 00 00 00 A1 ?? ?? ?? ?? 33 C5 "
    "89 45 F0 56 57 50 8D 45 F4 64 A3 00 00 00 00 8B 75 0C 8D 8D 28 FF FF FF E8 ?? ?? ?? ?? 56 "
    "8D 8D 28 FF FF FF C7 45 FC 00 00 00 00 E8 ?? ?? ?? ?? 8B 7E 08 8B 46 0C 8D 4F 04";
inline constexpr std::string_view deserialize =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 81 EC D4 00 00 00 A1 ?? ?? ?? ?? 33 C5 "
    "89 45 F0 53 56 57 50 8D 45 F4 64 A3 00 00 00 00 8B D9 89 9D 24 FF FF FF 8B 75 08 F6 06 01";
inline constexpr std::string_view money =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 18 56 57 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 8B 75 0C";
inline constexpr std::string_view quantity =
    "55 8B EC 53 56 8B 75 0C 57 8B 56 08 8B 46 0C 8D 4A 01 3B C8 77 04 8A 3A EB 04 32 FF 8B C8";
inline constexpr std::string_view experience =
    "55 8B EC 83 E4 F8 8B 55 0C 83 EC 0C 8B 4A 0C 53 56 8B 72 08 57 8D 46 08 3B C1";
inline constexpr std::string_view itemUpdate =
    "55 8B EC 83 EC 14 53 56 8B 75 0C 57 8B 46 08 8B 4E 0C 40 3B C1 8B F9 0F 46 F8 89 7E 08";
inline constexpr std::string_view randomOptionUpdate =
    "55 8B EC 83 E4 F8 83 EC 0C 53 56 8B 75 0C 57 8B 4E 08 8B 46 0C 8D 51 01 3B D0 77 04 8A 39";
inline constexpr std::string_view randomOptionWrite =
    "0F B6 C7 3B 81 28 0A 00 00 73 44 69 C0 C8 00 00 00 03 81 2C 0A 00 00 83 78 08 00 74 32 "
    "85 C0 74 2E 80 FB 0A 75 10 8B 4C 24 0C 89 B8 80 00 00 00 89 88 84 00 00 00";
inline constexpr std::string_view onlineGiftUpdate =
    "8B 0D ?? ?? ?? ?? 5F 5E 85 C9 74 0F 52 FF 75 08 FF 75 FC FF 75 F8 E8 ?? ?? ?? ?? 8B E5 5D C2 04 00";
inline constexpr std::string_view onlineGiftState =
    "8D B1 94 10 00 00 8B 45 08 89 81 A8 10 00 00 A1 ?? ?? ?? ?? 03 45 0C 89 81 AC 10 00 00 "
    "8B 45 10 89 81 B0 10 00 00 8B 45 14 89 81 B4 10 00 00 C7 81 B8 10 00 00 00 00 00 00 8B CE 68 01 00 FF 7F";
inline constexpr std::string_view onlineGiftWorldType =
    "8D B7 94 10 00 00 C7 07 ?? ?? ?? ?? C7 87 78 10 00 00 00 00 00 00 C7 87 7C 10 00 00 00 00 00 00";
inline constexpr std::string_view shopBoards =
    "A1 ?? ?? ?? ?? 33 FF 85 C0 7E ?? 8B 55 08 85 FF 0F 88 ?? ?? ?? ?? 3B F8 "
    "0F 8D ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 8B 0C B9 39 51 78";
inline constexpr std::string_view shopBoardTime =
    "8B 45 08 89 47 78 C7 87 A8 00 00 00 00 40 9C 45 FF 15 ?? ?? ?? ?? 56 66 0F 6E C0 "
    "F3 0F E6 C0 C1 E8 1F F2 0F 58 04 C5 ?? ?? ?? ?? F2 0F 11 87 98 00 00 00";
inline constexpr std::string_view shopTitle =
    "83 BE 4C 0C 00 00 0F 76 0A 8B 85 ?? ?? ?? ?? 8B 00 EB 06 8D 86 38 0C 00 00";
inline constexpr std::string_view shopCloseHandler =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 08 56 57 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 8B 4D 0C 8B 71 08 8B 51 0C 8D 46 01";
inline constexpr std::string_view shopCloseBoard =
    "0F B6 45 0F 8D 8F B0 0B 00 00 50 E8 ?? ?? ?? ?? 80 7D 0F 00";
inline constexpr std::string_view shopWindow =
    "8B F1 89 75 F0 E8 ?? ?? ?? ?? C7 45 FC 00 00 00 00 8D 8E 70 10 00 00 "
    "C7 06 ?? ?? ?? ?? E8 ?? ?? ?? ?? C7 86 C0 02 00 00 00 00 00 00 8B C6 C7 86 A4 11 00 00 00 00 00 00 "
    "C7 86 A8 11 00 00 00 00 00 00 C7 86 A0 11 00 00 00 00 00 00";
inline constexpr std::string_view shopOpen =
    "A1 ?? ?? ?? ?? 8D BB B4 0B 00 00 8B 8B D4 02 00 00 8D B5 78 FF FF FF 68 4F 02 00 00 89 88 2C 0C 00 00 B9 1E 00 00 00 F3 A5";
inline constexpr std::string_view shopText =
    "66 0F 6E C7 0F 5B C0 6A 00 6A 00 6A 00 56 F3 0F 5C 05 ?? ?? ?? ?? F3 0F 2C C0 50 FF B5 04 F6 FF FF E8 ?? ?? ?? ?? "
    "8B 8D 0C F6 FF FF A1 ?? ?? ?? ??";
inline constexpr std::string_view shopTextFrame =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC";
inline constexpr std::string_view shopTextArgument =
    "8B 4E 24 89 45 A4 8B 43 10 89 45 C8 FF 30 8D 45 98 50 E8 ?? ?? ?? ??";
inline constexpr std::string_view shopFontCall =
    "6A 00 FF 73 1C 66 0F 6E D1 FF 73 18 8B 4E 24 52 66 0F 6E C8 57 83 EC 08 0F 5B D2 C7 04 24 00 00 80 3F 0F 5B C9 E8 ?? ?? ?? ??";
inline constexpr std::string_view shopFontFrame =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 40 53 56 57";
inline constexpr std::string_view shopFontStack =
    "33 C5 50 8D 45 F4 64 A3 00 00 00 00";
inline constexpr std::string_view shopGlyphFlush =
    "FF B6 D8 00 00 00 8B 46 5C 6A 00 6A 04 50 8B 00 FF 90 44 01 00 00 8B 46 60";
inline constexpr std::string_view shopGlyphDraw =
    "8B 8E D8 00 00 00 85 C9 74 11 8B 46 5C 51 6A 00 6A 04 50 8B 00 FF 90 44 01 00 00 8B 4D D8";
inline constexpr std::string_view player =
    "A1 ?? ?? ?? ?? 05 20 03 00 00 50 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 8B 8F 8C 10 00 00 05 D8 11 00 00";
inline constexpr std::string_view xp =
    "8B 91 4C 06 00 00 C1 E2 05 8B 82 ?? ?? ?? ?? 8B 92 ?? ?? ?? ?? C3";
inline constexpr std::string_view windows =
    "8B 0D ?? ?? ?? ?? 33 C0 85 C9 7E 1F 8B 35 ?? ?? ?? ?? 85 C0 78 2C 3B C1 7D 28 8B 14 86 81 7A 30 F1 03 00 00";
inline constexpr std::string_view farm =
    "C7 03 ?? ?? ?? ?? 0F 84 ?? ?? ?? ?? E8 ?? ?? ?? ?? 85 C0 0F 84 ?? ?? ?? ?? 8B 10 8B C8";
inline constexpr std::string_view items =
    "55 8B EC 8B 55 08 A1 ?? ?? ?? ?? 57 8B F9 85 D2 78 3D 3B D0 7D 39 56 72 04 33 F6 EB 08 A1 "
    "?? ?? ?? ?? 8B 34 90";
inline constexpr std::string_view lookup =
    "55 8B EC 83 EC 08 53 8B 5D 08 0F B6 C3 35 C5 9D 1C 81 69 D0 93 01 00 01 8B C3 C1 E8 08 0F "
    "B6 C0 56 8B F1 33 D0 8B C3 C1 E8 10 0F B6 C0 69 CA 93 01 00 01 C1 EB 18 33 C8 69 C1 93 01 "
    "00 01 8B CE 33 C3 69 C0 93 01 00 01 50 8D 45 08 50 8D 45 F8 50 E8 ?? ?? ?? ?? 8B 48 04 85 "
    "C9 74 1A 3B 4E 04 74 15 8B 45 0C 8B 49 0C 5E 5B 89 08 B8 01 00 00 00 8B E5 5D C2 08 00";
inline constexpr std::string_view notification =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 28 53 56 57 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 89 4D D8 E8 ?? ?? ?? ?? 8B C8 85 C9";
inline constexpr std::string_view centerText =
    "55 8B EC 83 E4 F8 83 EC 18 83 3D ?? ?? ?? ?? 03 56 57 7F 1C 83 3D ?? ?? ?? ?? 00";
inline constexpr std::string_view floatingText =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 51 56 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 83 3D ?? ?? ?? ?? 00 75 0B 80 3D ?? ?? ?? ?? 00";
inline constexpr std::array handlers{hit, death, receipt, deserialize, money, quantity, experience, itemUpdate};
// Updated client: expanded hit-handler locals and six-argument notifications.
inline constexpr std::string_view hitEntry =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 6A FF 68 ?? ?? ?? ?? 64 "
    "A1 00 00 00 00 50 53";
inline constexpr std::string_view hitExpanded =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC 6A FF 68 ?? ?? ?? ?? 64 "
    "A1 00 00 00 00 50 53 83 EC 78 A1 ?? ?? ?? ?? 33 C5 89 45 EC 56 57 50 8D 45 F4 64 A3 00 00 "
    "00 00 89 4D A4 8B 53 0C 89 55 B4";
inline constexpr std::string_view notificationExpanded =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 54 53 56 57 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 89 4D E0 C7 45 DC 00 00 00 00 E8 ?? ?? ?? ?? 8B C8 85 C9";
// Optional world-render snapshot. Operands relocate independently of code.
inline constexpr std::string_view cameraFrame =
    "51 C7 04 24 00 00 70 41 B9 ?? ?? ?? ?? FF 35 ?? ?? ?? ?? E8 ?? ?? ?? ?? FF 35 ?? ?? ?? ?? B9 ?? ?? ?? ?? FF 35 ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr std::string_view cameraProjection =
    "55 8B EC 83 E4 F0 83 EC 3C A1 ?? ?? ?? ?? 33 C4 89 44 24 38 8B 45 08 89 44 24 08 A1 ?? ?? ?? ?? 57 8B F9 0F 10 40 78";
inline constexpr std::string_view cameraUpdate =
    "55 8B EC 83 E4 F0 81 EC 98 00 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 94 00 00 00 A1 ?? ?? ?? ?? 56 57 8B F9 89 7C 24 2C 85 C0";
inline constexpr std::string_view cameraPickObjects =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC B8 E8 9C 00 00 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 33 C5 89 45 FC 83 3D ?? ?? ?? ?? 00 0F 10 43 24 8B 43 18";
inline constexpr std::string_view cameraPickActors =
    "53 8B DC 83 EC 08 83 E4 F8 83 C4 04 55 8B 6B 04 89 6C 24 04 8B EC B8 E8 9C 00 00 E8 ?? ?? ?? ?? A1 ?? ?? ?? ?? 33 C5 89 45 FC 83 3D ?? ?? ?? ?? 00 0F 10 43 20 56 8B 73 08 57 8B 7B 0C";
inline constexpr std::string_view cameraPickGround =
    "55 8B EC 83 E4 F0 81 EC 58 01 00 00 A1 ?? ?? ?? ?? 33 C4 89 84 24 54 01 00 00 83 3D ?? ?? ?? ?? 00 8B 45 1C 0F 10 45 0C";
inline constexpr std::string_view worldSnapshot =
    "0F 10 05 ?? ?? ?? ?? 8B 85 ?? ?? ?? ?? 68 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? 50 "
    "0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? 0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? "
    "0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? 0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? "
    "0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? 0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? "
    "0F 10 05 ?? ?? ?? ?? 0F 11 05 ?? ?? ?? ?? 8B 00 FF 90 C0 00 00 00";
struct Guard { std::size_t handler; std::uint32_t offset; std::string_view bytes; };
// Character type, inventory storage/stride and quantity width used by the decoders.
inline constexpr std::array guards{
    Guard{4, 0x7d, "83 B8 70 01 00 00 05 0F 44 F8"},
    Guard{5, 0x82, "8B 8C 81 0C 0A 00 00 3B 51 0C 73 68 69 F2 C8 00 00 00 03 71 10 83 7E 08 00"},
    Guard{5, 0xae, "66 89 7E 70"},
    Guard{6, 0x70, "83 B8 70 01 00 00 05 0F 44 C8"}
};
}

namespace ftools::source::signatures::expanded {
inline constexpr std::string_view serverChannelSelection =
    "8B 4F 08 89 0D ?? ?? ?? ?? 8B 4F 40 89 0D ?? ?? ?? ?? 8B 0F 3B 0D ?? ?? ?? ?? 74 57";
inline constexpr std::string_view personalItemBinding =
    "F6 46 72 02 A1 ?? ?? ?? ?? 74 ?? 3D 46 10 00 00 7F ?? 68 46 10 00 00";
inline constexpr std::string_view onlineGiftState =
    "8D B1 B4 10 00 00 8B 45 08 89 81 C8 10 00 00 A1 ?? ?? ?? ?? 03 45 0C 89 81 CC 10 00 00 "
    "8B 45 10 89 81 D0 10 00 00 8B 45 14 89 81 D4 10 00 00 C7 81 D8 10 00 00 00 00 00 00 8B CE 68 01 00 FF 7F";
inline constexpr std::string_view onlineGiftWorldType =
    "8D B7 B4 10 00 00 C7 07 ?? ?? ?? ?? C7 87 98 10 00 00 00 00 00 00 C7 87 9C 10 00 00 00 00 00 00";
inline constexpr std::string_view shopWindow =
    "8B F1 89 75 F0 E8 ?? ?? ?? ?? C7 45 FC 00 00 00 00 8D 8E 90 10 00 00 "
    "C7 06 ?? ?? ?? ?? E8 ?? ?? ?? ?? C7 86 C4 02 00 00 00 00 00 00 8B C6 C7 86 C4 11 00 00 00 00 00 00 "
    "C7 86 C8 11 00 00 00 00 00 00 C7 86 C0 11 00 00 00 00 00 00";
inline constexpr std::string_view appearanceModelCreate =
    "56 8B F1 8B 8E 9C 10 00 00 85 C9 74 10 8B 01 6A 01 FF 10 C7 86 9C 10 00 00 00 00 00 00 A1 ?? ?? ?? ?? B9 ?? ?? ?? ?? 53 33 DB 6A 01 38 98 9C 06 00 00 0F 95 C3 83 C3 0B 53 6A 05 FF 35 ?? ?? ?? ?? E8 ?? ?? ?? ??";
inline constexpr std::string_view tradePrice =
    "8B 85 B8 FD FF FF 33 C9 8B 50 34 85 D2 74 08 33 C9 39 48 30 0F 95 C1";
inline constexpr std::string_view tradeTooltip =
    "B9 ?? ?? ?? ?? 52 56 8B B5 B8 FD FF FF 68 BD 03 00 00 50 56 E8 ?? ?? ?? ??";
inline constexpr std::string_view appearanceModelDraw =
    "68 B4 02 00 00 FF 71 30 E8 ?? ?? ?? ?? 8D 4D 98 8B D0 E8 ?? ?? ?? ?? "
    "8B 45 94 C7 45 C0 9A 99 19 BF C7 45 C4 00 00 00 00 FF 70 30 F3 0F 10 80 98 10 00 00 "
    "51 52 FF 35 ?? ?? ?? ?? F3 0F 11 45 C8 B9 ?? ?? ?? ?? FF B0 9C 10 00 00 0F 28 05 ?? ?? ?? ?? 56 0F 11 45 B0 E8 ?? ?? ?? ??";
inline constexpr std::string_view chatRebuild =
    "55 8B EC 6A FF 68 ?? ?? ?? ?? 64 A1 00 00 00 00 50 83 EC 2C 56 57 A1 ?? ?? ?? ?? 33 C5 50 "
    "8D 45 F4 64 A3 00 00 00 00 8B F1 89 75 F0 8B 8E 50 1B 00 00 8D BE B8 13 00 00";
inline constexpr std::string_view chatEdit =
    "55 8B EC 83 E4 F8 83 EC 0C 53 56 57 FF 75 10 8B D9 8B B3 70 07 00 00 8D BB 28 07 00 00";

}
