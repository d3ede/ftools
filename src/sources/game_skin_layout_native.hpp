#pragma once
#include "client_layout.hpp"
#include <filesystem>
#include <array>
#include "../game_skin_surface.hpp"
struct IDirect3DDevice9;
struct IDirect3DBaseTexture9;
namespace ftools::source {
using NativeTextInk=unsigned(*)(IDirect3DDevice9*,int,int,unsigned,const char*) noexcept;
void setNativeGameTextInk(NativeTextInk) noexcept;
using NativeSurfaceInk=void(*)(IDirect3DDevice9*,NativeSkinSurface&) noexcept;
void setNativeGameSurfaceInk(NativeSurfaceInk) noexcept;
bool nativeGamePanelBounds(IDirect3DBaseTexture9*,std::array<float,4>&,NativeItemGrids* =nullptr) noexcept;
bool nativeGameMessageBounds(IDirect3DBaseTexture9*,std::array<float,4>&) noexcept;
bool nativeGameMessageText(IDirect3DDevice9*,std::array<float,4>&) noexcept;
bool nativeGameTextPanel(IDirect3DDevice9*,NativeSkinTextPanel&) noexcept;
bool nativeGameFocusedEdit(IDirect3DBaseTexture9*,std::array<float,4>&) noexcept;
bool nativeGameActionOrigin(std::array<float,2>&) noexcept;
bool nativeGameSurface(IDirect3DDevice9*,NativeSkinSurface&) noexcept;
bool nativeGameHotkeyText(IDirect3DDevice9*) noexcept;
bool nativeGamePenyaText(IDirect3DDevice9*) noexcept;
bool nativeGameActionButton(IDirect3DBaseTexture9*) noexcept;
bool nativeChatSendActive() noexcept;
bool updateNativeGameLayout(const ClientLayout&,bool gold,IDirect3DDevice9*,const std::filesystem::path&,bool original=false) noexcept;
void stopNativeGameLayout() noexcept;
}
