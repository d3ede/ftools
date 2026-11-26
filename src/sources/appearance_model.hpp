#pragma once
#include "client_layout.hpp"
#include "source_core.hpp"
#include <memory>
struct IDirect3DDevice9;
struct IDirect3DTexture9;
namespace ftools::source {
class AppearanceModel {
public:
    AppearanceModel();
    ~AppearanceModel();
    IDirect3DTexture9* render(const Memory&,const ClientLayout&,IDirect3DDevice9*,const AppearanceOptions&,unsigned width,unsigned height,float rotation,AppearancePreviewStatus&);
    void clear() noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
