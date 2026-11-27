#include "icons.hpp"
#include <windows.h>
#include <cassert>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>
namespace {
void writeIcon(const std::filesystem::path& path){
    std::vector<unsigned char> bytes(132);
    const auto put=[&](std::size_t at,std::uint32_t v){std::memcpy(bytes.data()+at,&v,4);};
    put(0,0x20534444);put(4,124);put(8,0x100f);put(12,1);put(16,1);put(20,4);
    put(76,32);put(80,0x41);put(88,32);put(92,0xff0000);put(96,0xff00);put(100,0xff);put(104,0xff000000);put(108,0x1000);put(128,0xff123456);
    std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());assert(file);
}
void verify(IDirect3DTexture9* image){
    assert(image);D3DSURFACE_DESC desc{};assert(SUCCEEDED(image->GetLevelDesc(0,&desc))&&desc.Width==1&&desc.Height==1);
    D3DLOCKED_RECT data{};assert(SUCCEEDED(image->LockRect(0,&data,nullptr,D3DLOCK_READONLY)));
    std::uint32_t pixel=0;std::memcpy(&pixel,data.pBits,4);assert(pixel==0xff123456);assert(SUCCEEDED(image->UnlockRect(0)));
}
void writeInventory(const std::filesystem::path& path){
    constexpr unsigned w=47,h=240;std::vector<unsigned char> bytes(18+w*h*4,255);
    std::fill_n(bytes.data(),18,0);bytes[2]=2;bytes[12]=w;bytes[14]=h;bytes[16]=32;bytes[17]=0x28;
    for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
        const std::uint32_t pixel=x>=12 && x<28 && y%48>=12 && y%48<28 ? 0xff99cceeu:0xffffffffu;
        std::memcpy(bytes.data()+18+(y*w+x)*4,&pixel,4);
    }
    std::ofstream file(path,std::ios::binary);file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());assert(file);
}
void verifySlot(IDirect3DTexture9* image,bool wing){
    assert(image);D3DSURFACE_DESC desc{};assert(SUCCEEDED(image->GetLevelDesc(0,&desc)));
    assert(desc.Width==(wing ? 1u:36u) && desc.Height==(wing ? 1u:37u));
    D3DLOCKED_RECT data{};assert(SUCCEEDED(image->LockRect(0,&data,nullptr,D3DLOCK_READONLY)));
    const auto first=*static_cast<const std::uint32_t*>(data.pBits);assert(first==(wing ? 0xffa3edd3u:0x00a3edd3u));
    if(!wing){std::uint32_t inside=0;std::memcpy(&inside,static_cast<const char*>(data.pBits)+12*data.Pitch+12*4,4);assert(inside==0xffa3edd3);}
    image->UnlockRect(0);
}
}
int main(int argc,char** argv){
    assert(argc==2);const auto root=std::filesystem::absolute(argv[1]);std::filesystem::create_directories(root/"Item");
    std::filesystem::create_directories(root/"Theme"/"Default");
    writeInventory(root/"Theme"/"Default"/"InvLeft.tga");writeInventory(root/"Theme"/"Default"/"InvRight.tga");writeIcon(root/"Item"/"Itm_CashDarkWings.dds");
    const auto retry=root/"Item"/"retry.dds";std::filesystem::remove(retry);
    WNDCLASSW cls{};cls.lpfnWndProc=DefWindowProcW;cls.hInstance=GetModuleHandleW(nullptr);cls.lpszClassName=L"FTools.Icon.Cache.Test";assert(RegisterClassW(&cls));
    const auto window=CreateWindowExW(0,cls.lpszClassName,L"",WS_POPUP,0,0,64,64,nullptr,nullptr,cls.hInstance,nullptr);assert(window);
    auto* api=Direct3DCreate9(D3D_SDK_VERSION);assert(api);IDirect3DDevice9* device=nullptr;D3DPRESENT_PARAMETERS pp{};pp.Windowed=TRUE;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.hDeviceWindow=window;
    assert(SUCCEEDED(api->CreateDevice(D3DADAPTER_DEFAULT,D3DDEVTYPE_HAL,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device)));
    {
        writeIcon(root/"Item"/"itm_GolGolSeed.dds");
        ftools::Icons icons;icons.load(device,root);
        verify(icons.lootPenya);
        for(unsigned slot=0;slot<7;++slot){auto* image=icons.appearanceSlot(slot);verifySlot(image,slot==2);assert(icons.appearanceSlot(slot)==image);}
        assert(!icons.appearanceSlot(7));
        assert(!icons.item("retry.dds"));writeIcon(retry);assert(!icons.item("retry.dds"));
        Sleep(1100);auto* retried=icons.item("retry.dds");verify(retried);assert(icons.item("RETRY.DDS")==retried);
        for(std::size_t i=1;i<ftools::ItemCacheCapacity;i++){
            const auto name="item-"+std::to_string(i)+".dds";writeIcon(root/"Item"/name);auto* image=icons.item(name);verify(image);assert(icons.item(name)==image);
        }
        writeIcon(root/"Item"/"new-loot.dds");
        assert(!icons.item("new-loot.dds")); // This frame still owns every image.
        verify(retried);
        icons.beginFrame();
        assert(icons.item("retry.dds")==retried);
        verify(icons.item("new-loot.dds"));
        verify(retried);
        verify(icons.lootPenya);
        assert(!icons.item("../retry.dds"));
    }
    device->Release();api->Release();DestroyWindow(window);UnregisterClassW(cls.lpszClassName,cls.hInstance);
    std::cout<<"Bounded item texture recycling, frame-safe handles, separate currency, native pixel uploads, case reuse, retries and invalid paths passed\n";
}
