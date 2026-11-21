#pragma once
#include <cstdint>
#include <d3d9.h>

namespace ftools {
namespace source { struct ShopDrawOrigin; }
// Internal native-host callbacks. The existing device draw hook changes only
// fixed-function render state for the verified glyph draw.
bool visitedShopTintWanted() noexcept;
bool isVisitedShopDraw(const source::ShopDrawOrigin&) noexcept;

class ShopNameTint {
public:
    explicit ShopNameTint(IDirect3DDevice9* device) noexcept : device_(device) {
        if(!device_) return;
        DWORD operation=0,first=0,second=0;
        if(FAILED(device_->GetTextureStageState(0,D3DTSS_COLOROP,&operation)) ||
           FAILED(device_->GetTextureStageState(0,D3DTSS_COLORARG1,&first)) ||
           FAILED(device_->GetTextureStageState(0,D3DTSS_COLORARG2,&second)) ||
           FAILED(device_->GetRenderState(D3DRS_TEXTUREFACTOR,&factor_))) return;
        if(first==D3DTA_DIFFUSE && (operation==D3DTOP_SELECTARG1 || (operation==D3DTOP_MODULATE && second==D3DTA_TEXTURE)))
            argument_=D3DTSS_COLORARG1;
        else if(second==D3DTA_DIFFUSE && (operation==D3DTOP_SELECTARG2 || (operation==D3DTOP_MODULATE && first==D3DTA_TEXTURE)))
            argument_=D3DTSS_COLORARG2;
        else return;
        if(FAILED(device_->SetRenderState(D3DRS_TEXTUREFACTOR,D3DCOLOR_ARGB(255,0,128,0)))) return;
        if(SUCCEEDED(device_->SetTextureStageState(0,argument_,D3DTA_TFACTOR))) active_=true;
        else device_->SetRenderState(D3DRS_TEXTUREFACTOR,factor_);
    }
    ShopNameTint(const ShopNameTint&)=delete;
    ShopNameTint& operator=(const ShopNameTint&)=delete;
    ~ShopNameTint() {
        if(!active_) return;
        device_->SetTextureStageState(0,argument_,D3DTA_DIFFUSE);
        device_->SetRenderState(D3DRS_TEXTUREFACTOR,factor_);
    }
private:
    IDirect3DDevice9* device_;
    DWORD factor_=0;
    D3DTEXTURESTAGESTATETYPE argument_=D3DTSS_COLORARG1;
    bool active_=false;
};
}
