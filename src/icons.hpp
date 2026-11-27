#pragma once
#include <d3d9.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <cstdint>
#include <array>
#include "item_cache_limits.hpp"
namespace ftools {
class Icons {
public:
    IDirect3DTexture9* penya=nullptr;
    IDirect3DTexture9* perin=nullptr;
    IDirect3DTexture9* lootPenya=nullptr;
    IDirect3DTexture9* logo=nullptr;
    void load(IDirect3DDevice9* device,const std::filesystem::path& root);
    void beginFrame() { ++frame_; }
    // Returned textures stay valid through the current frame.
    IDirect3DTexture9* item(std::string_view filename);
    IDirect3DTexture9* appearanceSlot(unsigned slot);
    ~Icons();
private:
    IDirect3DDevice9* device_=nullptr;
    std::filesystem::path root_;
    std::uint64_t frame_=0;
    struct ItemTexture {IDirect3DTexture9* image=nullptr;std::uint64_t retryAfter=0,lastUsed=0;};
    std::unordered_map<std::string,ItemTexture> items_;
    std::array<IDirect3DTexture9*,7> appearance_{};
    std::array<bool,7> appearanceLoaded_{};
};
}
