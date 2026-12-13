#pragma once
#include <array>
#include <d3d9.h>
#include "game_skin_surface.hpp"
namespace ftools {
bool gameSkinWanted() noexcept;
unsigned nativeGameTextInk(IDirect3DDevice9*,int,int,unsigned,const char*) noexcept;
void nativeGameSurfaceInk(IDirect3DDevice9*,NativeSkinSurface&) noexcept;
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
struct GameSkinDrawState {
    IDirect3DBaseTexture9* original=nullptr;
    unsigned firstVertex=0;
    bool textShader=false;
    static constexpr unsigned ShaderRegisters=79;
    float constants[ShaderRegisters*4]{};
    bool surfaceBlend=false;
    bool plainSurface=false;
    std::array<DWORD,3> colorStage{};
    DWORD textureFactor=0;
    bool adjusted=false;
    std::array<unsigned char,6*32> adjustedVertices{};
    std::array<DWORD,5> blend{};
    std::array<DWORD,3> alphaStage{};
    static constexpr std::array BlendStates{D3DRS_ALPHABLENDENABLE,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_BLENDOP,D3DRS_SEPARATEALPHABLENDENABLE};
    static constexpr std::array AlphaStates{D3DTSS_ALPHAOP,D3DTSS_ALPHAARG1,D3DTSS_ALPHAARG2};
    static constexpr std::array ColorStates{D3DTSS_COLOROP,D3DTSS_COLORARG1,D3DTSS_COLORARG2};
};
void applyNativeGameSkin(IDirect3DDevice9*,GameSkinDrawState&,const void*,unsigned,unsigned) noexcept;
class GameSkinDraw {
    IDirect3DDevice9* device_;
    GameSkinDrawState state_;
public:
    GameSkinDraw(const GameSkinDraw&)=delete;
    GameSkinDraw& operator=(const GameSkinDraw&)=delete;
    GameSkinDraw(IDirect3DDevice9* device,bool enabled,const void* vertices=nullptr,unsigned count=0,unsigned stride=0,unsigned firstVertex=0):device_(device){
        state_.firstVertex=firstVertex;
        if(enabled)applyNativeGameSkin(device,state_,vertices,count,stride);
    }
    const void* vertices(const void* original) const noexcept{return state_.adjusted?state_.adjustedVertices.data():original;}
    ~GameSkinDraw(){
        if(state_.plainSurface) {
            for(unsigned i=0;i<state_.ColorStates.size();++i)device_->SetTextureStageState(0,state_.ColorStates[i],state_.colorStage[i]);
            device_->SetRenderState(D3DRS_TEXTUREFACTOR,state_.textureFactor);
        }
        if(state_.textShader){device_->SetPixelShader(nullptr);device_->SetPixelShaderConstantF(0,state_.constants,state_.ShaderRegisters);}
        if(state_.surfaceBlend) {
            for(unsigned i=0;i<state_.BlendStates.size();++i)device_->SetRenderState(state_.BlendStates[i],state_.blend[i]);
            for(unsigned i=0;i<state_.AlphaStates.size();++i)device_->SetTextureStageState(0,state_.AlphaStates[i],state_.alphaStage[i]);
        }
        if(state_.original){device_->SetTexture(0,state_.original);state_.original->Release();}
    }
};
}
