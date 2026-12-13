#include "icons.hpp"
#include "generated/logo.hpp"
#include "dds.hpp"
#include "loot_feed.hpp"
#include <windows.h>
#include <shlwapi.h>
#include <gdiplus.h>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <vector>
namespace ftools {
namespace {
IDirect3DTexture9* texture(IDirect3DDevice9* device,unsigned width,unsigned height,const std::vector<uint32_t>& pixels) {
    if(!width || !height || width>2048 || height>2048 || pixels.size()!=width*height) return nullptr;
    IDirect3DTexture9* result=nullptr;
    if(FAILED(device->CreateTexture(width,height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&result,nullptr))) return nullptr;
    D3DLOCKED_RECT locked{};
    if(FAILED(result->LockRect(0,&locked,nullptr,0))) { result->Release(); return nullptr; }
    for(unsigned y=0;y<height;++y) std::memcpy(static_cast<char*>(locked.pBits)+y*locked.Pitch,pixels.data()+y*width,width*4);
    result->UnlockRect(0);
    return result;
}
IDirect3DTexture9* tga(IDirect3DDevice9* device,const std::filesystem::path& path,bool item=false,const RECT* crop=nullptr) {
    std::ifstream file(path,std::ios::binary);
    unsigned char header[18]{};
    if(!file.read(reinterpret_cast<char*>(header),18)) return nullptr;
    unsigned w=header[12]+256u*header[13],h=header[14]+256u*header[15];
    // Unsupported images use vector fallbacks, never arbitrary decoder paths.
    if(header[1]!=0 || header[2]!=2 || header[16]!=32 || !w || !h || w>512 || h>512) return nullptr;
    file.seekg(header[0],std::ios::cur);
    std::vector<uint32_t> source(w*h),pixels(w*h);
    if(!file.read(reinterpret_cast<char*>(source.data()),source.size()*4)) return nullptr;
    for(unsigned y=0;y<h;++y) for(unsigned x=0;x<w;++x) {
        unsigned sy=(header[17]&0x20) ? y : h-1-y;
        unsigned sx=(header[17]&0x10) ? w-1-x : x;
        pixels[y*w+x]=source[sy*w+sx];
    }
    if(crop) {
        if(crop->left<0 || crop->top<0 || crop->right<=crop->left || crop->bottom<=crop->top ||
           crop->right>static_cast<LONG>(w) || crop->bottom>static_cast<LONG>(h))return nullptr;
        const unsigned width=crop->right-crop->left,height=crop->bottom-crop->top;
        std::vector<uint32_t> mask(width*height);
        for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
            const auto pixel=pixels[(crop->top+y)*w+crop->left+x];
            const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
            // Keep the game's blue silhouette; discard its white fill and frame.
            const unsigned alpha=b>r+16 && b>g+2 ? pixel>>24:0;
            mask[y*width+x]=(alpha<<24)|0x00a3edd3;
        }
        return texture(device,width,height,mask);
    }
    if(item) cleanItemIcon(pixels,w,h);
    return texture(device,w,h,pixels);
}
IDirect3DTexture9* png(IDirect3DDevice9* device,const std::filesystem::path& path,bool item=false) {
    Gdiplus::Bitmap bitmap(path.c_str());
    if(bitmap.GetLastStatus()!=Gdiplus::Ok) return nullptr;
    auto w=bitmap.GetWidth(),h=bitmap.GetHeight();
    if(!w || !h || w>512 || h>512) return nullptr;
    Gdiplus::Rect rect(0,0,static_cast<INT>(w),static_cast<INT>(h));
    Gdiplus::BitmapData data{};
    if(bitmap.LockBits(&rect,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)!=Gdiplus::Ok) return nullptr;
    std::vector<uint32_t> pixels(w*h);
    for(unsigned y=0;y<h;++y) std::memcpy(pixels.data()+y*w,static_cast<char*>(data.Scan0)+static_cast<ptrdiff_t>(y)*data.Stride,w*4);
    bitmap.UnlockBits(&data);
    if(item) cleanItemIcon(pixels,w,h);
    return texture(device,w,h,pixels);
}
IDirect3DTexture9* dds(IDirect3DDevice9* device,const std::filesystem::path& path) {
    std::ifstream file(path,std::ios::binary|std::ios::ate);
    if(!file) return nullptr;
    const auto size=file.tellg();
    if(size<128 || size>2*1024*1024) return nullptr;
    std::vector<unsigned char> bytes(static_cast<size_t>(size));
    file.seekg(0); if(!file.read(reinterpret_cast<char*>(bytes.data()),size)) return nullptr;
    const auto image=decodeDds(bytes);
    return image ? texture(device,image->width,image->height,image->pixels) : nullptr;
}
IDirect3DTexture9* embeddedLogo(IDirect3DDevice9* device) {
    auto* stream=SHCreateMemStream(LogoData,static_cast<UINT>(sizeof LogoData));
    if(!stream) return nullptr;
    IDirect3DTexture9* result=nullptr;
    {
        // Keep the stream alive until GDI+ has finished using the source image.
        Gdiplus::Bitmap source(stream);
        if(source.GetLastStatus()==Gdiplus::Ok && source.GetWidth()==3200 && source.GetHeight()==1000) {
            constexpr unsigned w=512,h=160;
            Gdiplus::Bitmap scaled(w,h,PixelFormat32bppARGB);
            Gdiplus::Status status;
            {
                Gdiplus::Graphics graphics(&scaled);
                graphics.SetCompositingMode(Gdiplus::CompositingModeSourceCopy);
                graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
                status=graphics.DrawImage(&source,0,0,w,h);
            }
            Gdiplus::Rect rect(0,0,w,h); Gdiplus::BitmapData data{};
            if(status==Gdiplus::Ok && scaled.LockBits(&rect,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)==Gdiplus::Ok) {
                std::vector<uint32_t> pixels(w*h);
                for(unsigned y=0;y<h;++y) std::memcpy(pixels.data()+y*w,static_cast<char*>(data.Scan0)+static_cast<ptrdiff_t>(y)*data.Stride,w*4);
                scaled.UnlockBits(&data);
                result=texture(device,w,h,pixels);
            }
        }
    }
    stream->Release();
    return result;
}
}
void Icons::load(IDirect3DDevice9* device,const std::filesystem::path& root) {
    device_=device; root_=root;
    if(!root.empty()) {
        penya=tga(device,root/L"Theme"/L"Default"/L"ButtMoney.tga");
        lootPenya=dds(device,root/L"Item"/L"itm_GolGolSeed.dds");
    }
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok) {
        logo=embeddedLogo(device);
        if(!root.empty()) perin=png(device,root/L"Item"/L"Itm_SysSysScrPerin.png");
        Gdiplus::GdiplusShutdown(token);
    }
}
IDirect3DTexture9* Icons::item(std::string_view filename) {
    if(!device_ || root_.empty() || !safeItemIcon(filename)) return nullptr;
    std::string key(filename);
    for(auto& c:key) if(c>='A' && c<='Z') c=static_cast<char>(c-'A'+'a');
    auto found=items_.find(key);
    if(found==items_.end()) {
        if(items_.size()>=ItemCacheCapacity) {
            const auto oldest=std::min_element(items_.begin(),items_.end(),[](const auto& a,const auto& b) {
                return a.second.lastUsed<b.second.lastUsed;
            });
            if(oldest->second.lastUsed==frame_) return nullptr;
            if(oldest->second.image) oldest->second.image->Release();
            items_.erase(oldest);
        }
        found=items_.try_emplace(std::move(key)).first;
    }
    auto& entry=found->second;
    entry.lastUsed=frame_;
    if(entry.image) return entry.image;
    const auto time=GetTickCount64();
    if(time<entry.retryAfter) return nullptr;
    entry.retryAfter=time+1000;
    const auto path=root_/L"Item"/std::wstring(filename.begin(),filename.end());
    IDirect3DTexture9* result=nullptr;
    if(found->first.ends_with(".dds")) result=dds(device_,path);
    else if(found->first.ends_with(".tga")) result=tga(device_,path,true);
    else {
        Gdiplus::GdiplusStartupInput input; ULONG_PTR token=0;
        if(Gdiplus::GdiplusStartup(&token,&input,nullptr)==Gdiplus::Ok) {
            result=png(device_,path,true); Gdiplus::GdiplusShutdown(token);
        }
    }
    entry.image=result; return result;
}
IDirect3DTexture9* Icons::appearanceSlot(unsigned slot) {
    if(!device_ || root_.empty() || slot>=appearance_.size())return nullptr;
    if(appearanceLoaded_[slot])return appearance_[slot];
    appearanceLoaded_[slot]=true;
    if(slot==2) {
        for(const auto* name:{L"Itm_CashDarkWings.dds",L"Itm_ShineBlueWings.dds",L"Itm_PhoenixBigwings.dds"}) {
            std::ifstream file(root_/L"Item"/name,std::ios::binary|std::ios::ate);if(!file)continue;
            const auto size=file.tellg();if(size<128 || size>2*1024*1024)continue;
            std::vector<unsigned char> bytes(static_cast<std::size_t>(size));file.seekg(0);
            if(!file.read(reinterpret_cast<char*>(bytes.data()),size))continue;
            auto image=decodeDds(bytes);if(!image)continue;
            for(auto& pixel:image->pixels)pixel=(pixel&0xff000000)|0x00a3edd3;
            appearance_[slot]=texture(device_,image->width,image->height,image->pixels);break;
        }
    } else {
        const bool left=slot<2 || slot==7;
        const int row=slot==7 ? 0:slot<2 ? static_cast<int>(slot)+3:static_cast<int>(slot)-3;
        const RECT crop{5,5+row*48,41,42+row*48};
        appearance_[slot]=tga(device_,root_/L"Theme"/L"Default"/(left ? L"InvLeft.tga":L"InvRight.tga"),false,&crop);
    }
    return appearance_[slot];
}
IDirect3DTexture9* Icons::monster(const MonsterIcon& icon) {
    if(!device_ || root_.empty() || icon.file.empty() || icon.file.size()>96 ||
       icon.file.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")!=std::string::npos ||
       icon.file.find("..")!=std::string::npos || !icon.width || !icon.height || icon.width>128 || icon.height>128 ||
       icon.x>2048 || icon.y>2048)return nullptr;
    const auto key="monster/"+icon.file+"/"+std::to_string(icon.x)+"/"+std::to_string(icon.y)+"/"+
        std::to_string(icon.width)+"/"+std::to_string(icon.height);
    auto found=items_.find(key);
    if(found==items_.end()) {
        if(items_.size()>=ItemCacheCapacity) {
            const auto oldest=std::min_element(items_.begin(),items_.end(),[](const auto& a,const auto& b){return a.second.lastUsed<b.second.lastUsed;});
            if(oldest->second.lastUsed==frame_)return nullptr;
            if(oldest->second.image)oldest->second.image->Release();items_.erase(oldest);
        }
        found=items_.try_emplace(key).first;
    }
    auto& entry=found->second;entry.lastUsed=frame_;if(entry.image)return entry.image;
    const auto now=GetTickCount64();if(now<entry.retryAfter)return nullptr;entry.retryAfter=now+1000;
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return nullptr;
    {
        Gdiplus::Bitmap bitmap((root_/L"Theme"/L"Default"/icon.file).c_str());
        if(bitmap.GetLastStatus()==Gdiplus::Ok && bitmap.GetWidth()<=2048 && bitmap.GetHeight()<=2048 &&
           icon.x+icon.width<=bitmap.GetWidth() && icon.y+icon.height<=bitmap.GetHeight()) {
            Gdiplus::Rect crop(icon.x,icon.y,icon.width,icon.height);Gdiplus::BitmapData data{};
            if(bitmap.LockBits(&crop,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)==Gdiplus::Ok) {
                std::vector<std::uint32_t> pixels(icon.width*icon.height);
                for(unsigned y=0;y<icon.height;++y)for(unsigned x=0;x<icon.width;++x) {
                    std::uint32_t pixel=0;std::memcpy(&pixel,static_cast<char*>(data.Scan0)+static_cast<ptrdiff_t>(y)*data.Stride+x*4,4);
                    pixels[y*icon.width+x]=(pixel&0xffffff)==0xff00ff ? 0:pixel;
                }
                bitmap.UnlockBits(&data);entry.image=texture(device_,icon.width,icon.height,pixels);
            }
        }
    }
    Gdiplus::GdiplusShutdown(token);return entry.image;
}
Icons::~Icons() {
    for(auto* image:appearance_)if(image)image->Release();
    for(auto& [name,entry]:items_) if(entry.image) entry.image->Release();
    if(penya) penya->Release();
    if(perin) perin->Release();
    if(lootPenya) lootPenya->Release();
    if(logo) logo->Release();
}
}
