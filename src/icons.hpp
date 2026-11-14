#pragma once
#include <d3d9.h>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
namespace ftools {
class Icons {
public:
    IDirect3DTexture9* penya=nullptr;
    IDirect3DTexture9* perin=nullptr;
    IDirect3DTexture9* logo=nullptr;
    void load(IDirect3DDevice9* device,const std::filesystem::path& root);
    IDirect3DTexture9* item(std::string_view filename);
    ~Icons();
private:
    IDirect3DDevice9* device_=nullptr;
    std::filesystem::path root_;
    std::unordered_map<std::string,IDirect3DTexture9*> items_;
};
}
