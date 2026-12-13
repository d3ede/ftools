#include "game_skin_renderer.hpp"
#include "game_skin_layout.hpp"
#include "game_skin_host.hpp"
#include "settings.hpp"
#include <cassert>
#include <iostream>
#include <map>

using namespace ftools;
namespace {GameSkinRenderer* active=nullptr;bool testAction=false;std::array<float,2> testActionPoint{};
IDirect3DBaseTexture9* testPanelTexture=nullptr;std::array<float,4> testPanelBox{};}
namespace ftools {
NativeSkinSurface testSurface{};bool testNativeSurface=false,testHotkeyText=false,testPenyaText=false;
IDirect3DBaseTexture9* testActionButton=nullptr;
IDirect3DBaseTexture9* testMessageTexture=nullptr,*testEditTexture=nullptr;
std::array<float,4> testMessageBox{},testEditBox{};bool testEditActive=false;
bool nativeGameMessageBounds(IDirect3DBaseTexture9* value,std::array<float,4>& box) noexcept {if(value!=testMessageTexture)return false;box=testMessageBox;return true;}
bool testMessageScope=false;
NativeSkinTextPanel testTextPanel{};bool testTextPanelActive=false;
bool nativeGameTextPanel(IDirect3DDevice9*,NativeSkinTextPanel& panel) noexcept {if(!testTextPanelActive)return false;panel=testTextPanel;return true;}
bool nativeGameMessageText(IDirect3DDevice9*,std::array<float,4>& box) noexcept {if(!testMessageScope)return false;box=testMessageBox;return true;}
bool nativeGameFocusedEdit(IDirect3DBaseTexture9* value,std::array<float,4>& box) noexcept {if(!testEditActive || (value && value!=testEditTexture))return false;box=testEditBox;return true;}
bool nativeGameHotkeyText(IDirect3DDevice9*) noexcept{return testHotkeyText;}
bool nativeGamePenyaText(IDirect3DDevice9*) noexcept{return testPenyaText;}
bool nativeGameActionButton(IDirect3DBaseTexture9* value) noexcept{return value==testActionButton;}
bool nativeGameSurface(IDirect3DDevice9*,NativeSkinSurface& value) noexcept {value=testSurface;return testNativeSurface;}
NativeItemGrids testPanelGrids{};
bool nativeGamePanelBounds(IDirect3DBaseTexture9* texture,std::array<float,4>& box,NativeItemGrids* grids) noexcept {
    if(texture!=testPanelTexture)return false;
    box=testPanelBox;if(grids)*grids=testPanelGrids;return true;
}
bool nativeGameActionOrigin(std::array<float,2>& point) noexcept{point=testActionPoint;return testAction;}
bool gameSkinWanted() noexcept{return active && active->wanted();}
void applyNativeGameSkin(IDirect3DDevice9* device,GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) noexcept{if(active)active->begin(device,state,vertices,count,stride);}
}
void writeTga(const std::filesystem::path& path,const SkinImage& image) {
    std::array<unsigned char,18> header{};header[2]=2;header[12]=image.width&255;header[13]=image.width>>8;
    header[14]=image.height&255;header[15]=image.height>>8;header[16]=32;header[17]=0x28;
    std::ofstream out(path,std::ios::binary);out.write(reinterpret_cast<const char*>(header.data()),header.size());
    out.write(reinterpret_cast<const char*>(image.pixels.data()),image.pixels.size()*4);assert(out);
}
IDirect3DTexture9* upload(IDirect3DDevice9* device,const SkinImage& image,unsigned width=0,unsigned height=0,D3DFORMAT format=D3DFMT_A8R8G8B8,bool extended=false) {
    if(!width)width=image.width;if(!height)height=image.height;
    IDirect3DTexture9* texture=nullptr;
    assert(SUCCEEDED(device->CreateTexture(width,height,1,extended ? D3DUSAGE_DYNAMIC:0,format,extended ? D3DPOOL_DEFAULT:D3DPOOL_MANAGED,&texture,nullptr)));
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(texture->LockRect(0,&lock,nullptr,extended ? D3DLOCK_DISCARD:0)));
    for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
        const auto pixel=x<image.width && y<image.height ? image.pixels[y*image.width+x]:0;
        auto* p=static_cast<unsigned char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch;
        if(format==D3DFMT_A8R8G8B8)std::memcpy(p+x*4,&pixel,4);
        else {const std::uint16_t value=((pixel>>16)&0xf000)|((pixel>>12)&0xf00)|((pixel>>8)&0xf0)|((pixel>>4)&15);std::memcpy(p+x*2,&value,2);}
    }
    texture->UnlockRect(0);return texture;
}
std::uint32_t firstPixel(IDirect3DBaseTexture9* base) {
    auto* texture=static_cast<IDirect3DTexture9*>(base);D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
    const auto pixel=*static_cast<std::uint32_t*>(lock.pBits);texture->UnlockRect(0);return pixel;
}
std::uint32_t pixelAt(IDirect3DBaseTexture9* base,unsigned x,unsigned y) {
    auto* texture=static_cast<IDirect3DTexture9*>(base);D3DSURFACE_DESC info{};assert(SUCCEEDED(texture->GetLevelDesc(0,&info)) && x<info.Width && y<info.Height);
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
    std::uint32_t pixel=0;std::memcpy(&pixel,static_cast<const char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch+x*4,4);texture->UnlockRect(0);return pixel;
}
IDirect3DBaseTexture9* binding(IDirect3DDevice9* device){IDirect3DBaseTexture9* texture=nullptr;assert(SUCCEEDED(device->GetTexture(0,&texture)));return texture;}
SkinImage snapshot(IDirect3DBaseTexture9* base) {
    auto* texture=static_cast<IDirect3DTexture9*>(base);D3DSURFACE_DESC info{};texture->GetLevelDesc(0,&info);
    assert(info.Format==D3DFMT_A8R8G8B8);D3DLOCKED_RECT lock{};assert(SUCCEEDED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
    SkinImage image{info.Width,info.Height,std::vector<std::uint32_t>(info.Width*info.Height)};
    for(unsigned y=0;y<info.Height;++y)std::memcpy(image.pixels.data()+y*info.Width,static_cast<const char*>(lock.pBits)+y*lock.Pitch,info.Width*4);
    texture->UnlockRect(0);return image;
}
void checkMintParity(IDirect3DDevice9* device,GameSkinRenderer& renderer,IDirect3DTexture9* original) {
    const auto render=[&](GameSkin theme) {
        renderer.select(theme);device->SetTexture(0,original);GameSkinDraw draw(device,true);
        auto* themed=binding(device);assert(themed!=original);auto image=snapshot(themed);themed->Release();return image;
    };
    const auto gold=render(GameSkin::Gold),mint=render(GameSkin::Mint),again=render(GameSkin::Gold);
    assert(gold.width==mint.width && gold.height==mint.height && gold.pixels==again.pixels);
    for(unsigned i=0;i<gold.pixels.size();++i) {
        assert((gold.pixels[i]>>24)==(mint.pixels[i]>>24));
        assert(mint.pixels[i]==skinMintPixel(gold.pixels[i]));
    }
}
void checkMessageGlyphs(IDirect3DDevice9* device,bool mint=false) {
    IDirect3DStateBlock9* saved=nullptr;assert(SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL,&saved)));saved->Capture();
    SkinImage font{32,32,std::vector<std::uint32_t>(1024)};
    for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)font.pixels[y*32+x]=0xffffffff;
    auto* texture=upload(device,font);device->SetTexture(0,texture);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);device->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    assert(SUCCEEDED(device->BeginScene()));
    constexpr std::array colors{0xffff0000u,0xff0000ffu,0xffffce72u,0xff78d8ffu,0xffffffffu,0xffbbbbbbU};
    for(unsigned i=0;i<colors.size();++i) {
        struct Vertex {float x,y,z,w;DWORD color;float u,v;};const float x=60.f+20*i;
        const Vertex quad[]={{x,75,0,1,colors[i],0,0},{x+8,75,0,1,colors[i],.25f,0},
            {x,83,0,1,colors[i],0,.25f},{x+8,83,0,1,colors[i],.25f,.25f}};
        GameSkinDraw draw(device,true,quad,4,sizeof(Vertex));
        assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))));
    }
    assert(SUCCEEDED(device->EndScene()));
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);D3DSURFACE_DESC info{};target->GetDesc(&info);
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));D3DLOCKED_RECT lock{};copy->LockRect(&lock,nullptr,D3DLOCK_READONLY);
    constexpr std::array expected{0xffce72u,0x78d8ffu,0xffce72u,0x78d8ffu,0xffffffu,0x78d8ffu};
    for(unsigned i=0;i<expected.size();++i){DWORD pixel=0;std::memcpy(&pixel,static_cast<const char*>(lock.pBits)+79*lock.Pitch+(64+20*i)*4,4);
        const auto ink=mint ? skinMintPixel(0xff000000|expected[i]):expected[i];
        for(unsigned shift:{0u,8u,16u})assert(std::abs(int(pixel>>shift&255)-int(ink>>shift&255))<=(mint?1:0));}
    copy->UnlockRect();copy->Release();target->Release();saved->Apply();saved->Release();texture->Release();
}
void checkForegroundPanel(IDirect3DDevice9* device,const std::filesystem::path& game,const std::filesystem::path& packs,bool buffered=false) {
    GameSkinRenderer renderer;active=&renderer;renderer.root(game,packs);renderer.select(GameSkin::Gold);
    for(auto theme:{GameSkin::Gold,GameSkin::Mint}) {
        renderer.select(theme);testEditActive=true;testEditBox={20,20,180,60};
        NativeSkinSurface caret{{30,28,32,44},0xff000000},selection{{30,28,90,44},0xff000000};
        assert(renderer.surfaceInk(caret) && renderer.surfaceInk(selection));
        assert(caret.color==(theme==GameSkin::Mint?skinMintPixel(0xfff6cc4d):0xfff6cc4d));
        assert(selection.color==(theme==GameSkin::Mint?skinMintPixel(0xff765c25):0xff765c25));
        NativeSkinSurface line{{20,20,20,34},0xff000000},firstLetter{{19,19,25,33},0xff000000};
        assert(renderer.surfaceInk(line) && line.color==caret.color);
        assert(renderer.surfaceInk(firstLetter) && firstLetter.color==selection.color);
        device->SetTexture(0,nullptr);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
        for(unsigned n:{2u,4u}) {
            GameSkinDraw draw(device,true,nullptr,n);
            IDirect3DPixelShader9* shader=nullptr;device->GetPixelShader(&shader);assert(shader);shader->Release();
            float constants[16]{};device->GetPixelShaderConstantF(0,constants,4);
            assert(std::equal(testEditBox.begin(),testEditBox.end(),constants));
            assert(constants[11]==(n==2?1.f:0.f));
        }
        testEditActive=false;
        NativeSkinSurface edge{{10,10,200,90},0xffcceeff,true};assert(renderer.surfaceInk(edge));
        assert(edge.color==(theme==GameSkin::Mint?skinMintPixel(0xfff6cc4d):0xfff6cc4d));
        NativeSkinSurface panel{{10,10,200,90},0xeeeeeeee};assert(renderer.surfaceInk(panel));
        assert(renderer.textInk(device,30,30,0xff000000)!=(0xff000000u));
        assert(renderer.textInk(device,210,30,0xff000000)==0xff000000u);
        NativeSkinSurface child{{100,15,230,54},0xeeeeeeee};
        assert(renderer.surfaceInk(child));
        NativeSkinSurface border{{100,15,230,15},0xcc78add3};
        assert(renderer.surfaceInk(border) && border.color==edge.color);
        assert(renderer.textInk(device,150,80,0xff000000)!=0xff000000);
        assert(renderer.textInk(device,225,40,0xff000000)!=0xff000000);
        assert(renderer.textInk(device,225,80,0xff000000)==0xff000000);
        testMessageScope=true;testMessageBox={10,10,200,90};
        assert(renderer.textInk(device,30,30,0xffff0000)==(theme==GameSkin::Mint?skinMintPixel(0xffffce72):0xffffce72));
        assert(renderer.textInk(device,30,30,0xff0000ff)==0xff78d8ff);
        checkMessageGlyphs(device,theme==GameSkin::Mint);testMessageScope=false;
    }
    renderer.select(GameSkin::Gold);
    struct Vertex {float x,y,z,rhw;DWORD color;};
    const Vertex panel[]={{80,40,0,1,0xeeeeeeee},{300,40,0,1,0xeeeeeeee},
        {80,120,0,1,0xeeeeeeee},{300,120,0,1,0xeeeeeeee}};
    device->SetTexture(0,nullptr);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);device->SetRenderState(D3DRS_TEXTUREFACTOR,0xff123456);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff809060,1,0)));assert(SUCCEEDED(device->BeginScene()));
    IDirect3DVertexBuffer9* stream=nullptr;
    if(buffered) {
        assert(SUCCEEDED(device->CreateVertexBuffer(sizeof(panel),D3DUSAGE_WRITEONLY|D3DUSAGE_DYNAMIC,D3DFVF_XYZRHW|D3DFVF_DIFFUSE,D3DPOOL_DEFAULT,&stream,nullptr)));
        void* data=nullptr;stream->Lock(0,sizeof(panel),&data,D3DLOCK_DISCARD);std::memcpy(data,panel,sizeof(panel));stream->Unlock();
        device->SetStreamSource(0,stream,0,sizeof(Vertex));testSurface={{80,40,300,120},0xeeeeeeee};testNativeSurface=true;
    }
    {
        GameSkinDraw draw(device,true,buffered?nullptr:panel,4,buffered?0:sizeof(Vertex));DWORD color=0;
        device->GetRenderState(D3DRS_TEXTUREFACTOR,&color);
        const auto fill=GameSkinRenderer::readImage(packs/"gold/wndtooltiptile04.tga").pixels[0];
        assert(color==(std::max<unsigned>(fill>>24,238u)<<24));
        assert(SUCCEEDED(buffered?device->DrawPrimitive(D3DPT_TRIANGLESTRIP,0,2):device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,panel,sizeof(Vertex))));
    }
    if(stream){device->SetStreamSource(0,nullptr,0,0);stream->Release();}testNativeSurface=false;
    DWORD restored=0;device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert(restored==0xff123456);
    device->GetRenderState(D3DRS_ALPHABLENDENABLE,&restored);assert(restored==FALSE);
    device->GetTextureStageState(0,D3DTSS_COLORARG1,&restored);assert(restored==D3DTA_DIFFUSE);
    device->GetTextureStageState(0,D3DTSS_ALPHAARG1,&restored);assert(restored==D3DTA_DIFFUSE);
    // The client outline is a LINE LIST of eight buffered vertices, not a
    // five-vertex UP strip. Its scoped bounds still identify the same panel.
    testNativeSurface=true;testSurface={{80,40,300,120},0xdfcceeff};
    {GameSkinDraw draw(device,true,nullptr,0);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);
     assert((restored&0xffffffu)==0xf6cc4d);}
    testSurface={{12,16,92,44},0xdfcceeff,true};
    {GameSkinDraw draw(device,true);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert((restored&0xffffffu)==0xf6cc4d);}
    testNativeSurface=false;
    testEditActive=true;testEditBox={320,40,600,120};
    for(unsigned width:{1u,2u,7u,40u}) {
        testNativeSurface=true;testSurface={{330,60,float(330+width),74},0xff000000};
        {GameSkinDraw draw(device,true);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);
         assert((restored&0xffffffu)==(width<=2?0xf6cc4d:0x765c25));}
        testEditActive=false;
        {GameSkinDraw draw(device,true);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert(restored==0xff123456);}
        testEditActive=true;
    }
    // Exercise the fallback for buffered draws outside the native fill
    // callback. The glyph selection and line must stay in the edit box.
    testNativeSurface=false;
    testEditBox={20,140,170,190};
    const Vertex selectionQuad[]={{10,150,0,1,0xff000000},{70,150,0,1,0xff000000},
        {10,170,0,1,0xff000000},{70,170,0,1,0xff000000}};
    {GameSkinDraw draw(device,true,nullptr,4);
     assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,selectionQuad,sizeof(Vertex))));}
    const Vertex caretLine[]={{40,151,0,1,0xff000000},{40,169,0,1,0xff000000}};
    {GameSkinDraw draw(device,true,nullptr,2);
     assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_LINELIST,1,caretLine,sizeof(Vertex))));}
    testEditActive=false;
    const Vertex outline[]={{80,40,0,1,0xdfcceeff},{300,40,0,1,0xdfcceeff},
        {300,40,0,1,0xdfcceeff},{300,120,0,1,0xdfcceeff},
        {300,120,0,1,0xdfcceeff},{80,120,0,1,0xdfcceeff},
        {80,120,0,1,0xdfcceeff},{80,40,0,1,0xdfcceeff}};
    {GameSkinDraw draw(device,true,outline,8,sizeof(Vertex));device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);
     assert((restored&0xffffffu)==0xf6cc4d);}
    // Reproduce the rich-text placeholder and two bold native passes. A
    // different blue caption and a nearby line must remain undisturbed.
    constexpr char bonus[]="\xc1\xee\xed\xf3\xf1 \xe2\xee\xe7\xe2\xfb\xf8\xe5\xed\xe8\xff";
    const D3DRECT placeholder{88,43,192,59},firstPass{145,45,240,57};
    assert(SUCCEEDED(device->Clear(1,&placeholder,D3DCLEAR_TARGET,0xffffffff,1,0)));
    renderer.textInk(device,145,44,0xff0000e1,bonus);
    assert(SUCCEEDED(device->Clear(1,&firstPass,D3DCLEAR_TARGET,0xffffc95e,1,0)));
    renderer.textInk(device,146,44,0xff0000e1,bonus);
    renderer.textInk(device,145,44,0xff0000e1,"Other blue caption");
    NativeSkinSurface outside{{5,60,45,72},0xff29cdfb};
    assert(!renderer.surfaceInk(outside));
    for(float width:{3.f,96.f}) {
        NativeSkinSurface progress{{90,60,90+width,72},0xff29cdfb};
        assert(renderer.surfaceInk(progress) && progress.color==0xfff6cc4d);
    }
    // Both sides of the old inventory/chat boundary must use the foreground
    // tooltip's contrast. Exercise colored glyph pixels, not just constants.
    for(unsigned row=0;row<3;++row) {
        SkinImage font{256,128,std::vector<std::uint32_t>(256*128)};
        for(unsigned y=0;y<8;++y)for(unsigned x=0;x<8;++x)font.pixels[y*256+x]=row==2?0xffaa00ff:row?0xff2266dd:0xff000000;
        // Mixed blue/white/black glyphs share the same cached font sheet.
        if(row<2){font.pixels[255]=0xffffffff; font.pixels[254]=0xff5555cc;}
        auto* glyph=upload(device,font);device->SetTexture(0,glyph);
        device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
        device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
        device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
        device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
        struct Text {float x,y,z,rhw;DWORD color;float u,v;};const float y=60.f+row*20;
        const Text quad[]={{60,y,0,1,0xffffffff,0,0},{310,y,0,1,0xffffffff,8.f/256,0},
            {60,y+8,0,1,0xffffffff,0,8.f/128},{310,y+8,0,1,0xffffffff,8.f/256,8.f/128}};
        {GameSkinDraw draw(device,true,quad,4,sizeof(Text));IDirect3DPixelShader9* shader=nullptr;
         device->GetPixelShader(&shader);assert(shader);shader->Release();
         assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Text))));}
        device->SetTexture(0,nullptr);glyph->Release();
    }
    assert(SUCCEEDED(device->EndScene()));
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);D3DSURFACE_DESC info{};target->GetDesc(&info);
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));D3DLOCKED_RECT lock{};copy->LockRect(&lock,nullptr,D3DLOCK_READONLY);
    const auto pixel=[&](unsigned x,unsigned y){DWORD p;std::memcpy(&p,static_cast<const char*>(lock.pBits)+y*lock.Pitch+x*4,4);return p&0xffffffu;};
    assert(pixel(100,43)==0xffffff && pixel(100,50)==0 && pixel(100,58)==0xffffff);
    assert(pixel(150,50)==0xffc95e && pixel(100,64)==0x2b1b06 && pixel(220,64)==0xffffff);
    for(unsigned x:{100u,220u}){assert(pixel(x,84)==0xffc95e);assert(pixel(x,104)==0x8ddd78);}
    assert(pixel(12,160)==0 && pixel(30,160)==0x765c25);
    assert(pixel(40,160)==0xf6cc4d || pixel(39,160)==0xf6cc4d);
    assert(pixel(70,64)==0 && pixel(305,64)==0);assert(pixel(70,84)==0x2266dd);assert(pixel(70,104)==0xaa00ff);
    copy->UnlockRect();copy->Release();target->Release();
    device->SetTexture(0,nullptr);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    testNativeSurface=true;testSurface={{80,40,300,120},0xc8000000};
    {GameSkinDraw draw(device,true,nullptr,0);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert((restored>>24)>=232);}
    assert(renderer.textInk(device,100,60,0xff000000)==0xfff4f0e2);
    assert(renderer.textInk(device,100,60,0xff444444)==0xffd9d6cd);
    assert(renderer.textInk(device,100,60,0xff2266dd)==0xffffc95e);
    assert(renderer.textInk(device,100,60,0xff22bb44)==0xff22bb44);
    assert(renderer.textInk(device,100,60,0x80aa00ff)==0x808ddd78);
    assert(renderer.textInk(device,100,60,0xffff0000)==0xffff0000);
    assert(renderer.textInk(device,70,60,0xffaa00ff)==0xffaa00ff);
    for(auto hover:{0xffffffffu,0xff888888u,0xc8000000u}) {
        testSurface={{82,65,298,85},hover};
        {GameSkinDraw draw(device,true,nullptr,0);}
        assert(renderer.textInk(device,100,100,0xff000000)==0xfff4f0e2);
        assert(renderer.textInk(device,100,45,0xff444444)==0xffd9d6cd);
    }
    testSurface={{82,65,298,85},0x9bc8c8c8};
    {GameSkinDraw draw(device,true,nullptr,0);device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert((restored&0xffffffu)==0x59451d);}
    testNativeSurface=false;
    // A textured or 3D rectangle is not a native plain tooltip.
    device->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE);
    {GameSkinDraw draw(device,true,panel,4,sizeof(Vertex));device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert(restored==0xff123456);}
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE);
    auto* foreign=upload(device,SkinImage{8,8,std::vector<std::uint32_t>(64,0xffff3333)});device->SetTexture(0,foreign);
    {GameSkinDraw draw(device,true,panel,4,sizeof(Vertex));device->GetRenderState(D3DRS_TEXTUREFACTOR,&restored);assert(restored==0xff123456);}
    device->SetTexture(0,nullptr);foreign->Release();active=nullptr;
}
void checkHotkeyText(IDirect3DDevice9* device,const std::filesystem::path& root,bool penya=false) {
    IDirect3DSurface9 *previous=nullptr,*canvas=nullptr;D3DVIEWPORT9 viewport{};
    device->GetRenderTarget(0,&previous);device->GetViewport(&viewport);
    assert(SUCCEEDED(device->CreateRenderTarget(64,64,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&canvas,nullptr)));
    device->SetRenderTarget(0,canvas);const D3DVIEWPORT9 small{0,0,64,64,0,1};device->SetViewport(&small);
    device->SetRenderState(D3DRS_ALPHATESTENABLE,FALSE);
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);
    const SkinImage font{2,2,{0xffffffff,0xff6666cc,0x80ffffff,0}};auto* texture=upload(device,font);
    struct Vertex{float x,y,z,w;DWORD color;float u,v;};
    const Vertex quad[]={{19.5f,19.5f,0,1,0xffffffff,0,0},{21.5f,19.5f,0,1,0xffffffff,1,0},
        {19.5f,21.5f,0,1,0xffffffff,0,1},{21.5f,21.5f,0,1,0xffffffff,1,1}};
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    std::array<float,GameSkinDrawState::ShaderRegisters*4> constants{};constants.fill(.217f);
    for(auto skin:{GameSkin::Gold,GameSkin::Original,GameSkin::Homesickness})for(bool scoped:{true,false}) {
        renderer.select(skin);testHotkeyText=scoped && !penya;testPenyaText=scoped && penya;device->SetPixelShaderConstantF(0,constants.data(),GameSkinDrawState::ShaderRegisters);
        assert(SUCCEEDED(device->BeginScene()));
        {GameSkinDraw draw(device,true,quad,4,sizeof(Vertex));IDirect3DPixelShader9* shader=nullptr;device->GetPixelShader(&shader);
         assert(bool(shader)==(scoped && (skin==GameSkin::Gold || (!penya && skin==GameSkin::Original))));if(shader)shader->Release();
         assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))));}
        device->EndScene();
        std::array<float,GameSkinDrawState::ShaderRegisters*4> restored{};device->GetPixelShaderConstantF(0,restored.data(),GameSkinDrawState::ShaderRegisters);assert(restored==constants);
        IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);D3DSURFACE_DESC info{};target->GetDesc(&info);
        device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr);assert(copy && SUCCEEDED(device->GetRenderTargetData(target,copy)));
        D3DLOCKED_RECT lock{};copy->LockRect(&lock,nullptr,D3DLOCK_READONLY);
        const auto pixel=[&](unsigned x,unsigned y){DWORD p;std::memcpy(&p,static_cast<const char*>(lock.pBits)+y*lock.Pitch+x*4,4);return p;};
        const bool gold=skin==GameSkin::Gold && scoped,original=skin==GameSkin::Original && scoped && !penya;
        assert((pixel(20,20)&0xffffff)==(gold?0xffc95eu:original?0xa45d3cu:0xffffffu));
        const auto edge=pixel(21,20)&0xffffff;assert((gold || original) ? (penya ? edge==0xcca14b:((edge>>16)>(edge&255))):edge==0x6666cc);
        assert((pixel(20,21)>>24)==128 && (pixel(21,21)>>24)==0);
        copy->UnlockRect();copy->Release();target->Release();
    }
    testHotkeyText=testPenyaText=false;device->SetTexture(0,nullptr);texture->Release();active=nullptr;
    device->SetRenderTarget(0,previous);device->SetViewport(&viewport);canvas->Release();previous->Release();
}
void checkGoldText(IDirect3DDevice9* device,const std::filesystem::path& root,GameSkin skin=GameSkin::Gold,bool alphaOnly=false,bool streamMenu=false) {
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);renderer.select(skin);
    struct Vertex {float x,y,z,w;DWORD color;float u,v;};
    const Vertex panel[]={{50,50,0,1,0xffffffff,0,0},{150,50,0,1,0xffffffff,1,0},{150,150,0,1,0xffffffff,1,1}};
    const auto image=GameSkinRenderer::readImage(root/"Theme/Default"/(streamMenu ? "WndTaskMenu.tga":"WndTile00.tga"));
    auto* texture=upload(device,image);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
    if(streamMenu) {
        IDirect3DVertexBuffer9* stream=nullptr;void* dest=nullptr;
        assert(SUCCEEDED(device->CreateVertexBuffer(sizeof(panel),0,D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1,D3DPOOL_MANAGED,&stream,nullptr)));
        assert(SUCCEEDED(stream->Lock(0,sizeof(panel),&dest,0)));std::memcpy(dest,panel,sizeof(panel));stream->Unlock();
        assert(SUCCEEDED(device->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE)));
        assert(SUCCEEDED(device->SetStreamSource(0,stream,0,sizeof(Vertex))));
        {GameSkinDraw draw(device,true,nullptr,3);}
        device->SetStreamSource(0,nullptr,0,0);stream->Release();
    } else {GameSkinDraw draw(device,true,panel,3,sizeof(Vertex));}
    assert(renderer.textInk(device,70,100,0xff555555)==(skin==GameSkin::Mint?skinMintPixel(0xffd9d6cd):0xffd9d6cd));
    assert(renderer.textInk(device,30,100,0xff555555)==0xff555555);
    assert(renderer.textInk(device,70,100,0xffff9900)==(skin==GameSkin::Mint?skinMintPixel(0xffff9900):0xffff9900));
    device->SetTexture(0,nullptr);texture->Release();
    SkinImage font{32,32,std::vector<std::uint32_t>(32*32)};
    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)if(!(x&1))font.pixels[y*32+x]=0xffffffff;
    IDirect3DTexture9* glyphs=nullptr;
    if(alphaOnly) {
        assert(SUCCEEDED(device->CreateTexture(32,32,1,0,D3DFMT_A8,D3DPOOL_MANAGED,&glyphs,nullptr)));
        D3DLOCKED_RECT lock{};assert(SUCCEEDED(glyphs->LockRect(0,&lock,nullptr,0)));
        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)
            static_cast<unsigned char*>(lock.pBits)[y*lock.Pitch+x]=font.pixels[y*32+x]>>24;
        glyphs->UnlockRect(0);
    } else glyphs=upload(device,font);
    device->SetTexture(0,glyphs);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_LIGHTING,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);device->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);device->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    if(streamMenu)device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    std::array<float,GameSkinDrawState::ShaderRegisters*4> constants{};
    constants.fill(.173f);device->SetPixelShaderConstantF(0,constants.data(),GameSkinDrawState::ShaderRegisters);
    assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff304050,1,0)));assert(SUCCEEDED(device->BeginScene()));
    const Vertex quad[]={{20,20,0,1,0xff000000,0,0},{200,20,0,1,0xff000000,1,0},{200,200,0,1,0xff000000,1,1},
        {20,20,0,1,0xff000000,0,0},{200,200,0,1,0xff000000,1,1},{20,200,0,1,0xff000000,0,1}};
    {
        GameSkinDraw draw(device,true,quad,6,sizeof(Vertex));IDirect3DPixelShader9* shader=nullptr;
        assert(SUCCEEDED(device->GetPixelShader(&shader)) && shader);shader->Release();
        assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,quad,sizeof(Vertex))));
    }
    assert(SUCCEEDED(device->EndScene()));
    device->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    D3DMATRIX before{},ortho{};device->GetTransform(D3DTS_PROJECTION,&before);
    ortho._11=2.f/320;ortho._22=-2.f/240;ortho._33=ortho._44=1;
    device->SetTransform(D3DTS_PROJECTION,&ortho);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,TRUE);
    {GameSkinDraw overlay(device,true);IDirect3DPixelShader9* current=nullptr;
     assert(SUCCEEDED(device->GetPixelShader(&current)) && !current);}
    device->SetTransform(D3DTS_PROJECTION,&before);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    IDirect3DPixelShader9* shader=nullptr;device->GetPixelShader(&shader);assert(!shader);
    std::array<float,GameSkinDrawState::ShaderRegisters*4> restored{};
    device->GetPixelShaderConstantF(0,restored.data(),GameSkinDrawState::ShaderRegisters);assert(restored==constants);
    auto* bound=binding(device);assert(bound==glyphs);bound->Release();
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;assert(SUCCEEDED(device->GetRenderTarget(0,&target)));D3DSURFACE_DESC desc{};target->GetDesc(&desc);
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    unsigned inside=0,outside=0;
    for(unsigned x=30;x<190;++x){std::uint32_t value=0;std::memcpy(&value,static_cast<const char*>(lock.pBits)+100*lock.Pitch+x*4,4);if(x>60 && x<140)inside+=((value>>16)&255)==255;else if(x<45 || x>165)outside+=((value>>16)&255)==255;}
    assert(inside>10 && outside==0);copy->UnlockRect();copy->Release();target->Release();
    device->SetTexture(0,nullptr);glyphs->Release();active=nullptr;
}
void checkCaptionCoverage(IDirect3DDevice9* device,const std::filesystem::path& base) {
    const auto root=base/"caption-coverage";std::filesystem::create_directories(root/"Theme/Default");std::filesystem::create_directories(root/"FTools-skins/gold");
    const SkinImage paper{15,7,std::vector<std::uint32_t>(105,0xff468fbc)};
    writeTga(root/"Theme/Default/WndTile00.tga",paper);
    const SkinImage dark{15,7,std::vector<std::uint32_t>(105,0xff000000)};
    writeTga(root/"FTools-skins/gold/wndtile00.tga",dark);writeTga(root/"FTools-skins/gold/wndtile07.tga",dark);
    writeTga(root/"FTools-skins/gold/buttnormal00.tga",SkinImage{296,24,std::vector<std::uint32_t>(296*24,0xffd0b080)});
    SkinImage button{288,20,std::vector<std::uint32_t>(288*20,0xff468fbc)};
    for(unsigned state=0;state<4;++state) {
        if(state==3)for(unsigned y=0;y<20;++y)for(unsigned x=0;x<72;++x)button.pixels[y*288+state*72+x]=0xff909090;
        const unsigned dx=state==2?1:0,dy=state==2?1:0;
        button.pixels[(7+dy)*288+state*72+10+dx]=0xffffffff;
        button.pixels[(8+dy)*288+state*72+11+dx]=0xff808080; // white coverage on a black shadow
        button.pixels[(8+dy)*288+state*72+12+dx]=0xff000000;
    }
    writeTga(root/"Theme/Default/ButtFixture.tga",button);
    GameSkinRenderer renderer;renderer.root(root);renderer.select(GameSkin::Gold);active=&renderer;
    struct Vertex{float x,y,z,rhw,u,v;};
    const Vertex panel[]={{0,0,0,1,0,0},{200,0,0,1,1,0},{200,200,0,1,1,1}};
    auto* backdrop=upload(device,paper);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);device->SetTexture(0,backdrop);
    {GameSkinDraw draw(device,true,panel,3,sizeof(Vertex));}
    auto* texture=upload(device,button);device->SetTexture(0,texture);
    const Vertex control[]={{10,40,0,1,0,0},{82,40,0,1,.25f,0},{82,60,0,1,.25f,1}};
    {GameSkinDraw draw(device,true,control,3,sizeof(Vertex));auto* themed=binding(device);assert(themed!=texture);
     for(unsigned state=0;state<3;++state){const unsigned dx=state==2?1:0,dy=state==2?1:0;
         assert(pixelAt(themed,state*72+10+dx,7+dy)==0xff211c14);
         assert(pixelAt(themed,state*72+12+dx,8+dy)==0xffd0b080);
         const auto middle=pixelAt(themed,state*72+11+dx,8+dy);assert((middle>>16&255)>33 && (middle>>16&255)<208);}
     themed->Release();}
    assert(renderer.textInk(device,30,50,0xff000000)==0xff000000); // native captions stay dark on light buttons
    assert(renderer.textInk(device,100,50,0xff000000)==0xfff4f0e2);
    device->SetTexture(0,nullptr);texture->Release();backdrop->Release();active=nullptr;
}
void checkDevice(IDirect3DDevice9* device,D3DPRESENT_PARAMETERS& pp,const std::filesystem::path& root,bool extended) {
    const SkinImage image{15,7,std::vector<std::uint32_t>(15*7,0xff75b9e8)};
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);
    auto* texture=upload(device,image,16,8,D3DFMT_A8R8G8B8,extended);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
    assert(!renderer.apply(device)); // Homesickness is an unmodified fast path.
    for(auto skin:{GameSkin::Original,GameSkin::Gold,GameSkin::Mint,GameSkin::Homesickness,GameSkin::Mint}) {
        renderer.select(skin);
        const auto expected=skin==GameSkin::Gold || skin==GameSkin::Mint ? 0xb3000000u:skin==GameSkin::Original ? 0xffc28c70u:image.pixels[0];
        {
            GameSkinDraw draw(device,true);auto* current=binding(device);
            assert((current==texture)==(skin==GameSkin::Homesickness));
            assert(firstPixel(current)==expected);current->Release();
        }
        auto* restored=binding(device);assert(restored==texture);restored->Release();
        assert(firstPixel(texture)==image.pixels[0]);
    }
    assert(renderer.matched()==1);
    // Address reuse cannot reuse a pointer cache: identity lives on the resource.
    auto other=image;other.pixels.back()=0xffef0012;auto* foreign=upload(device,other,16,8,D3DFMT_A8R8G8B8,extended);
    device->SetTexture(0,foreign);assert(!renderer.apply(device));foreign->Release();
    device->SetTexture(0,texture);device->SetFVF(D3DFVF_XYZ|D3DFVF_TEX1);assert(!renderer.apply(device));
    D3DMATRIX projection{};projection._11=2.f/320;projection._22=-2.f/240;projection._33=projection._44=1;
    device->SetTransform(D3DTS_PROJECTION,&projection);
    device->SetRenderState(D3DRS_ZENABLE,D3DZB_FALSE);
    auto* overlay=renderer.apply(device);assert(overlay==texture);device->SetTexture(0,overlay);overlay->Release();
    device->SetFVF(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,TRUE);
    assert(!renderer.apply(device));
    device->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,FALSE);
    projection._34=1;projection._44=0;device->SetTransform(D3DTS_PROJECTION,&projection);
    assert(!renderer.apply(device));
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    auto* reduced=upload(device,image,16,8,D3DFMT_A4R4G4B4,extended);device->SetTexture(0,reduced);
    auto* original=renderer.apply(device);assert(original==reduced);device->SetTexture(0,original);original->Release();reduced->Release();
    renderer.select(GameSkin::Gold);
    const SkinImage extra{19,13,std::vector<std::uint32_t>(19*13,0xffffffff)};
    auto* extension=upload(device,extra,0,0,D3DFMT_A8R8G8B8,extended);device->SetTexture(0,extension);
    {GameSkinDraw draw(device,true);auto* changed=binding(device);assert(changed!=extension);assert(firstPixel(changed)==skinExtensionPixel(0xffffffff,GameSkin::Gold));changed->Release();}
    device->SetTexture(0,nullptr);extension->Release();
    device->SetTexture(0,nullptr);texture->Release();renderer.reset();
    assert(renderer.matched()==0);
    if(!extended)assert(SUCCEEDED(device->Reset(&pp)));
    else assert(SUCCEEDED(static_cast<IDirect3DDevice9Ex*>(device)->ResetEx(&pp,nullptr)));
    renderer.select(GameSkin::Mint);texture=upload(device,image,16,8,D3DFMT_A8R8G8B8,extended);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);device->SetTexture(0,texture);
    original=renderer.apply(device);assert(original==texture);device->SetTexture(0,original);original->Release();
    device->SetTexture(0,nullptr);texture->Release();active=nullptr;
}
void checkStatusColors(IDirect3DDevice9* device) {
    // A modulated white sprite can also be classified as a font atlas.
    // Verify the actual pixels on both sides of the title strip.
    SkinImage mask{32,32,std::vector<std::uint32_t>(32*32)};
    std::fill_n(mask.pixels.begin(),512,0xffffffff);
    auto* texture=upload(device,mask);device->SetTexture(0,texture);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    assert(SUCCEEDED(device->BeginScene()));
    const auto stripe=[&](float y,DWORD color) {
        struct Vertex {float x,y,z,w;DWORD color;float u,v;};
        const Vertex quad[]={{110,y,0,1,color,0,0},{210,y,0,1,color,1,0},
            {110,y+8,0,1,color,0,.25f},{210,y+8,0,1,color,1,.25f}};
        GameSkinDraw draw(device,true,quad,4,sizeof(Vertex));
        assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex))));
    };
    stripe(10,0xffffffff);stripe(32,0xffff0000);stripe(47,0xff0000ff);stripe(62,0xff00ff00);
    assert(SUCCEEDED(device->EndScene()));
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);
    D3DSURFACE_DESC info{};target->GetDesc(&info);
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    const auto rgb=[&](int y){DWORD p;std::memcpy(&p,static_cast<const char*>(lock.pBits)+y*lock.Pitch+140*4,4);return p&0xffffffu;};
    assert(rgb(13)==0xffdc79 && rgb(35)==0xff0000 && rgb(50)==0x0000ff && rgb(65)==0x00ff00);
    copy->UnlockRect();copy->Release();target->Release();
    device->SetTexture(0,nullptr);texture->Release();
}
void checkOriginalLabels(IDirect3DDevice9* device,const std::filesystem::path& root) {
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);
    const auto source=GameSkinRenderer::readImage(root/"Theme/Default/WndStatus2.tga");auto* texture=upload(device,source);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
    for(auto skin:{GameSkin::Gold,GameSkin::Mint}) {
        struct Vertex {float x,y,z,w,u,v;};
        const Vertex status[]={{10,5,0,1,0,0},{230,5,0,1,1,0},{230,117,0,1,1,1}};
        renderer.select(skin);device->SetTexture(0,texture);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
        IDirect3DBaseTexture9* image=nullptr;
        {GameSkinDraw draw(device,true,status,3,sizeof(Vertex));image=binding(device);assert(image!=texture);}
        if(skin==GameSkin::Gold) {
            assert(renderer.textInk(device,20,10,0x80ffffff)==0x80ffdc79);
            assert(renderer.textInk(device,20,10,0xff8888ff)==0xff361a08);
            assert(renderer.textInk(device,20,25,0xffffffff)==0xffffffff);
            assert(renderer.textInk(device,125,50,0x800000ff)==0x800000ff);
            checkStatusColors(device);
            testTextPanel={texture,{10,5,230,117}};testTextPanelActive=true;
            assert(renderer.textInk(device,125,50,0xff0000ff)==0xff0000ff);
            assert(renderer.textInk(device,20,10,0xffffffff)==0xffffdc79);
            testTextPanelActive=false;
        }
        // Keep literal atlas coverage and metrics; only the metal hue changes.
        const auto ink=skin==GameSkin::Mint?skinMintPixel(0xffd9bb67):0xffd9bb67;
        assert(pixelAt(image,76,32)==ink);assert(pixelAt(image,77,32)==(skin==GameSkin::Mint?skinMintPixel(0xcde1c77b):0xcde1c77b));
        assert(pixelAt(image,76,47)==ink);assert(pixelAt(image,76,62)==ink);assert(pixelAt(image,76,78)==ink);
        image->Release();
    }
    assert(pixelAt(texture,76,32)==0xff007fff);device->SetTexture(0,nullptr);texture->Release();active=nullptr;
}
void checkSpriteGeometry(IDirect3DDevice9* device,const std::filesystem::path& root,bool extended=false) {
    const auto source=GameSkinRenderer::readImage(root/"Theme/Default/InvBottom.tga");
    struct Vertex {float x,y,z,w;DWORD color;float u,v;};
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);
    for(unsigned mode=0;mode<3;++mode) {
        const unsigned width=mode ? 32:source.width,height=mode ? 32:source.height;
        auto image=source;
        if(mode==2) {
            image={width,height,std::vector<std::uint32_t>(width*height)};
            for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x)
                image.pixels[y*width+x]=source.pixels[(y*source.height/height)*source.width+x*source.width/width];
        }
        auto* texture=upload(device,image,width,height,D3DFMT_A8R8G8B8,extended);device->SetTexture(0,texture);
        const float u=mode==1 ? float(source.width)/width:1.f,v=mode==1 ? float(source.height)/height:1.f;
        const Vertex quad[]={{19.5f,19.5f,0,1,0xffffffff,0,0},{50.5f,19.5f,0,1,0xffffffff,u,0},{50.5f,42.5f,0,1,0xffffffff,u,v},
            {19.5f,19.5f,0,1,0xffffffff,0,0},{50.5f,42.5f,0,1,0xffffffff,u,v},{19.5f,42.5f,0,1,0xffffffff,0,v}};
        const auto capture=[&](GameSkin skin) {
            renderer.select(skin);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
            device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
            assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff304050,1,0)));assert(SUCCEEDED(device->BeginScene()));
            {GameSkinDraw draw(device,true,quad,6,sizeof(Vertex));assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,quad,sizeof(Vertex))));}
            assert(SUCCEEDED(device->EndScene()));
            IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);D3DSURFACE_DESC desc{};target->GetDesc(&desc);
            assert(SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width,desc.Height,desc.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
            assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
            std::vector<std::uint32_t> result(60*50);
            for(unsigned y=0;y<50;++y)std::memcpy(result.data()+y*60,static_cast<const char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch,60*4);
            copy->UnlockRect();copy->Release();target->Release();return result;
        };
        const auto installed=capture(GameSkin::Homesickness);
        for(auto skin:{GameSkin::Original,GameSkin::Gold,GameSkin::Mint}) {
            assert(capture(skin)==installed);
            auto* bound=binding(device);assert(bound==texture);bound->Release();
        }
        device->SetTexture(0,nullptr);texture->Release();
    }
    active=nullptr;
}
void checkEquipmentStyle(IDirect3DDevice9* device,const std::filesystem::path& root) {
    const auto source=GameSkinRenderer::readImage(root/"Theme/Default/InvLeft.tga");
    auto* texture=upload(device,source);
    GameSkinRenderer renderer;active=&renderer;renderer.root(root);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    device->SetTexture(0,texture);
    const auto red=[](std::uint32_t pixel){return (pixel>>16)&255;};
    std::array<std::uint32_t,2> frames{};
    for(unsigned i=0;i<frames.size();++i) {
        renderer.select(i==0 ? GameSkin::Gold : GameSkin::Mint);
        GameSkinDraw draw(device,true);
        auto* themed=binding(device);assert(themed!=texture);
        frames[i]=pixelAt(themed,1,20);
        const auto silhouette=pixelAt(themed,14,20), surface=pixelAt(themed,25,20);
        assert(red(frames[i])>red(silhouette) && red(silhouette)>red(surface));
        assert((surface>>24)<180 && (silhouette>>24)==(surface>>24));
        assert(pixelAt(themed,0,0)==0);
        themed->Release();
    }
    assert(frames[0]!=frames[1]);
    assert(pixelAt(texture,1,20)==pixelAt(texture,14,20));
    device->SetTexture(0,nullptr);texture->Release();active=nullptr;
}
void checkSurfaceBlend(IDirect3DDevice9* device,const std::filesystem::path& root) {
    GameSkinRenderer renderer;renderer.root(root);renderer.select(GameSkin::Gold);active=&renderer;
    const auto source=GameSkinRenderer::readImage(root/"Theme/Default/HoriTaskBar.tga");
    auto* texture=upload(device,source);
    struct Vertex{float x,y,z,w;DWORD color;float u,v;};
    const Vertex quad[]={{19.5f,19.5f,0,1,0xffffffff,0,0},{79.5f,19.5f,0,1,0xffffffff,1,0},
                         {19.5f,59.5f,0,1,0xffffffff,0,1},{79.5f,59.5f,0,1,0xffffffff,1,1}};
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);device->SetTexture(0,texture);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE);
    assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xffe6c6a6,1,0)));
    assert(SUCCEEDED(device->BeginScene()));
    { GameSkinDraw draw(device,true,quad,4,sizeof(Vertex));
      assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,quad,sizeof(Vertex)))); }
    assert(SUCCEEDED(device->EndScene()));
    DWORD restored=1;
    assert(SUCCEEDED(device->GetRenderState(D3DRS_ALPHABLENDENABLE,&restored)) && restored==FALSE);
    assert(SUCCEEDED(device->GetTextureStageState(0,D3DTSS_ALPHAARG1,&restored)) && restored==D3DTA_DIFFUSE);
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;D3DSURFACE_DESC info{};
    assert(SUCCEEDED(device->GetRenderTarget(0,&target)));assert(SUCCEEDED(target->GetDesc(&info)));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    std::uint32_t pixel=0;std::memcpy(&pixel,static_cast<const char*>(lock.pBits)+40*lock.Pitch+50*4,4);
    const auto red=(pixel>>16)&255;
    assert(red>80 && red<135);
    copy->UnlockRect();copy->Release();target->Release();
    device->SetTexture(0,nullptr);texture->Release();active=nullptr;
}
void checkReplacementEviction(IDirect3DDevice9* device,const std::filesystem::path& root) {
    GameSkinRenderer renderer;renderer.root(root);active=&renderer;
    const auto tile=GameSkinRenderer::readImage(root/"Theme/Default/WndTile00.tga");
    const auto menu=GameSkinRenderer::readImage(root/"Theme/Default/WndTaskMenu.tga");
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    const auto draw=[&](IDirect3DTexture9* original) {
        renderer.select(GameSkin::Gold);device->SetTexture(0,original);
        GameSkinDraw scope(device,true);auto* themed=binding(device);assert(themed!=original);
        D3DSURFACE_DESC info{};assert(SUCCEEDED(static_cast<IDirect3DTexture9*>(themed)->GetLevelDesc(0,&info)));
        themed->Release();return info.Width;
    };
    auto* oldest=upload(device,tile);assert(draw(oldest)==tile.width);
    for(unsigned i=0;i<192;++i) {
        auto* next=upload(device,menu);assert(draw(next)==menu.width);
        device->SetTexture(0,nullptr);next->Release();
    }
    assert(renderer.matched()==192);
    assert(draw(oldest)==tile.width);
    device->SetTexture(0,nullptr);oldest->Release();active=nullptr;
}
void checkClientD3dx(IDirect3DDevice9* device, const std::filesystem::path& game, const std::filesystem::path& packs) {
    const auto path=game/L"d3dx9_43.dll";
    if(!std::filesystem::is_regular_file(path))return;
    const auto module=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    assert(module);
    using Load=HRESULT(WINAPI*)(IDirect3DDevice9*,const wchar_t*,UINT,UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,DWORD,DWORD,D3DCOLOR,void*,PALETTEENTRY*,IDirect3DTexture9**);
    const auto load=reinterpret_cast<Load>(GetProcAddress(module,"D3DXCreateTextureFromFileExW"));assert(load);
    GameSkinRenderer renderer;renderer.root(game,packs);active=&renderer;
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    constexpr DWORD filter=0x70004;
    for(const auto* name:{L"WndTile00.tga",L"WndEditTile00.tga",L"WndEditTile200.tga",L"ButtTeleporterWnd.tga",L"InvLeft.tga",L"InvRight.tga",L"InvTop.tga",L"InvBottom.tga",L"InvItemNormal.bmp",L"InvItemSelected.bmp",L"HoriTaskBar.tga",L"WndTaskBar1280.bmp"}) {
        const auto texturePath=game/L"Theme/Default"/name;
        if(!std::filesystem::is_regular_file(texturePath))continue;
        for(auto format:{D3DFMT_A8R8G8B8,D3DFMT_A4R4G4B4}) {
            IDirect3DTexture9* original=nullptr;
            assert(SUCCEEDED(load(device,texturePath.c_str(),UINT(-1),UINT(-1),1,0,format,D3DPOOL_MANAGED,filter,filter,0xffff00ff,nullptr,nullptr,&original)));
            device->SetTexture(0,original);D3DSURFACE_DESC before{};assert(SUCCEEDED(original->GetLevelDesc(0,&before)));
            bool matched=false;
            // Each select represents a frame. Large groups of same-sized tiles
            // may consume more than one frame's native reference budget.
            for(unsigned frame=0;frame<16 && !matched;++frame) {
                renderer.select(GameSkin::Gold);
                GameSkinDraw draw(device,true);auto* themed=binding(device);
                if(themed!=original) {
                    D3DSURFACE_DESC after{};assert(SUCCEEDED(static_cast<IDirect3DTexture9*>(themed)->GetLevelDesc(0,&after)));
                    assert(after.Width==before.Width && after.Height==before.Height);matched=true;
                }
                themed->Release();
            }
            if(!matched)std::wcerr<<name<<L" format "<<int(format)<<L" was not recognized\n";
            assert(matched);
            auto* restored=binding(device);assert(restored==original);restored->Release();
            device->SetTexture(0,nullptr);original->Release();
        }
    }
    std::vector<std::string> nativeArt(skinNativeChatArt.begin(),skinNativeChatArt.end());nativeArt.push_back("ftools-chatsend.tga");
    for(const auto& name:nativeArt) {
        const auto image=GameSkinRenderer::readImage(packs/"gold"/name);assert(!image.pixels.empty());
        auto* native=upload(device,image);checkMintParity(device,renderer,native);
        renderer.select(GameSkin::Homesickness);device->SetTexture(0,native);assert(!renderer.apply(device));
        device->SetTexture(0,nullptr);native->Release();
    }
    unsigned menuCount=0;
    for(const auto name:skinMenuIcons) {
        const auto texturePath=game/L"Icon"/name;
        const auto expected=GameSkinRenderer::readImage(packs/"gold"/name);
        if(expected.pixels.empty() || !std::filesystem::is_regular_file(texturePath))continue;
        for(auto format:{D3DFMT_A1R5G5B5,D3DFMT_A8R8G8B8,D3DFMT_DXT1}) {
            if(format==D3DFMT_DXT1 && std::string_view(name)!="icon_bagbag.dds")continue;
            IDirect3DTexture9* original=nullptr;
            assert(SUCCEEDED(load(device,texturePath.c_str(),32,32,1,0,format,D3DPOOL_MANAGED,filter,filter,0xffff00ff,nullptr,nullptr,&original)));
            device->SetTexture(0,original);renderer.select(GameSkin::Gold);
            {GameSkinDraw draw(device,true);auto* themed=binding(device);
             if(themed==original)std::cerr<<"Missing menu icon: "<<name<<" format "<<int(format)<<"\n";
             assert(themed!=original);
             for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)assert(pixelAt(themed,x,y)==expected.pixels[y*32+x]);
             themed->Release();}
            auto* restored=binding(device);assert(restored==original);restored->Release();
            for(auto skin:{GameSkin::Homesickness,GameSkin::Original,GameSkin::Mint}) {
                renderer.select(skin);GameSkinDraw draw(device,true);
                auto* themed=binding(device);assert((themed==original)==(skin!=GameSkin::Mint));
                if(skin==GameSkin::Mint)for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)assert(pixelAt(themed,x,y)==skinMintPixel(expected.pixels[y*32+x]));
                themed->Release();
            }
            device->SetTexture(0,nullptr);original->Release();
        }
        ++menuCount;
    }
    std::cout<<"Authentic Gold menu icons: "<<menuCount<<" files, exact decoded pixels in 16/32-bit client textures; Mint uses identical geometry and alpha; Original and Homesickness unchanged\n";
    renderer.reset();active=nullptr;FreeLibrary(module);
    std::cout<<"Native D3DX triangle-filtered window chrome, equipment, item cells and taskbars matched in 16- and 32-bit formats\n";
}
void saveSkinTexture(IDirect3DBaseTexture9* base,unsigned w,unsigned h,const std::filesystem::path& output) {
    auto* texture=static_cast<IDirect3DTexture9*>(base);
    D3DLOCKED_RECT lock{};
    assert(SUCCEEDED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
    Gdiplus::Bitmap bitmap(w,h,PixelFormat32bppARGB);
    Gdiplus::BitmapData data{};
    Gdiplus::Rect bounds(0,0,w,h);
    assert(bitmap.LockBits(&bounds,Gdiplus::ImageLockModeWrite,PixelFormat32bppARGB,&data)==Gdiplus::Ok);
    for(unsigned y=0;y<h;++y)
        std::memcpy(static_cast<char*>(data.Scan0)+ptrdiff_t(y)*data.Stride,
                    static_cast<const char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch,w*4);
    assert(bitmap.UnlockBits(&data)==Gdiplus::Ok);
    texture->UnlockRect(0);
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(bitmap.Save(output.c_str(),&png,nullptr)==Gdiplus::Ok);
}
// Replay separate background, controls, input glyphs and caret through the
// actual draw wrapper. A background-only capture cannot catch duplicated icons
// or a field whose lower edge crosses the input baseline.
void checkChatInputLayers(IDirect3DDevice9* device,const SkinImage& backdrop,
                          const std::filesystem::path& game,const std::filesystem::path& captures,bool native=false,bool send=false,unsigned chatWidth=464) {
    const unsigned canvasWidth=chatWidth+48;
    active->nativeChatSend(send);
    active->select(GameSkin::Gold);
    IDirect3DSurface9 *previous=nullptr,*target=nullptr,*readback=nullptr;
    D3DVIEWPORT9 viewport{};assert(SUCCEEDED(device->GetViewport(&viewport)));
    assert(SUCCEEDED(device->GetRenderTarget(0,&previous)));
    assert(SUCCEEDED(device->CreateRenderTarget(canvasWidth,192,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,nullptr)));
    assert(SUCCEEDED(device->SetRenderTarget(0,target)));
    D3DVIEWPORT9 next{0,0,canvasWidth,192,0,1};device->SetViewport(&next);
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);
    device->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);device->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    device->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_MODULATE);
    device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);device->SetTextureStageState(0,D3DTSS_ALPHAARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE);
    device->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_POINT);device->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_POINT);
    const auto draw=[&](const SkinImage& image,float x,float y,float w,float h,float u=1.f,float v=1.f,float firstU=0.f,bool nativeAtlas=false) {
        unsigned tw=image.width,th=image.height;
        if(nativeAtlas){tw=1;th=1;while(tw<image.width)tw*=2;while(th<image.height)th*=2;}
        auto* texture=upload(device,image,tw,th);
        u*=float(image.width)/tw;firstU*=float(image.width)/tw;v*=float(image.height)/th;
        // Match the native TGA loader: unchanged texels in a padded allocation.
        if(nativeAtlas)for(unsigned sy=0;sy<image.height;++sy)for(unsigned sx=0;sx<image.width;++sx)
            assert(pixelAt(texture,sx,sy)==image.pixels[sy*image.width+sx]);
        device->SetTexture(0,texture);
        struct Vertex {float x,y,z,rhw;DWORD color;float u,v;};
        const Vertex quad[]={{x-.5f,y-.5f,0,1,0xffffffff,firstU,0},{x+w-.5f,y-.5f,0,1,0xffffffff,firstU+u,0},{x+w-.5f,y+h-.5f,0,1,0xffffffff,firstU+u,v},
            {x-.5f,y-.5f,0,1,0xffffffff,firstU,0},{x+w-.5f,y+h-.5f,0,1,0xffffffff,firstU+u,v},{x-.5f,y+h-.5f,0,1,0xffffffff,firstU,v}};
        bool replaced=false;
        {GameSkinDraw pass(device,true,quad,6,sizeof(Vertex));auto* bound=binding(device);replaced=bound!=texture;bound->Release();
            assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLELIST,2,quad,sizeof(Vertex))));}
        device->SetTexture(0,nullptr);texture->Release();
        return replaced;
    };
    SkinImage text{112,16,std::vector<std::uint32_t>(112*16)};
    {
        Gdiplus::Bitmap raster(text.width,text.height,PixelFormat32bppARGB);
        Gdiplus::Graphics graphics(&raster);graphics.Clear(Gdiplus::Color(0,0,0,0));
        graphics.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        Gdiplus::Font font(L"Tahoma",12,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
        Gdiplus::SolidBrush ink(Gdiplus::Color(255,255,255,255));
        assert(graphics.DrawString(L"Тест Aa 123",-1,&font,Gdiplus::PointF(0,0),&ink)==Gdiplus::Ok);
        Gdiplus::BitmapData data{};Gdiplus::Rect bounds(0,0,text.width,text.height);
        assert(raster.LockBits(&bounds,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)==Gdiplus::Ok);
        for(unsigned y=0;y<text.height;++y)std::memcpy(text.pixels.data()+y*text.width,static_cast<const char*>(data.Scan0)+ptrdiff_t(y)*data.Stride,text.width*4);
        raster.UnlockBits(&data);
    }
    assert(SUCCEEDED(device->Clear(0,nullptr,D3DCLEAR_TARGET,0xff536051,1,0)));
    assert(SUCCEEDED(device->BeginScene()));
    draw(backdrop,16,16,float(chatWidth),143,float(chatWidth)/backdrop.width,143.f/backdrop.height);
    const auto plan=goldChatLayout(chatWidth-12,131,send);
    const auto rect=[&](unsigned id) {for(const auto& item:plan)if(item.id==id)return item.rect;assert(false);return SkinRect{};};
    unsigned x=20,index=0;
    constexpr std::array<unsigned,5> channelIds{549,348,325,335,338};
    constexpr std::array<const char*,5> channelArt{"buttchatchat02.tga","buttchatwhisper.tga","buttchatshout.tga","buttchattroupe.tga","buttchatguild.tga"};
    for(auto name:{"ButtChatChat.bmp","ButtChatWhisper.bmp","ButtChatShout.bmp","ButtChatTroupe.bmp","ButtChatGuild.bmp"}) {
        if(native) {
            const auto channel=GameSkinRenderer::readImage(active->resources()/"gold"/channelArt[index]);
            assert(channel.width==156 && channel.height==16);
            const auto r=rect(channelIds[index++]);draw(channel,22.f+r.left,22.f+r.top,26,16,1.f/6,1.f,1.f/6,true);continue;
        }
        const auto channel=GameSkinRenderer::readImage(game/"Theme/Default"/name);
        draw(channel,float(x),112,46,17,1.f/6);x+=46;
    }
    if(send) {
        const auto button=GameSkinRenderer::readImage(active->resources()/"gold/ftools-chatsend.tga");
        assert(button.width==184 && button.height==23);
        const auto r=rect(304);assert(r.width()==46 && r.height()==23);
        draw(button,22.f+r.left,22.f+r.top,46,23,.25f,1.f,.25f,true);
    }
    const auto macro=rect(162),edit=rect(107);
    if(native) {
        for(const auto [id,name]:{std::pair{239u,"ftools-chatsystem-toggle.tga"},
                                  std::pair{570u,"buttchatfilter.tga"},std::pair{116u,"buttchatexit.tga"}}) {
            const auto art=GameSkinRenderer::readImage(active->resources()/"gold"/name);
            assert(art.height==20 && art.width==(id==239 ? 120u:80u));
            const auto r=rect(id);draw(art,22.f+r.left,22.f+r.top,20,20,20.f/art.width,1.f,20.f/art.width,true);
        }
        const auto history=rect(113);
        draw(text,22.f+history.left,22.f+history.top,112,16);
    }
    const unsigned textX=native ? 22+edit.left:48,textY=native ? 22+edit.top:135;
    const unsigned caretX=textX+112,caretY=textY+2;
    assert(draw(GameSkinRenderer::readImage(game/"Theme/Default/wndButtMacroChat.bmp"),native ? 22.f+macro.left:20,native ? 22.f+macro.top:136,20,15));
    draw(text,float(textX),float(textY),112,16);
    const SkinImage caret{1,1,{0xffffffff}};draw(caret,float(caretX),float(caretY),1,13);
    assert(SUCCEEDED(device->EndScene()));
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(canvasWidth,192,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,readback)));
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(readback->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    SkinImage result{canvasWidth,192,std::vector<std::uint32_t>(canvasWidth*192)};
    for(unsigned y=0;y<192;++y)std::memcpy(result.pixels.data()+y*canvasWidth,static_cast<const char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch,canvasWidth*4);
    readback->UnlockRect();
    unsigned visible=0;
    for(unsigned y=0;y<16;++y)for(unsigned x=0;x<112;++x)if((text.pixels[y*112+x]>>24)>240) {
        assert((result.pixels[(textY+y)*canvasWidth+textX+x]&0xffffffu)==0xffffffu);++visible;
    }
    assert(visible>40);
    if(native) {
        const auto history=rect(113);
        assert(history.left+6>=12 && history.top+6>=14);
        for(unsigned y=0;y<16;++y)for(unsigned x=0;x<112;++x)if((text.pixels[y*112+x]>>24)>240)
            assert((result.pixels[(22+history.top+y)*canvasWidth+22+history.left+x]&0xffffffu)==0xffffffu);
    }
    for(unsigned y=caretY;y<caretY+13;++y)assert((result.pixels[y*canvasWidth+caretX]&0xffffffu)==0xffffffu);
    if(!captures.empty()) {
        // RGB already includes the opaque scene clear. DX9's ordinary blend
        // also writes alpha, which is not coverage of this completed frame.
        // Exporting it would blend the screenshot against its viewer twice.
        auto frame=result;
        for(auto& pixel:frame.pixels)pixel|=0xff000000u;
        auto* image=upload(device,frame);
        const auto output=captures/(chatWidth==640 ? "gold-native-chat-send-wide.png":chatWidth==528 ? "gold-native-chat-send-reference.png":send ? "gold-native-chat-send.png":native ? "gold-native-chat-input.png":"gold-chat-input.png");
        saveSkinTexture(image,frame.width,frame.height,output);image->Release();
        Gdiplus::Bitmap saved(output.c_str());
        assert(saved.GetLastStatus()==Gdiplus::Ok);
        assert(saved.GetWidth()==result.width && saved.GetHeight()==result.height);
        Gdiplus::BitmapData data{};Gdiplus::Rect bounds(0,0,result.width,result.height);
        assert(saved.LockBits(&bounds,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)==Gdiplus::Ok);
        for(unsigned y=0;y<result.height;++y) {
            const auto* row=reinterpret_cast<const std::uint32_t*>(static_cast<const char*>(data.Scan0)+ptrdiff_t(y)*data.Stride);
            for(unsigned x=0;x<result.width;++x)
                assert(row[x]==(result.pixels[y*result.width+x]|0xff000000u));
        }
        assert(saved.UnlockBits(&data)==Gdiplus::Ok);
    }
    // Both text and caret remain above the input's horizontal bottom stroke.
    for(unsigned x=48;x<=160;++x)assert((result.pixels[(send?150:152)*canvasWidth+x]&0xffffffu)==0x746b55u);
    active->nativeChatSend(false);
    device->SetRenderTarget(0,previous);device->SetViewport(&viewport);
    readback->Release();target->Release();previous->Release();
}
void checkCounterStroke(IDirect3DDevice9* device) {
    // The test window has been positioned with an item stack at (50,80).
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
    device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
    device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
    device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
    device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
    device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    SkinImage counters{256,128,std::vector<std::uint32_t>(256*128)};
    for(unsigned i=0;i<32;++i)counters.pixels[i]=i<24?0xff000000:0xffffffff;
    auto* stack=upload(device,counters);device->SetTexture(0,stack);
    device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
    struct Digit {float x,y,z,rhw;DWORD ink;float u,v;};
    const Digit strip[]={{50,80,0,1,0xffffffff,0,0},{82,80,0,1,0xffffffff,32.f/256,0},
        {50,88,0,1,0xffffffff,0,1.f/128},{82,88,0,1,0xffffffff,32.f/256,1.f/128}};
    assert(SUCCEEDED(device->BeginScene()));
    {GameSkinDraw draw(device,true,strip,4,sizeof(Digit));
     assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,strip,sizeof(Digit))));}
    assert(SUCCEEDED(device->EndScene()));
    IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);
    D3DSURFACE_DESC info{};target->GetDesc(&info);
    assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
    assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));
    D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
    const auto* line=reinterpret_cast<const DWORD*>(static_cast<const char*>(lock.pBits)+84*lock.Pitch);
    assert((line[55]&0xffffff)==0 && (line[78]&0xffffff)==0xffffff);
    copy->UnlockRect();copy->Release();target->Release();stack->Release();
}
void checkComposedClientWindows(IDirect3DDevice9* device,const std::filesystem::path& game,const std::filesystem::path& packs,
                                 const std::filesystem::path& captures) {
    std::array<SkinImage,12> tiles;
    for(unsigned i=0;i<tiles.size();++i) {
        const auto name="WndTile"+std::string(i<10 ? "0":"")+std::to_string(i)+".tga";
        tiles[i]=GameSkinRenderer::readImage(game/"Theme/Default"/name);
        if(tiles[i].width!=16 || tiles[i].height!=16)return;
    }
    const auto fill=GameSkinRenderer::readImage(packs/"gold/wndtile07.tga");
    if(fill.pixels.empty())return;
    GameSkinRenderer renderer;renderer.root(game,packs);active=&renderer;
    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
    for(const auto dims:{std::array{272u,624u,512u,1024u},std::array{770u,344u,1024u,512u},
                         std::array{544u,272u,1024u,512u},std::array{416u,288u,512u,512u},
                         std::array{448u,464u,512u,512u},std::array{252u,458u,512u,512u},std::array{272u,352u,512u,512u},
                         std::array{336u,288u,512u,512u},std::array{304u,352u,512u,512u},
                         std::array{320u,368u,512u,512u},std::array{320u,208u,512u,256u},std::array{192u,128u,256u,128u}}) {
        const auto [w,h,tw,th]=dims;
        SkinImage frame{tw,th,std::vector<std::uint32_t>(tw*th,0xffeeeeee)};
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
            const auto col=x<16 ? 0u:x>=w-16 ? 2u:1u;
            const auto row=y<16 ? 0u:y<32 ? 3u:y>=h-16 ? 9u:6u;
            const unsigned sx=col==2 ? x-(w-16):x%16,sy=row==9 ? y-(h-16):y%16;
            frame.pixels[y*tw+x]=tiles[row+col].pixels[sy*16+sx];
        }
        auto* native=upload(device,frame);device->SetTexture(0,native);renderer.select(GameSkin::Gold);
        {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=native);
         assert((pixelAt(themed,18,33)&0xffffffu)==(fill.pixels[18]&0xffffffu) && (pixelAt(themed,18,33)>>24)>=232);
         if(w+1<tw && h+1<th)assert(pixelAt(themed,w+1,h+1)==0);themed->Release();}
        if(w==544) {
            // APP_OFFLINE_COLLECTOR_MANAGE draws 12 x 6 quantities in a
            // separate pass. No ItemSlotDraw is active during this test.
            for(auto skin:{GameSkin::Gold,GameSkin::Mint}) {
                renderer.select(skin);testPanelTexture=native;testPanelBox={10,6,554,278};
                device->SetTexture(0,native);{GameSkinDraw draw(device,true,nullptr,4);}
                NativeSkinSurface backing{{24,36,416,228},0xeeeeeeee};
                assert(renderer.surfaceInk(backing));
                for(int row=0;row<6;++row)for(int col=0;col<12;++col) {
                    const int x=26+col*32,y=36+row*32;
                    for(int dx:{1,30})assert(renderer.textInk(device,x+dx,y+26,0xff000000)==0xff000000);
                    assert(renderer.textInk(device,x+24,y+26,0xffffffff)==0xffffffff);
                }
                assert(renderer.textInk(device,462,64,0xff000000)!=0xff000000);
                assert(renderer.textInk(device,100,244,0xff000000)!=0xff000000);
                checkCounterStroke(device);
                NativeSkinSurface popup{{38,58,192,112},0xeeeeeeee};
                assert(renderer.surfaceInk(popup));
                assert(renderer.textInk(device,55,82,0xff000000)!=0xff000000);
                testPanelTexture=nullptr;
                device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            }
            renderer.select(GameSkin::Gold);
        }
        if(w==416) {
            // Independent, delayed tab text in a resized root. The unused
            // gaps and the caption below each grid still need contrast.
            testPanelTexture=native;testPanelBox={10,6,426,294};
            for(float left:{22.f,150.f,278.f})testPanelGrids.addTab({left,36,left+108,246});
            device->SetTexture(0,native);{GameSkinDraw draw(device,true,nullptr,4);}
            for(int left:{22,150,278}) {
                assert(renderer.textInk(device,left+30,82,0xff000000)==0xff000000);
                assert(renderer.textInk(device,left+104,82,0xff000000)!=0xff000000);
                assert(renderer.textInk(device,left+30,237,0xff000000)!=0xff000000);
            }
            checkCounterStroke(device);
            testPanelGrids={};testPanelTexture=nullptr;
            device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            // Unrecognized layout using the synchronous slot painter.
            for(auto skin:{GameSkin::Gold,GameSkin::Mint}) {
                renderer.select(skin);testPanelTexture=native;testPanelBox={10,6,float(w+10),float(h+6)};
                device->SetTexture(0,native);{GameSkinDraw draw(device,true,nullptr,4);}
                const auto normal=renderer.textInk(device,55,82,0xff000000);
                assert((normal&0xffffffu)!=0);
                {
                    ItemSlotDraw slot;
                    {ItemSlotDraw nested;assert(ItemSlotDraw::active());}
                    assert(renderer.textInk(device,55,82,0x99000000)==0x99000000);
                    assert(renderer.textInk(device,55,82,0xffffffff)==0xffffffff);
                    checkCounterStroke(device);
                }
                assert(renderer.textInk(device,55,82,0xff000000)==normal);
                testPanelTexture=nullptr;
                device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            }
            renderer.select(GameSkin::Gold);
        }
        if(w==272 && h==352) {
            testPanelTexture=native;testPanelBox={30,8,302,360};
            {GameSkinDraw draw(device,true,nullptr,4);}
            for(int row=0;row<7;++row)for(int col=0;col<7;++col) {
                const int x=52+col*32,y=82+row*32;
                assert(renderer.textInk(device,x,y,0xff000000)==0xff000000);
                assert(renderer.textInk(device,x,y,0xffffffff)==0xffffffff);
            }
            assert(renderer.textInk(device,90,48,0xff000000)==0xfff4f0e2);
            assert(renderer.textInk(device,90,302,0xff000000)==0xfff4f0e2);
            checkCounterStroke(device);
            NativeSkinSurface overBag{{45,70,200,112},0xeeeeeeee};
            assert(renderer.surfaceInk(overBag));
            assert(renderer.textInk(device,55,82,0xff000000)==0xfff4f0e2);
            testPanelTexture=nullptr;
            device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
        }
        device->SetTexture(0,nullptr);native->Release();
        frame.pixels[tw*(h/2)+w/2]=0xffff0000;
        auto* unrelated=upload(device,frame);device->SetTexture(0,unrelated);assert(!renderer.apply(device));
        device->SetTexture(0,nullptr);unrelated->Release();
        if(w==192) for(const unsigned slotTop:{22u,26u}) {
            frame.pixels[tw*(h/2)+w/2]=tiles[7].pixels[(h/2%16)*16+w/2%16];
            for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
                const auto col=x<16?0u:x>=w-16?2u:1u,row=y<16?0u:y<32?3u:y>=h-16?9u:6u;
                const auto sx=col==2?x-(w-16):x%16,sy=row==9?y-(h-16):y%16;
                frame.pixels[y*tw+x]=tiles[row+col].pixels[sy*16+sx];
            }
            const auto slot=GameSkinRenderer::readImage(game/"Theme/Default/WndElemItemBlank.tga");assert(slot.width==32 && slot.height==32);
            for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)
                for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x) {
                    auto& dest=frame.pixels[(slotTop+row*30+y)*tw+84+col*32+x];const auto src=slot.pixels[y*32+x];
                    dest=(dest&0xff000000u)|skinMix(dest,src,float(src>>24)/255.f);
                }
            for(auto format:{D3DFMT_A4R4G4B4,D3DFMT_A8R8G8B8}) {
                renderer.select(GameSkin::Gold);
                auto* pet=upload(device,frame,tw,th,format);device->SetTexture(0,pet);
                {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=pet);
                 auto* cell=upload(device,slot);device->SetTexture(0,cell);auto* old=renderer.apply(device);assert(old);auto* expected=binding(device);
                 for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)
                     for(unsigned y=0;y<30;++y)for(unsigned x=0;x<32;++x)
                         if((pixelAt(expected,x,y)>>24) && pixelAt(themed,84+col*32+x,slotTop+row*30+y)!=pixelAt(expected,x,y)) {
                             std::cerr<<"Pet slot mismatch row="<<row<<" col="<<col<<" x="<<x<<" y="<<y<<" format="<<format<<"\n";assert(false);
                         }
                 for(unsigned x=0;x<32;++x)assert(pixelAt(expected,x,30)==0 && pixelAt(expected,x,31)==0);
                 for(unsigned y=0;y<30;++y)assert(pixelAt(expected,0,y)==0 && pixelAt(expected,31,y)==0);
                 assert((pixelAt(expected,1,0)>>24) && (pixelAt(expected,30,29)>>24)); // 30 x 30, not 32 x 30
                 if(!captures.empty())saveSkinTexture(themed,w,h,captures/"gold-pet-slots.png");
                 device->SetTexture(0,old);old->Release();expected->Release();cell->Release();themed->Release();}
                checkMintParity(device,renderer,pet);
                device->SetTexture(0,nullptr);pet->Release();
            }
        }
        if(w==320) {
            frame.pixels[tw*(h/2)+w/2]=tiles[7].pixels[(h/2%16)*16+w/2%16];
            const auto slot=GameSkinRenderer::readImage(game/"Theme/Default/WndChgElemItem.bmp");
            assert(slot.width==32 && slot.height==32);
            const unsigned sx=h==368?20:136,sy=h==368?252:36;
            for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x) {
                auto& dest=frame.pixels[(sy+y)*tw+sx+x];const auto src=slot.pixels[y*32+x];
                dest=(dest&0xff000000u)|skinMix(dest,src,float(src>>24)/255.f);
            }
            for(auto format:{D3DFMT_A4R4G4B4,D3DFMT_A8R8G8B8}) {
                auto* mail=upload(device,frame,tw,th,format);device->SetTexture(0,mail);renderer.select(GameSkin::Gold);
                testMessageTexture=mail;testMessageBox={50,60,180,120};
                struct Vertex{float x,y,z,rhw,u,v;};
                const Vertex quad[]={{40,40,0,1,0,0},{360,40,0,1,1,0},{360,float(40+h),0,1,1,1}};
                {GameSkinDraw draw(device,true,quad,3,sizeof(Vertex));auto* themed=binding(device);assert(themed!=mail);
                 auto* separate=upload(device,slot);device->SetTexture(0,separate);
                 IDirect3DBaseTexture9* before=renderer.apply(device);assert(before);auto* expected=binding(device);
                 for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)
                     if(pixelAt(expected,x,y)>>24)assert(pixelAt(themed,sx+x,sy+y)==pixelAt(expected,x,y));
                 device->SetTexture(0,before);before->Release();expected->Release();separate->Release();
                 if(!captures.empty())saveSkinTexture(themed,w,h,captures/(h==368?"gold-mail-slot.png":"gold-upgrade-slots.png"));
                 themed->Release();}
                assert(renderer.textInk(device,60,90,0xff444444)==0xffd9d6cd);
                assert(renderer.textInk(device,60,90,0x80ff0000)==0x80ffce72);
                assert(renderer.textInk(device,60,90,0xff0000ff)==0xff78d8ff);
                assert(renderer.textInk(device,200,90,0xffff0000)==0xffff0000);
                checkMessageGlyphs(device);
                testMessageTexture=nullptr;
                // Clear the message scope by drawing the next ordinary root.
                device->SetTexture(0,mail);{GameSkinDraw draw(device,true,quad,3,sizeof(Vertex));}
                device->SetTexture(0,nullptr);mail->Release();
                SkinImage inset{128,128,std::vector<std::uint32_t>(128*128)};
                std::array<SkinImage,9> editTiles;
                for(unsigned i=0;i<9;++i)editTiles[i]=GameSkinRenderer::readImage(game/"Theme/Default"/("WndEditTile0"+std::to_string(i)+".tga"));
                for(unsigned y=0;y<90;++y)for(unsigned x=0;x<120;++x) {
                    const unsigned col=x<8?0:x>=112?2:1,row=y<10?0:y>=80?2:1;
                    const auto& art=editTiles[row*3+col];
                    inset.pixels[y*128+x]=art.pixels[(y%10)*8+x%8];
                }
                auto* child=upload(device,inset,128,128,format);device->SetTexture(0,child);
                testEditActive=true;testEditTexture=child;testEditBox={200,80,320,170};
                const Vertex childQuad[]={{200,80,0,1,0,0},{320,80,0,1,1,0},{320,170,0,1,1,1}};
                device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
                device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
                device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
                {GameSkinDraw draw(device,true,childQuad,3,sizeof(Vertex));auto* themed=binding(device);assert(themed!=child);themed->Release();
                 std::array<float,4> focus{};device->GetPixelShaderConstantF(70,focus.data(),1);assert(focus==testEditBox);
                 IDirect3DPixelShader9* shader=nullptr;device->GetPixelShader(&shader);assert(shader);shader->Release();}
                testEditActive=false;testEditTexture=nullptr;
                // Later right-side fields must not discard the left list's
                // contrast bounds (portal and character child windows).
                assert(renderer.textInk(device,60,90,0xff444444)==0xffd9d6cd);
                assert(renderer.textInk(device,60,90,0xff0000ff)==0xffffd346);
                // Reproduce a portal's narrow current child scissor and a
                // later native label in its other column. Contrast follows
                // the verified owner, not that last sibling's rectangle.
                auto* ownerTexture=upload(device,frame,tw,th,format);device->SetTexture(0,ownerTexture);
                {GameSkinDraw draw(device,true,quad,3,sizeof(Vertex));}
                testTextPanel={ownerTexture,{40,40,360,float(40+h)}};testTextPanelActive=true;
                NativeSkinSurface sibling{{200,80,320,170},0xeeeeeeee};renderer.surfaceInk(sibling);
                assert(renderer.textInk(device,60,90,0xff000000)==0xfff4f0e2);
                assert(renderer.textInk(device,350,180,0xff444444)==0xffd9d6cd);
                assert(renderer.textInk(device,370,180,0xff000000)==0xff000000);
                // The native title uses a white face and a blue outline on
                // the same sheet. Check both, plus the portal's normal,
                // selected and black body ink below an overlapping popup.
                SkinImage sheet{256,128,std::vector<std::uint32_t>(256*128)};
                for(unsigned i=0;i<32;++i)sheet.pixels[i]=i<16?0xff8888ff:0xffffffff;
                auto* glyph=upload(device,sheet);device->SetTexture(0,glyph);
                device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
                device->SetRenderState(D3DRS_ZENABLE,FALSE);device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
                device->SetRenderState(D3DRS_ALPHABLENDENABLE,FALSE);
                assert(SUCCEEDED(device->BeginScene()));
                const auto row=[&](float top,DWORD color) {
                    struct Glyph {float x,y,z,rhw;DWORD ink;float u,v;};
                    const Glyph points[]={{50,top,0,1,color,0,0},{82,top,0,1,color,32.f/256,0},
                        {50,top+8,0,1,color,0,1.f/128},{82,top+8,0,1,color,32.f/256,1.f/128}};
                    GameSkinDraw draw(device,true,points,4,sizeof(Glyph));
                    assert(SUCCEEDED(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,points,sizeof(Glyph))));
                };
                row(46,0xffffffff);row(90,0xff444444);row(110,0xff0000ff);row(135,0xff4040ff);row(180,0xff000000);row(154,0xff000099);row(51,0xff888888);
                assert(SUCCEEDED(device->EndScene()));
                IDirect3DSurface9 *target=nullptr,*copy=nullptr;device->GetRenderTarget(0,&target);
                D3DSURFACE_DESC info{};target->GetDesc(&info);
                assert(SUCCEEDED(device->CreateOffscreenPlainSurface(info.Width,info.Height,info.Format,D3DPOOL_SYSTEMMEM,&copy,nullptr)));
                assert(SUCCEEDED(device->GetRenderTargetData(target,copy)));
                D3DLOCKED_RECT lock{};assert(SUCCEEDED(copy->LockRect(&lock,nullptr,D3DLOCK_READONLY)));
                const auto rgb=[&](int x,int y){DWORD p;std::memcpy(&p,static_cast<const char*>(lock.pBits)+y*lock.Pitch+x*4,4);return p&0xffffffu;};
                assert(rgb(76,158)==0xf6cc4d && rgb(76,55)==0x361a08);
                assert(rgb(54,50)==0x361a08 && rgb(76,50)==0xffdc79);
                assert(rgb(76,94)>0xc0c0c0 && rgb(76,114)==0xf6cc4d && rgb(76,139)==0xf6cc4d && rgb(76,184)==0xffffff);
                copy->UnlockRect();copy->Release();target->Release();glyph->Release();
                device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
                testTextPanelActive=false;device->SetTexture(0,nullptr);ownerTexture->Release();
                device->SetTexture(0,nullptr);child->Release();
            }
        }
        if(w==448) {
            // APP_VENDOR_REVISION/PREVIEW: two columns of ten native 200x32
            // edit controls, a shop-name field and the 200-series heading.
            // Tile rows use an 8px pitch even though the images are 10px tall.
            frame.pixels[tw*(h/2)+w/2]=tiles[7].pixels[(h/2%16)*16+w/2%16];
            const auto field=[&](unsigned x,unsigned y,unsigned width,unsigned height,unsigned series) {
                for(unsigned row=0;row<height/8;++row)for(unsigned col=0;col<width/8;++col) {
                    const unsigned tile=(row==0?0:row+1==height/8?6:3)+(col==0?0:col+1==width/8?2:1);
                    const auto name="WndEditTile"+std::string(series?"2":"")+"0"+std::to_string(tile)+".tga";
                    const auto art=GameSkinRenderer::readImage(game/"Theme/Default"/name);
                    assert(art.width==8 && art.height==10);
                    for(unsigned v=0;v<10;++v)for(unsigned u=0;u<8;++u) {
                        auto& pixel=frame.pixels[(y+row*8+v)*tw+x+col*8+u];
                        const auto source=art.pixels[v*8+u];
                        pixel=(pixel&0xff000000u)|skinMix(pixel,source,float(source>>24)/255.f);
                    }
                }
            };
            field(14,39,200,20,0);field(10,68,280,16,2);
            for(unsigned row=0;row<10;++row)for(unsigned x:{12u,232u})field(x,96+row*36,200,32,0);
            auto* shop=upload(device,frame,tw,th,D3DFMT_A4R4G4B4);device->SetTexture(0,shop);renderer.select(GameSkin::Gold);
            {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=shop);
             const auto gold=GameSkinRenderer::readImage(packs/"gold/wndedittile04.tga");
             for(unsigned row=0;row<10;++row)for(unsigned x:{12u,232u})
                 assert(pixelAt(themed,x+10,96+row*36+10)==gold.pixels[2*8+2]);
             if(!captures.empty())saveSkinTexture(themed,w,h,captures/"gold-private-shop.png");themed->Release();}
            testPanelTexture=shop;
            for(float left:{30.f,-190.f}) {
                testPanelBox={left,-24,left+448,440};
                device->SetTexture(0,shop);{GameSkinDraw draw(device,true,nullptr,4);}
                for(int row=0;row<10;++row) {
                    const int y=82+row*36;
                    assert(renderer.textInk(device,55,y,0xff000000)==0xff000000);
                    assert(renderer.textInk(device,78,y,0xffffffff)==0xffffffff);
                    assert(renderer.textInk(device,100,y,0xff000000)==0xfff4f0e2);
                }
                checkCounterStroke(device);
                NativeSkinSurface overShop{{45,70,200,112},0xeeeeeeee};
                assert(renderer.surfaceInk(overShop));
                assert(renderer.textInk(device,55,82,0xff000000)==0xfff4f0e2);
            }
            testPanelTexture=nullptr;
            device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            device->SetTexture(0,nullptr);shop->Release();
        }
        if(w==252) {
            for(unsigned y=30;y<h-36;++y)for(unsigned x=12;x<w-12;++x)
                frame.pixels[y*tw+x]=0xffdddddd;
            // Tabs overlap an inset, so transparent corner pixels see that
            // inset rather than the parent sheet. Match the opaque artwork.
            for(unsigned cell=0;cell<28;++cell) {
                const unsigned piece=cell==0?0:cell==13?4:cell==27?5:1;
                const auto tab=GameSkinRenderer::readImage(game/"Theme/Default"/("WndTabTile0"+std::to_string(piece)+".bmp"));
                for(unsigned v=0;v<20;++v)for(unsigned u=0;u<8;++u)
                    if(tab.pixels[v*8+u]>>24)frame.pixels[(h-36+v)*tw+12+cell*8+u]=tab.pixels[v*8+u];
            }
            auto* stats=upload(device,frame,tw,th,D3DFMT_A4R4G4B4);device->SetTexture(0,stats);renderer.select(GameSkin::Gold);
            {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=stats);
             assert((pixelAt(themed,w/2,h/2)&0xffffffu)<0x808080u);
             const auto tab=GameSkinRenderer::readImage(packs/"gold/wndtabtile01.bmp");
             assert(pixelAt(themed,24,h-28)==tab.pixels[8*8+4]);
             if(!captures.empty())saveSkinTexture(themed,w,h,captures/"gold-character.png");themed->Release();}
            device->SetTexture(0,nullptr);stats->Release();
        }
        if(w==272 && h==624) {
            for(auto [name,x,y]:{std::tuple{"InvLeft.tga",8,26},{"InvRight.tga",214,26},{"InvTop.tga",72,26},{"InvBottom.tga",60,232},{"ButtMoney.tga",72,574}}) {
                const auto art=GameSkinRenderer::readImage(game/"Theme/Default"/name);assert(!art.pixels.empty());
                for(unsigned dy=0;dy<art.height;++dy)for(unsigned dx=0;dx<art.width;++dx)
                    if(art.pixels[dy*art.width+dx]>>24)frame.pixels[(dy+y)*tw+dx+x]=art.pixels[dy*art.width+dx];
            }
            auto* inventory=upload(device,frame,tw,th,D3DFMT_A4R4G4B4);device->SetTexture(0,inventory);renderer.select(GameSkin::Gold);
            // A vendor can upload several item textures before its frame. The
            // inventory skin must still bind on the first frame draw.
            const SkinImage icon{32,32,std::vector<std::uint32_t>(32*32,0xffff4444)};
            for(unsigned i=0;i<8;++i) {
                auto* other=upload(device,icon);device->SetTexture(0,other);
                assert(!renderer.apply(device));other->Release();
            }
            device->SetTexture(0,inventory);
            struct Vertex {float x,y,z,rhw,u,v;};
            const Vertex bounds[]={{0,0,0,1,0,0},{272,0,0,1,1,0},{272,624,0,1,1,1}};
            {GameSkinDraw draw(device,true,bounds,3,sizeof(Vertex));auto* themed=binding(device);assert(themed!=inventory);
             assert(pixelAt(themed,w/2,h/2)==0xffff0000 && pixelAt(themed,96,56)==fill.pixels[8*16]);
             // The money static is part of the 16-bit window upload here.
             unsigned warm=0,blue=0;
             for(unsigned y=574;y<594;++y)for(unsigned x=72;x<91;++x) {
                 const auto p=pixelAt(themed,x,y);
                 if(y==574 || y==593)assert(p==fill.pixels[(y%16)*16+x%16]);
                 warm+=(p>>16&255)>(p&255)+32;
                 blue+=(p&255)>(p>>16&255)+32;
             }
             assert(warm>30 && !blue);
             if(!captures.empty())saveSkinTexture(themed,w,h,captures/"gold-inventory.png");themed->Release();}
            renderer.select(GameSkin::Gold);
            device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);
            {GameSkinDraw draw(device,true,bounds,3,sizeof(Vertex));}
            SkinImage font{32,32,std::vector<std::uint32_t>(32*32)};
            for(unsigned i=0;i<font.pixels.size();i+=2)font.pixels[i]=0xffffffffu;
            auto* glyphs=upload(device,font);
            device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE);
            device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE);
            device->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE);
            device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
            device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
            device->SetTexture(0,glyphs);
            {
                GameSkinDraw text(device,true);
                std::array<float,4> money{};
                assert(SUCCEEDED(device->GetPixelShaderConstantF(33,money.data(),1)));
                assert((money==std::array{88.f,579.f,259.f,602.f}));
            }
            testPanelTexture=inventory;testPanelBox={30,50,302,674};device->SetTexture(0,inventory);
            {GameSkinDraw draw(device,true,nullptr,4);}
            device->SetTexture(0,glyphs);
            {GameSkinDraw text(device,true);std::array<float,4> money{};
             device->GetPixelShaderConstantF(33,money.data(),1);assert((money==std::array{118.f,629.f,289.f,652.f}));}
            // Counters have dark stroke pixels in both CPU and baked text.
            // A tooltip covering the same pixels must still get light text.
            assert(renderer.textInk(device,70,380,0xff000000)==0xff000000);
            assert(renderer.textInk(device,70,380,0xffffffff)==0xffffffff);
            NativeSkinSurface listBacking{{42,342,276,600},0xeeeeeeee};
            assert(renderer.surfaceInk(listBacking));
            assert(renderer.textInk(device,70,380,0xff000000)==0xff000000);
            NativeSkinSurface overGrid{{50,370,200,405},0xeeeeeeee};
            assert(renderer.surfaceInk(overGrid));
            assert(renderer.textInk(device,70,380,0xff000000)==0xfff4f0e2);
            // Slide the real inventory grid onto the small test target.
            testPanelBox={10,-260,282,364};
            device->SetTexture(0,inventory);{GameSkinDraw draw(device,true,nullptr,4);}
            checkCounterStroke(device);
            testPanelTexture=nullptr;
            SkinImage overlay{256,256,std::vector<std::uint32_t>(256*256,0xff990044)};
            for(unsigned y=0;y<16;++y)
                std::copy_n(tiles[0].pixels.data()+y*16,16,overlay.pixels.data()+y*256);
            auto* unthemed=upload(device,overlay,256,256,D3DFMT_A4R4G4B4);
            device->SetTexture(0,unthemed);
            {GameSkinDraw top(device,true,bounds,3,sizeof(Vertex));}
            device->SetTexture(0,glyphs);
            {GameSkinDraw text(device,true);IDirect3DPixelShader9* shader=nullptr;
             assert(SUCCEEDED(device->GetPixelShader(&shader)) && !shader);}
            device->SetTexture(0,inventory);glyphs->Release();unthemed->Release();
            device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            {
                renderer.select(GameSkin::Original);
                GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=inventory);
                const auto atlas=GameSkinRenderer::readImage(packs/"original/wndinventory3d.tga");
                const auto left=GameSkinRenderer::readImage(game/"Theme/Default/InvLeft.tga");
                const unsigned start=8+left.width,logo=start+(214-start-125)/2;
                for(unsigned v=0;v<176;++v)for(unsigned u=0;u<125;++u)
                    assert((pixelAt(themed,logo+u,56+v)&0xffffffu)==(atlas.pixels[(55+v)*atlas.width+55+u]&0xffffffu));
                if(!captures.empty())saveSkinTexture(themed,w,h,captures/"original-inventory.png");themed->Release();
            }
            device->SetTexture(0,nullptr);inventory->Release();
        }
    }
    for(bool leftButton:{false,true}) {
        SkinImage chat{512,256,std::vector<std::uint32_t>(512*256,0)};
        for(unsigned x=0;x<464;) {
            const auto name=x==0 ? (leftButton?"WndChatEdit00_1.tga":"WndChatEdit00.tga"):x==432 ? "WndChatEdit02.tga":"WndChatEdit01.tga";
            const auto art=GameSkinRenderer::readImage(game/"Theme/Default"/name);assert(art.width);
            for(unsigned y=0;y<art.height;++y)std::copy_n(art.pixels.data()+y*art.width,art.width,chat.pixels.data()+(y+96)*512+x);
            x+=art.width;
        }
        auto* input=upload(device,chat,512,256,D3DFMT_A4R4G4B4);device->SetTexture(0,input);renderer.select(GameSkin::Gold);
        {
            GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=input);
            const auto field=GameSkinRenderer::readImage(packs/"gold/wndchatedit01.tga");
            const auto cap=GameSkinRenderer::readImage(packs/"gold/wndchatedit02.tga");
            if(field.width==8 && cap.width==16) {
                assert(pixelAt(themed,256,128)==field.pixels[32*8]);
                const auto chatFill=GameSkinRenderer::readImage(packs/"gold/wndtile307.tga");
                assert(pixelAt(themed,140,50)==chatFill.pixels[2*16+12]);
                const auto edge=GameSkinRenderer::readImage(packs/"gold/wndtile306.tga");
                assert(pixelAt(themed,4,50)==edge.pixels[2*16+4]); // the gold stroke
                assert(pixelAt(themed,2,50)==edge.pixels[2*16+2]);
                for(unsigned y=117;y<=136;++y)for(unsigned x=8;x<16;++x) {
                    const auto end=cap.pixels[(y-99)*16+15-x];
                    if(end>>24)assert(pixelAt(themed,x,y)==end && pixelAt(themed,463-x,y)==end);
                }
                // Text must fit above the bottom input edge; neither variant
                // may bake a second macro icon into that input rectangle.
                for(unsigned y=118;y<136;++y)for(unsigned x=16;x<128;++x)
                    assert(pixelAt(themed,x,y)==0xff000000u);
            }
            if(!captures.empty())saveSkinTexture(themed,464,143,captures/(leftButton?"gold-chat.png":"gold-chat-alt.png"));
            themed->Release();
        }
        device->SetTexture(0,nullptr);input->Release();
        if(leftButton) {
            checkChatInputLayers(device,chat,game,captures);
            checkChatInputLayers(device,chat,game,captures,true);
            if(std::filesystem::is_regular_file(packs/"gold/ftools-chatsend.tga"))checkChatInputLayers(device,chat,game,captures,true,true);
        }
    }
    if(std::filesystem::is_regular_file(packs/"gold/ftools-chatsend.tga"))for(unsigned width:{528u,640u}) {
        SkinImage chat{1024,256,std::vector<std::uint32_t>(1024*256,0)};
        for(unsigned x=0;x<width;) {
            const auto name=x==0 ? "WndChatEdit00.tga":x==width-32 ? "WndChatEdit02.tga":"WndChatEdit01.tga";
            const auto art=GameSkinRenderer::readImage(game/"Theme/Default"/name);assert(art.width);
            for(unsigned y=0;y<art.height;++y)std::copy_n(art.pixels.data()+y*art.width,art.width,chat.pixels.data()+(y+96)*1024+x);
            x+=art.width;
        }
        checkChatInputLayers(device,chat,game,captures,true,true,width);
    }
    // At 20 pixels there is no middle row in a ten-pixel edit frame.
    // This is the size of several search and message controls.
    SkinImage shortEdit{256,32,std::vector<std::uint32_t>(256*32)};
    for(unsigned row:{0u,2u})for(unsigned col=0;col<3;++col) {
        const auto tile=GameSkinRenderer::readImage(game/"Theme/Default"/("WndEditTile0"+std::to_string(row*3+col)+".tga"));
        assert(tile.width==8 && tile.height==10);
        const unsigned start=col==0 ? 0:col==1 ? 8:224,end=col==0 ? 8:col==1 ? 224:232;
        for(unsigned y=0;y<10;++y)for(unsigned x=start;x<end;++x)
            shortEdit.pixels[(row/2*10+y)*256+x]=tile.pixels[y*8+x%8];
    }
    auto* control=upload(device,shortEdit,256,32,D3DFMT_A4R4G4B4);
    device->SetTexture(0,control);renderer.select(GameSkin::Gold);
    {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=control);themed->Release();}
    device->SetTexture(0,nullptr);control->Release();
    for(const auto [width,queue]:{std::pair{800u,638u},std::pair{1024u,798u},std::pair{1280u,1054u}}) {
        const auto bar=GameSkinRenderer::readImage(game/"Theme/Default"/("WndTaskBar"+std::to_string(width)+".bmp"));
        auto* native=upload(device,bar);device->SetTexture(0,native);renderer.select(GameSkin::Gold);
        testPanelTexture=native;testPanelBox={30,40,float(30+width),88};
        {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=native);
         const auto atlas=GameSkinRenderer::readImage(packs/"gold/wndnewtaskbar.tga");
         if(atlas.width==544) {
             assert(pixelAt(themed,106,10)==atlas.pixels[33*544+35]);
             assert(pixelAt(themed,137,41)==atlas.pixels[67*544+68]);
             // The action-arrow mark is not a sixth action slot.
             if(std::filesystem::exists(packs/"gold/slot03.tga"))assert(pixelAt(themed,queue-14,11)==pixelAt(themed,queue-4,11));
             else assert(pixelAt(themed,queue-14,11)==skinLegacySurface(bar.pixels[11*bar.width+queue-14],GameSkin::Gold));
             for(unsigned slot=0;slot<5;++slot)assert(pixelAt(themed,queue+slot*28,10)==atlas.pixels[33*544+35]);
         }
         if(!captures.empty())saveSkinTexture(themed,bar.width,bar.height,captures/("gold-taskbar-"+std::to_string(width)+".png"));themed->Release();}
        if(std::filesystem::exists(packs/"gold/slot03.tga")) {
            auto* button=upload(device,SkinImage{32,32,std::vector<std::uint32_t>(1024,0xff4488cc)});testActionButton=button;
            device->SetTexture(0,button);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);
            {GameSkinDraw draw(device,true);auto* themed=binding(device);assert(themed!=button);
             assert(pixelAt(themed,0,0)==0 && pixelAt(themed,16,16)!=0xff4488cc);
             if(!captures.empty())saveSkinTexture(themed,32,32,captures/"gold-action-button.png");themed->Release();}
            auto* restored=binding(device);assert(restored==button);restored->Release();testActionButton=nullptr;
            {GameSkinDraw draw(device,true);auto* other=binding(device);assert(other==button);other->Release();}
            device->SetTexture(0,nullptr);button->Release();
        }
        const SkinImage icon{32,32,std::vector<std::uint32_t>(32*32,0xff55aa33)};
        auto* skill=upload(device,icon);device->SetTexture(0,skill);
        struct Vertex {float x,y,z,rhw;DWORD color;float u,v;};
        const Vertex points[]={{99.5f,49.5f,0,1,0xffffffff,0,0},{131.5f,49.5f,0,1,0xffffffff,1,0},
            {99.5f,81.5f,0,1,0xffffffff,0,1},{131.5f,81.5f,0,1,0xffffffff,1,1}};
        device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1);testAction=true;testActionPoint={100,50};
        {GameSkinDraw draw(device,true,points,4,sizeof(Vertex));
         const auto* fitted=static_cast<const Vertex*>(draw.vertices(points));assert(fitted!=points);
         assert(fitted[0].x==100.5f && fitted[0].y==50.5f && fitted[3].x==126.5f && fitted[3].y==76.5f);
         assert(fitted[3].u==points[3].u && fitted[3].v==points[3].v);}
        for(unsigned cell=0;cell<5;++cell) {
            auto shifted=std::to_array(points);for(auto& point:shifted)point.x+=cell*28;
            GameSkinDraw draw(device,true,shifted.data(),4,sizeof(Vertex));
            const auto* fitted=static_cast<const Vertex*>(draw.vertices(shifted.data()));assert(fitted!=shifted.data());
            assert(fitted[0].x==100.5f+cell*28 && fitted[3].x==126.5f+cell*28);
        }
        testActionPoint={70,50};
        {GameSkinDraw draw(device,true,points,4,sizeof(Vertex));assert(draw.vertices(points)==points);}
        testAction=false;device->SetTexture(0,nullptr);skill->Release();
        auto* item=upload(device,icon);device->SetTexture(0,item);
        for(unsigned slot=0;slot<3;++slot) {
            auto regular=std::to_array(points);
            for(auto& point:regular){point.x+=35+slot*32;}
            GameSkinDraw draw(device,true,regular.data(),4,sizeof(Vertex));
            const auto* fitted=static_cast<const Vertex*>(draw.vertices(regular.data()));assert(fitted!=regular.data());
            assert(fitted[0].x==137.5f+slot*32 && fitted[0].y==51.5f);
            assert(fitted[3].x-fitted[0].x==28 && fitted[3].y-fitted[0].y==28);
            assert(fitted[3].u==1 && fitted[3].v==1); // fit all texels; never crop the item
        }
        // Every quarter of the native cooldown follows the fitted icon, with
        // shared edges and unchanged UVs. Its separate white wash is scoped to
        // that icon only; arbitrary white UI rectangles must remain untouched.
        NativeSkinSurface wash{{199,51,231,83},0x78ffffff};
        assert(renderer.surfaceInk(wash) && wash.color==0);
        NativeSkinSurface elsewhere{{10,10,42,42},0x78ffffff};
        assert(!renderer.surfaceInk(elsewhere) && elsewhere.color==0x78ffffff);
        const auto mask=GameSkinRenderer::readImage(game/"Icon/Icon_CoolTime_000.tga");
        auto* cooldown=upload(device,mask);device->SetTexture(0,cooldown);
        for(unsigned row=0;row<2;++row)for(unsigned col=0;col<2;++col) {
            const float x=198.5f+col*16,y=50.5f+row*16;
            const Vertex quarter[]={{x,y,0,1,0xc8ffffff,0,0},{x+16.5f,y,0,1,0xc8ffffff,1,0},
                {x,y+16.5f,0,1,0xc8ffffff,0,1},{x+16.5f,y+16.5f,0,1,0xc8ffffff,1,1}};
            GameSkinDraw draw(device,true,quarter,4,sizeof(Vertex));
            const auto* fitted=static_cast<const Vertex*>(draw.vertices(quarter));assert(fitted!=quarter);
            assert(fitted[0].x==201.5f+col*14 && fitted[0].y==51.5f+row*14);
            assert(fitted[3].x==215.5f+col*14 && fitted[3].y==65.5f+row*14);
            assert(fitted[3].u==1 && fitted[3].v==1);
            auto* themed=binding(device);assert(pixelAt(themed,0,0)==0xa0000000);themed->Release();
        }
        cooldown->Release();
        auto* largeItem=upload(device,SkinImage{64,64,std::vector<std::uint32_t>(64*64,0xff225544)});
        device->SetTexture(0,largeItem);
        auto itemQuad=std::to_array(points);for(auto& point:itemQuad){point.x+=35;point.y+=2;}
        itemQuad[1].x-=1;itemQuad[3].x-=1;itemQuad[2].y-=1;itemQuad[3].y-=1;
        {GameSkinDraw draw(device,true,itemQuad.data(),4,sizeof(Vertex));
         const auto* fitted=static_cast<const Vertex*>(draw.vertices(itemQuad.data()));assert(fitted!=itemQuad.data());
         assert(fitted[0].x==137.5f && fitted[0].y==51.5f && fitted[3].x==165.5f && fitted[3].y==79.5f);}
        for(auto& point:itemQuad){point.u*=.125f;point.v*=.125f;}
        {GameSkinDraw draw(device,true,itemQuad.data(),4,sizeof(Vertex));assert(draw.vertices(itemQuad.data())==itemQuad.data());}
        largeItem->Release();
        device->SetTexture(0,nullptr);item->Release();testPanelTexture=nullptr;
        device->SetTexture(0,nullptr);native->Release();
    }
    active=nullptr;
    std::cout<<"Composed inventory, portal and vendor footprints match their full tile layouts; unrelated pixels reject replacement\n";
}
int main(int argc,char** argv) {
    assert(argc>=2);const auto root=std::filesystem::absolute(argv[1]);
    if(argc>=5)std::filesystem::create_directories(argv[4]);
    std::filesystem::create_directories(root/"Theme"/"Default");
    {
        std::array<std::uint32_t,32> header{};header[0]=0x20534444;header[1]=124;header[2]=8;
        header[3]=header[4]=32;header[5]=64;header[19]=32;header[20]=0x41;header[22]=16;
        header[23]=0x7c00;header[24]=0x3e0;header[25]=0x1f;header[26]=0x8000;
        std::array<std::uint16_t,1024> pixels{};pixels.fill(0xfc1f);pixels[0]=0xffff;pixels[1]=0x8000;
        const auto file=root/"dds-reader.dds";
        const auto write=[&](unsigned bytes){std::ofstream out(file,std::ios::binary);out.write(reinterpret_cast<const char*>(header.data()),128);out.write(reinterpret_cast<const char*>(pixels.data()),bytes);};
        write(2048);auto image=GameSkinRenderer::readImage(file);assert(image.width==32 && image.height==32);
        assert(image.pixels[0]==0xffffffff && image.pixels[1]==0xff000000 && image.pixels[2]==0x00ff00ff);
        write(2046);assert(GameSkinRenderer::readImage(file).pixels.empty());
        header[21]=0x31545844;write(2048);assert(GameSkinRenderer::readImage(file).pixels.empty());header[21]=0;
        header[4]=4096;write(2048);assert(GameSkinRenderer::readImage(file).pixels.empty());
        assert(skinMenuIcon("icon_applet.dds") && !skinMenuIcon("item_sword.dds") && !skinMenuIcon("skill_default.dds"));
    }
    assert(validGameSkin(99)==GameSkin::Homesickness && validGameSkin(-1)==GameSkin::Homesickness);
    for(auto skin:{GameSkin::Homesickness,GameSkin::Original,GameSkin::Gold,GameSkin::Mint}) {
        Settings s;s.language=Language::Russian;s.gameSkin=skin;s.damage.x=.37f;s.appearance.items[0]=123;
        assert(saveSettings(root/"settings.ini",s));const auto loaded=loadSettings(root/"settings.ini");
        assert(loaded.gameSkin==skin && loaded.language==s.language && loaded.damage.x==s.damage.x && loaded.appearance.items[0]==123);
        for(std::uint32_t pixel:{0x0075b9e8u,0x3375b9e8u,0xff75b9e8u,0xffffffffu,0xffff00ffu}) {
            const auto colored=skinPixel(pixel,skin);assert((colored>>24)==(pixel>>24));
            if(!(pixel>>24) || pixel==0xffff00ff || skin==GameSkin::Homesickness)assert(colored==pixel);
        }
    }
    {std::ofstream file(root/"invalid.ini");file<<"gameSkin=../gold\nlanguage=ru\n";}
    assert(loadSettings(root/"invalid.ini").gameSkin==GameSkin::Homesickness);
    assert(loadSettings(root/"missing.ini").gameSkin==GameSkin::Homesickness);
    assert(skinResource("WndTile01.TGA") && skinResource("ButtWndExit.tga"));
    for(const auto name:{"ButtStart.bmp","WndInventory.tga","WndInventory3D.tga","WndInventoryGarbage.dds","WndInventoryAlign.tga"})assert(skinResource(name));
    assert(skinResource("WndCharacter.tga"));
    for(const auto name:{"Item.dds","Map.tga","WndInventoryOther.dds","WndTileIcon.tga","Window01.bmp"})assert(!skinResource(name));
    assert((skinPixel(0x80281705,GameSkin::Mint)&0xff00ff00u)<0x80004000u);
    assert(skinLegacyButton(0xff3d72bcu,GameSkin::Gold)!=0xff3d72bcu);
    assert(skinLegacyButton(0xfffafafau,GameSkin::Mint)==0xfffafafau);
    assert(skinLegacyButton(0xffff00ffu,GameSkin::Mint)==0xffff00ffu);
    const SkinImage fixture{15,7,std::vector<std::uint32_t>(15*7,0xff75b9e8)};
    writeTga(root/"Theme/Default/WndTile00.tga",fixture);
    writeTga(root/"Theme/Default/HoriTaskBar.tga",{31,11,std::vector<std::uint32_t>(31*11,0xfffdfdfd)});
    const SkinImage menu{19,23,std::vector<std::uint32_t>(19*23,0xff446688)};
    writeTga(root/"Theme/Default/WndTaskMenu.tga",menu);
    writeTga(root/"Theme/Default/InvRight.tga",{19,13,std::vector<std::uint32_t>(19*13,0xffffffff)});
    SkinImage status{220,112,std::vector<std::uint32_t>(220*112,0xffffffff)};
    for(unsigned top:{30u,44u,58u,72u})for(unsigned y=top;y<top+4;++y)for(unsigned x=76;x<80;++x)status.pixels[y*220+x]=0xff007fff;
    writeTga(root/"Theme/Default/WndStatus2.tga",status);
    for(auto skin:{GameSkin::Original,GameSkin::Gold}) {
        const auto directory=root/"FTools-skins"/std::string(gameSkinKey(skin));std::filesystem::create_directories(directory);
        auto pixels=fixture;std::fill(pixels.pixels.begin(),pixels.pixels.end(),skin==GameSkin::Gold ? 0xb3000000u:0xffc28c70u);
        writeTga(directory/"wndtile00.tga",pixels);
        writeTga(directory/"wndtile07.tga",pixels);
        auto menuStyle=menu;std::fill(menuStyle.pixels.begin(),menuStyle.pixels.end(),0xb3000000);
        writeTga(directory/"wndtaskmenu.tga",menuStyle);
        auto atlas=status;std::fill(atlas.pixels.begin(),atlas.pixels.end(),0xb3000000);
        for(unsigned top:{30u,44u,58u,72u})for(unsigned y=top;y<top+4;++y)for(unsigned x=76;x<80;++x)atlas.pixels[y*220+x]=x==77 ? 0xcde1c77b:0xffd9bb67;
        writeTga(directory/"wndstatus2.tga",atlas);
    }
    SkinImage slot{31,23,std::vector<std::uint32_t>(31*23)};
    for(unsigned y=2;y<20;++y)for(unsigned x=3;x<21;++x)slot.pixels[y*31+x]=0xff14dc28;
    writeTga(root/"Theme/Default/InvBottom.tga",slot);
    for(auto skin:{GameSkin::Original,GameSkin::Gold})writeTga(root/"FTools-skins"/std::string(gameSkinKey(skin))/"invbottom.tga",slot);
    SkinImage equipment{47,238,std::vector<std::uint32_t>(47*238,0xffffffff)};
    equipment.pixels[0]=0;
    equipment.pixels[20*47+1]=equipment.pixels[20*47+14]=0xff9fc5e8;
    writeTga(root/"Theme/Default/InvLeft.tga",equipment);
    assert(GameSkinRenderer::readImage(root/"Theme/Default/WndTile00.tga").pixels==fixture.pixels);
    {std::ofstream file(root/"broken.tga",std::ios::binary);file<<"short";}
    assert(GameSkinRenderer::readImage(root/"broken.tga").pixels.empty());
    {GameSkinRenderer missing;missing.root(root,root/"missing-resources");missing.select(GameSkin::Gold);assert(!missing.wanted());missing.select(GameSkin::Original);assert(!missing.wanted());}
    const wchar_t* name=L"FTools.GameSkin.Test";WNDCLASSW wc{};wc.lpfnWndProc=DefWindowProcW;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=name;
    assert(RegisterClassW(&wc));const auto window=CreateWindowExW(0,name,L"",WS_POPUP,0,0,320,240,nullptr,nullptr,wc.hInstance,nullptr);assert(window);
    D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;pp.BackBufferWidth=320;pp.BackBufferHeight=240;
    auto* api=Direct3DCreate9(D3D_SDK_VERSION);assert(api);IDirect3DDevice9* device=nullptr;
    assert(SUCCEEDED(api->CreateDevice(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    if(argc==6 && std::string_view(argv[5])=="--composed-only") {
        Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;Gdiplus::GdiplusStartup(&token,&input,nullptr);
        checkComposedClientWindows(device,std::filesystem::absolute(argv[2]),argv[3],argv[4]);
        Gdiplus::GdiplusShutdown(token);device->Release();api->Release();DestroyWindow(window);return 0;
    }
    checkHotkeyText(device,root);checkHotkeyText(device,root,true);
    checkGoldText(device,root);
    checkGoldText(device,root,GameSkin::Mint,true);
    checkGoldText(device,root,GameSkin::Gold,false,true);
    checkOriginalLabels(device,root);checkCaptionCoverage(device,root);
    checkSpriteGeometry(device,root);
    checkEquipmentStyle(device,root);
    checkSurfaceBlend(device,root);
    checkReplacementEviction(device,root);
    checkDevice(device,pp,root,false);
    if(argc>=3) {
        // Optional read-only check of the actual installed resources. No game
        // process or files are changed, and no assets enter the repository.
        GameSkinRenderer renderer;renderer.root(std::filesystem::path(argv[2]),argc>=4 ? std::filesystem::path(argv[3]):std::filesystem::path{});active=&renderer;
        unsigned count=0;std::map<std::string,SkinImage> goldResults;
        Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;Gdiplus::GdiplusStartup(&token,&input,nullptr);
        for(auto skin:{GameSkin::Original,GameSkin::Gold,GameSkin::Mint}) {
            if(argc<4 && skin!=GameSkin::Mint)continue;
            renderer.select(skin);
            unsigned checked=0,missing=0;
            for(const auto& entry:std::filesystem::directory_iterator(std::filesystem::path(argv[2])/"Theme/Default")) {
                if(!skinResource(entry.path().filename().string()))continue;
                const auto image=GameSkinRenderer::readImage(entry.path());
                if(image.pixels.empty())continue;
                std::string name=entry.path().filename().string();for(auto& c:name)if(c>='A' && c<='Z')c+=32;
                if(!skinUsesGoldLayout(skin) && (name=="wndnewcharacterwhite.tga" || name=="wndnewcharacter01.tga" || name=="wndchgelemitem.bmp" || name=="wndelemitemblank.tga" || name=="wndposttable.tga"))continue;
                auto expected=argc>=4 ? GameSkinRenderer::readImage(std::filesystem::path(argv[3])/(skin==GameSkin::Mint ? "gold":std::string(gameSkinKey(skin)))/name):SkinImage{};
                const bool hasPackArtwork=!expected.pixels.empty();
                if(fixedWindowArt(name) && (expected.width!=image.width || expected.height!=image.height)){++missing;continue;}
                if(expected.pixels.empty()) {
                    if(skin==GameSkin::Original && (name.starts_with("butt") || name=="wndinventorygarbage.dds" || name=="wndinventoryalign.tga")){++missing;continue;}
                    if(skin!=GameSkin::Mint)++missing;
                    expected=image;
                }
                auto* texture=upload(device,image);device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);device->SetTexture(0,texture);
                renderer.select(skin);
                struct Vertex {float x,y,z,rhw,u,v;};
                if(name=="wndmessagebox.tga" && skinUsesGoldLayout(skin)) {
                    testPanelTexture=texture;testPanelBox={24,40,280,184};
                    {GameSkinDraw fixed(device,true,nullptr,4);}
                    testPanelTexture=nullptr;
                    assert(renderer.textInk(device,60,90,0xff000000)!=0xff000000);
                    assert(renderer.textInk(device,20,90,0xff000000)==0xff000000);
                }
                const bool start=name=="buttstart.bmp";
                const Vertex button[]={{8,208,0,1,0,0},{72,208,0,1,1,0},{72,228,0,1,1,1}};
                if(start) {
                    // This shared bitmap also labels upgrade/recycle controls.
                    const Vertex elsewhere[]={{8,88,0,1,0,0},{72,88,0,1,1,0},{72,108,0,1,1,1}};
                    GameSkinDraw draw(device,true,elsewhere,3,sizeof(Vertex));
                    auto* bound=binding(device);assert((bound!=texture)==skinUsesGoldLayout(skin));
                    if(skin==GameSkin::Gold) {
                        assert((pixelAt(bound,5,8)>>16&255)>(pixelAt(bound,5,8)&255));
                        if(argc>=5)saveSkinTexture(bound,image.width,image.height,std::filesystem::path(argv[4])/"gold-upgrade-start.png");
                    }
                    bound->Release();
                }
                {
                    GameSkinDraw draw(device,true,start ? button:nullptr,start ? 3:0,start ? sizeof(Vertex):0);
                    auto* changed=binding(device);assert(changed!=texture);
                    if(skin==GameSkin::Gold)goldResults[name]=snapshot(changed);
                    if(skin==GameSkin::Gold && (name=="wndinventorygarbage.dds" || name=="wndinventoryalign.tga" ||
                       name=="buttmoney.tga" || name=="butitemmax.bmp" || name=="butitemplus.bmp" || name=="butitemminus.bmp")) {
                        const auto& pixels=goldResults.at(name).pixels;
                        if(name=="buttmoney.tga" && image.width==19 && image.height==20) {
                            const auto bag=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/"gold/registermoney.tga");
                            const bool useBag=bag.width==32 && bag.height==32 && std::any_of(bag.pixels.begin(),bag.pixels.end(),[](auto p){return p>>24;});
                            assert((pixels!=inventoryControlArt(name,image).pixels)==useBag);
                            if(useBag) {
                                assert(std::all_of(pixels.begin(),pixels.begin()+38,[](auto p){return !p;}));
                                assert(std::all_of(pixels.end()-38,pixels.end(),[](auto p){return !p;}));
                            }
                        }
                        if(name=="wndinventorygarbage.dds" || name=="wndinventoryalign.tga" || name=="buttmoney.tga") {
                            for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x) {
                                const auto p=pixels[y*image.width+x];
                                if(!(p>>24))assert(!p);
                                if(name=="wndinventorygarbage.dds" && (x<6 || x>=26 || y<5 || y>=27))assert(!p);
                                if(name=="wndinventoryalign.tga" && (x%26<3 || x%26>=23))assert(!p);
                            }
                        }
                        if(name=="butitemplus.bmp" || name=="butitemminus.bmp") {
                            for(unsigned frame=0;frame<3;++frame) {
                                const auto dark=[&](unsigned x,unsigned y){return (pixels[y*image.width+14*frame+x]>>16&255)<90;};
                                for(unsigned x=4;x<=8;++x)assert(dark(x,8));
                                assert(dark(6,6)==(name=="butitemplus.bmp"));
                            }
                        }
                        assert(std::count_if(pixels.begin(),pixels.end(),[](auto p){return (p>>24)>128 && (p>>16&255)>(p&255)+32;})>20);
                        if(argc>=5)saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/("gold-"+name+".png"));
                    }
                    if(skin==GameSkin::Mint) {
                        assert(goldResults.contains(name));
                        const auto purse=name=="buttmoney.tga" ? inventoryControlArt(name,image):SkinImage{};
                        const auto& reference=name=="buttmoney.tga" ? purse:goldResults.at(name);
                        const auto actual=snapshot(changed);
                        if(argc>=5 && name=="buttmoney.tga")saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/"mint-buttmoney.tga.png");
                        assert(reference.width==actual.width && reference.height==actual.height);
                        for(unsigned i=0;i<actual.pixels.size();++i)assert(actual.pixels[i]==skinMintPixel(reference.pixels[i]));
                    }
                    if(skin==GameSkin::Original && (name=="invleft.tga" || name=="invright.tga")) {
                        for(unsigned y=0;y<image.height;++y)for(unsigned edge=0;edge<4;++edge)
                            assert(pixelAt(changed,edge,y)==pixelAt(changed,image.width-1-edge,y));
                        if(argc>=5)saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/("original-"+name+".png"));
                    }
                    if(skin==GameSkin::Original && name.starts_with("wndtaskbar") && expected.width==image.width && expected.height==48) {
                        unsigned removed=0;
                        for(unsigned y=0;y<48;++y)for(unsigned x=0;x<image.width;++x) {
                            const auto actual=pixelAt(changed,x,y),before=expected.pixels[y*image.width+x];
                            if(actual!=before){assert(y<12);++removed;}
                        }
                        assert(removed>100 && removed<4000);
                        if(argc>=5)saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/("original-single-keys-"+name+".png"));
                    }
                    // Identical installed images can have several legacy names;
                    // the renderer deterministically uses the first matching one.
                    // Verify exact original/Gold pixels separately on unique
                    // status artwork; general coverage checks still require a match.
                    if(name=="wndtile07.tga" && firstPixel(changed)!=skinPixel(expected.pixels[0],skin)) {
                        std::cerr<<gameSkinKey(skin)<<" "<<name<<" actual="<<std::hex<<firstPixel(changed)<<" expected="<<skinPixel(expected.pixels[0],skin)<<std::dec<<"\n";
                        assert(false);
                    }
                    if(name=="buttchatwhisper.bmp" && argc>=4 && skin!=GameSkin::Original && image.width==276 && image.height==17) {
                        const auto icons=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/"gold/buttchatwhisper.tga");
                        if(icons.width==156 && icons.height==16) {
                            auto* button=static_cast<IDirect3DTexture9*>(changed);D3DLOCKED_RECT lock{};
                            assert(SUCCEEDED(button->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
                            for(unsigned y=0;y<17;++y)for(unsigned x=0;x<276;++x) {
                                const unsigned cell=x%46;
                                const auto expectedPixel=y<16 && cell>=10 && cell<36 ?
                                    (skin==GameSkin::Mint?skinMintPixel(icons.pixels[y*156+(x/46)*26+cell-10]):icons.pixels[y*156+(x/46)*26+cell-10]):0u;
                                const auto* row=static_cast<const unsigned char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch;
                                assert(std::memcmp(row+x*4,&expectedPixel,4)==0);
                            }
                            button->UnlockRect(0);
                        }
                    }
                    if(name=="buttchatfilter.bmp" && argc>=4 && skin==GameSkin::Gold && image.width==176 && image.height==16) {
                        const auto icons=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/"gold/buttchatfilter.tga");
                        if(icons.width==80 && icons.height==20)for(unsigned state=0;state<4;++state)
                            assert(pixelAt(changed,state*44+22,8)==icons.pixels[10*80+state*20+10]);
                    }
                    if(name=="buttstart.bmp" && skin==GameSkin::Original && hasPackArtwork && expected.width==image.width && expected.height==image.height) {
                        auto* button=static_cast<IDirect3DTexture9*>(changed);D3DLOCKED_RECT lock{};
                        assert(SUCCEEDED(button->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
                        for(unsigned y=0;y<expected.height;++y)
                            assert(std::memcmp(static_cast<const char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch,expected.pixels.data()+y*expected.width,expected.width*4)==0);
                        button->UnlockRect(0);
                    }
                    if(skin==GameSkin::Gold && name=="buttclose.tga" && std::filesystem::exists(std::filesystem::path(argv[3])/"gold/buttnormal00.tga")) {
                        const unsigned cell=image.width/4;unsigned glyph=0,shadow=0;
                        for(unsigned state=0;state<3;++state)for(unsigned y=4;y+4<image.height;++y)for(unsigned x=5;x+5<cell;++x) {
                            const auto original=image.pixels[y*image.width+state*cell+x];const auto actual=pixelAt(changed,state*cell+x,y);
                            if(original==0xffffffff){assert((actual&0xffffffu)==0x211c14);++glyph;}
                            if(original==0xff000000){assert((actual&0xffffffu)!=0xf6dda0);++shadow;}
                        }
                        assert(glyph>=30 && shadow>=3);
                    }
                    if(skin==GameSkin::Gold && ((name=="buttclose.tga" && !hasPackArtwork) || name=="buttstart.bmp")) {
                        unsigned lettering=0;
                        const unsigned cell=image.width/4;
                        for(unsigned y=4;y<17;++y)for(unsigned x=10;x<cell-9;++x) {
                            const auto pixel=image.pixels[y*image.width+x];
                            const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                            if(std::max({r,g,b})-std::min({r,g,b})<=8 &&
                               (name!="buttstart.bmp" || std::min({r,g,b})>=250 || std::max({r,g,b})<=5)) {
                                const auto actual=pixelAt(changed,x,y);
                                if(name=="buttstart.bmp") {
                                    for(unsigned shift:{0u,8u,16u})assert(std::abs(int((actual>>shift)&255)-int((pixel>>shift)&255))<=5);
                                } else if(argc<4 || !std::filesystem::exists(std::filesystem::path(argv[3])/"gold/buttnormal00.tga"))assert(actual==pixel);
                                else assert(((actual>>16)&255)>=(actual&255));
                                ++lettering;
                            }
                        }
                        assert(lettering>40);
                        if(argc>=5)saveSkinTexture(changed,cell,image.height,std::filesystem::path(argv[4])/(name=="buttstart.bmp"?"gold-start.png":"gold-close.png"));
                    }
                    if(skin==GameSkin::Gold && (name.starts_with("buttmessenger") || name=="buttclose.tga" || name=="buttnoticesupport.bmp" || name=="buttsend.bmp" || name.starts_with("wndnewcharacter") || name=="wndchgelemitem.bmp" || name=="wndelemitemblank.tga" || name=="wndposttable.tga") && argc>=5)
                        saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/(name+".png"));
                    if(argc>=5 && skin==GameSkin::Mint && (name=="invleft.tga" || name=="wndtaskmenu.tga" || name=="wndstatus2.tga" || name=="butitemmax.bmp"))saveSkinTexture(changed,image.width,image.height,std::filesystem::path(argv[4])/("mint-"+name+".png"));
                    if(skin==GameSkin::Gold && name=="wndposttable.tga") {
                        for(unsigned row=0;row<6;++row)for(unsigned x:{20u,120u}) {
                            const auto p=pixelAt(changed,x,row*40+20);
                            assert(std::max({p>>16&255,p>>8&255,p&255})<64);
                        }
                    }
                    if(skin==GameSkin::Gold && name=="wndbuttmacrochat.bmp") {
                        auto original=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/"gold/ftools-chatmacro.tga");
                        if(original.pixels.empty())original=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/"gold/wndbuttmacrochat.bmp");
                        const auto& expected=original.width==20 && original.height==16 ? original:image;
                        for(unsigned y=0;y<15;++y)for(unsigned x=0;x<20;++x)
                            assert(pixelAt(changed,x,y)==expected.pixels[y*20+x]);
                        if(argc>=5)saveSkinTexture(changed,20,15,std::filesystem::path(argv[4])/"gold-macro.png");
                    }
                    if(skin!=GameSkin::Mint && name=="invleft.tga") {
                        const auto atlas=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/gameSkinKey(skin)/"wndinventory3d.tga");
                        if(atlas.width==(skin==GameSkin::Gold?256u:240u)) {
                            const unsigned x=skin==GameSkin::Gold?12:8,y=skin==GameSkin::Gold?29:25;
                            assert(firstPixel(changed)==atlas.pixels[y*atlas.width+x]);
                        }
                    }
                    if(argc>=4 && skin!=GameSkin::Mint && name=="invbottom.tga" && image.width==152 && image.height==32) {
                        const bool gold=skin==GameSkin::Gold;
                        const auto atlas=GameSkinRenderer::readImage(std::filesystem::path(argv[3])/gameSkinKey(skin)/"wndinventory3d.tga");
                        if(atlas.width==(gold?256u:240u) && atlas.height==(gold?484u:464u)) {
                            auto* strip=static_cast<IDirect3DTexture9*>(changed);
                            D3DLOCKED_RECT lock{};
                            assert(SUCCEEDED(strip->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)));
                            for(unsigned y=0;y<32;++y) {
                                const auto* row=static_cast<const unsigned char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch;
                                for(unsigned x=0;x<32;++x)if(y<2 || y>=30 || x<2 || x>=30) {
                                    const unsigned origin=gold ? 63:57;
                                    const auto pixel=atlas.pixels[(231+y)*atlas.width+origin+x*(gold?32:30)/32];
                                    assert(std::memcmp(row+x*4,&pixel,4)==0);
                                }
                                for(unsigned slot=0;slot<4;++slot)for(unsigned x=0;x<30;++x) {
                                    const unsigned origin=gold ? 63+slot*33:57+slot*30;
                                    const auto pixel=atlas.pixels[(231+y)*atlas.width+origin+x*(gold?32:30)/30];
                                    assert(std::memcmp(row+(32+slot*30+x)*4,&pixel,4)==0);
                                }
                            }
                            strip->UnlockRect(0);
                            assert(pixelAt(changed,7,9)!=pixelAt(changed,16,9));
                        }
                    }
                    changed->Release();
                }
                device->SetTexture(0,nullptr);texture->Release();++count;++checked;
            }
            assert(checked>=1);std::cout<<gameSkinKey(skin)<<": "<<checked<<" local resources matched; "<<missing<<" without a counterpart\n";
        }
        Gdiplus::GdiplusShutdown(token);active=nullptr;
        std::cout<<count<<" local resource/theme combinations matched\n";
        if(argc>=4)checkClientD3dx(device,std::filesystem::absolute(argv[2]),argv[3]);
        if(argc>=4) {
            Gdiplus::GdiplusStartupInput input;ULONG_PTR iconToken=0;Gdiplus::GdiplusStartup(&iconToken,&input,nullptr);
            GameSkinRenderer icons;icons.root(argv[2],argv[3]);active=&icons;
            std::vector<std::string> names;
            for(const auto name:skinMenuIcons)if(std::string_view(name).starts_with("icon_hunter_") || std::string_view(name)=="icon_actionskill.dds")names.push_back(name);
            for(const auto name:{"icon_cooltime_000.dds","icon_cooltime_064.dds","icon_cooltime_127.tga"})names.push_back(name);
            for(const auto& name:names) {
                const auto native=GameSkinRenderer::readImage(std::filesystem::path(argv[2])/"Icon"/name);
                assert(!native.pixels.empty());auto* texture=upload(device,native);
                const bool empty=std::all_of(native.pixels.begin(),native.pixels.end(),[](auto p){return !(p>>24) || (p&0xffffffu)==0xff00ff;});
                device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);device->SetTexture(0,texture);icons.select(GameSkin::Gold);
                {GameSkinDraw draw(device,true);auto* themed=binding(device);
                 if(empty){assert(themed==texture);themed->Release();device->SetTexture(0,nullptr);texture->Release();continue;}
                 if(themed==texture)std::cerr<<"Extension unmatched: "<<name<<"\n";assert(themed!=texture);
                 unsigned warm=0;
                 for(unsigned y=0;y<native.height;++y)for(unsigned x=0;x<native.width;++x){const auto p=pixelAt(themed,x,y);
                     if((p>>24) && int(p>>16&255)>int(p&255)+15)++warm;
                     if(name.starts_with("icon_cooltime_") && (native.pixels[y*native.width+x]&0xffffffu)!=0xff00ff)assert(p==((native.pixels[y*native.width+x]>>24)*160/255)<<24);}
                 if(!name.starts_with("icon_cooltime_"))assert(warm>32);
                 if(argc>=5)saveSkinTexture(themed,native.width,native.height,std::filesystem::path(argv[4])/(name+".png"));
                 themed->Release();}
                icons.select(GameSkin::Original);{GameSkinDraw draw(device,true);auto* current=binding(device);assert(current==texture);current->Release();}
                device->SetTexture(0,nullptr);texture->Release();
            }
            active=nullptr;Gdiplus::GdiplusShutdown(iconToken);
        }
        if(argc>=4) {
            std::filesystem::path captures;
            if(argc>=5){captures=argv[4];std::filesystem::create_directories(captures);}
            Gdiplus::GdiplusStartup(&token,&input,nullptr);
            checkComposedClientWindows(device,std::filesystem::absolute(argv[2]),argv[3],captures);
            checkForegroundPanel(device,std::filesystem::absolute(argv[2]),argv[3]);
            checkForegroundPanel(device,std::filesystem::absolute(argv[2]),argv[3],true);
            if(argc>=6) {
                GameSkinRenderer observed;observed.root(std::filesystem::absolute(argv[2]),argv[3]);active=&observed;
                for(const auto& file:std::filesystem::directory_iterator(argv[5]))if(file.path().extension()==".tga") {
                    const auto image=GameSkinRenderer::readImage(file.path());
                    auto* original=upload(device,image,image.width,image.height,D3DFMT_A4R4G4B4);
                    device->SetFVF(D3DFVF_XYZRHW|D3DFVF_TEX1);device->SetTexture(0,original);observed.select(GameSkin::Gold);
                    {GameSkinDraw draw(device,true);auto* themed=binding(device);
                     std::cout<<file.path().filename()<<": "<<(themed!=original ? "matched":"UNMATCHED")<<'\n';
                     assert(themed!=original);
                     if(!captures.empty())saveSkinTexture(themed,image.width,image.height,captures/(file.path().stem().string()+".png"));
                     themed->Release();}
                    device->SetTexture(0,nullptr);original->Release();
                }
                active=nullptr;
            }
            Gdiplus::GdiplusShutdown(token);
        }
    }
    device->Release();api->Release();
    IDirect3D9Ex* ex=nullptr;assert(SUCCEEDED(Direct3DCreate9Ex(D3D_SDK_VERSION,&ex)));
    IDirect3DDevice9Ex* exDevice=nullptr;assert(SUCCEEDED(ex->CreateDeviceEx(0,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,nullptr,&exDevice)));
    exDevice->SetRenderState(D3DRS_ZENABLE,FALSE);exDevice->SetRenderState(D3DRS_LIGHTING,FALSE);exDevice->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE);
    exDevice->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE);exDevice->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA);exDevice->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA);
    checkSpriteGeometry(exDevice,root,true);
    checkDevice(exDevice,pp,root,true);exDevice->Release();ex->Release();DestroyWindow(window);UnregisterClassW(name,wc.hInstance);
    std::cout<<"Game appearance persistence, texture isolation, alpha, native sprite proportions, DX9/Ex, binding restoration and reset passed\n";
}
