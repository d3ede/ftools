#pragma once
#include "game_skin.hpp"
#include "game_skin_inventory_controls.hpp"
#include "game_skin_host.hpp"
#include "item_slot_draw.hpp"
#include <d3dcompiler.h>
#include <d3d9.h>
#include <gdiplus.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>

namespace ftools {
class GameSkinRenderer {
    std::filesystem::path root_,styleRoot_;
    std::filesystem::path tracePath_;
    struct Source {std::string name;SkinImage image,style;bool nativeGold=false;};
    enum class LabelScope { None, Window, TitleOnly };
    struct Replacement {
        IDirect3DTexture9* texture=nullptr;
        bool cooldown=false;
        bool dark=false,window=false,surface=false,taskbarButton=false,inventory=false,taskbar=false;
        LabelScope labels=LabelScope::None;
        bool lightControl=false;
        std::size_t bytes=0;
        std::uint64_t used=0,version=0;
        unsigned usedWidth=0,usedHeight=0;
        std::vector<unsigned> regularSlots;
        unsigned layoutWidth=0;
    };
    struct NativeVariant {const Source* source;D3DFORMAT format;unsigned width,height;SkinImage image;};
    struct TileSet {std::array<const Source*,12> pieces{};unsigned columns=0,rows=0,width=0,height=0;};
    std::vector<Source> sources_;
    std::vector<Replacement> replacements_;
    std::vector<NativeVariant> nativeVariants_;
    std::array<TileSet,5> panels_{};
    SkinImage inventoryAtlas_;
    SkinImage goldTaskbar_;
    SkinImage goldAction_;
    SkinImage goldButton_;
    SkinImage goldStartCaption_;
    IDirect3DTexture9* startCaptionTexture_=nullptr;
    unsigned startCaptionWidth_=0,startCaptionHeight_=0;
    IDirect3DTexture9* actionTexture_=nullptr;
    std::uint32_t tooltipFill_=0,tooltipEdge_=0;
    std::array<float,4> tooltipRegion_{};
    std::array<float,4> progressFill_{};
    std::array<int,2> bonusHeading_{};
    std::array<float,4> messageRegion_{};
    IDirect3DPixelShader9* textShader_=nullptr;
    bool shaderAttempted_=false;
    IDirect3DPixelShader9* surfaceShader_=nullptr;
    bool surfaceAttempted_=false;
    std::array<std::array<float,4>,32> darkRegions_{};
    unsigned regionCount_=0;
    bool lastDark_=false;
    bool lastWindow_=false;
    bool lastStockWindow_=false,lastInventory_=false;
    LabelScope lastLabels_=LabelScope::None;
    bool actionBarDraw_=false,lastCooldown_=false;
    std::array<float,4> cooldownSource_{},cooldownTarget_{};
    std::vector<std::array<float,4>> regularSlotBoxes_;
    std::array<std::array<float,4>,32> lightRegions_{};
    unsigned lightRegionCount_=0;
    bool lastLightControl_=false;
    struct TextRoot {IDirect3DBaseTexture9* texture=nullptr;unsigned index=0;std::uint64_t version=0;};
    std::array<TextRoot,32> textRoots_{};
    unsigned textRootCount_=0;
    std::array<float,4> pennyRegion_{};
    NativeItemGrids itemGrids_{};
    std::array<float,4> labelRegion_{};
    // Vendor and vendor preview share ten rows of icons in two columns.
    // Keep the native counter strokes, but leave the price and item name
    // beside each icon on the normal dark-panel contrast path.
    std::array<float,4> vendorIcons() const noexcept {
        const auto& b=labelRegion_;
        if(std::abs(b[2]-b[0]-448)>4 || std::abs(b[3]-b[1]-464)>4)return {};
        return {b[0]+16,b[1]+84,b[0]+56,b[3]-8};
    }
    GameSkin baseSkin_=GameSkin::Homesickness;
    bool mint_=false;
    std::uint32_t themePixel(std::uint32_t pixel) const {return mint_ ? skinMintPixel(pixel):pixel;}
    bool loaded_=false;
    bool nativeChatSend_=false;
    std::uint64_t generation_=0;
    unsigned probes_=0,fontProbes_=0;
    unsigned panelProbes_=0;
    unsigned controlProbes_=0;
    unsigned nativeProbes_=0;
    unsigned traceLines_=0,frameCaptures_=0;
    std::array<std::uint64_t,128> textTraceKeys_{};
    unsigned textTraceCount_=0;
    std::size_t replacementBytes_=0;
    std::size_t nativeVariantBytes_=0;
    std::uint64_t useClock_=0;
    struct Tag {std::uintptr_t owner;std::uint64_t generation;unsigned index;std::uint64_t version;bool stockWindow=false;};
    static constexpr GUID TagKey={0x97e894bd,0x262b,0x40b8,{0xab,0x31,0x76,0xbe,0x95,0xb7,0x83,0x25}};
    static unsigned power2(unsigned value){unsigned out=1;while(out<value)out*=2;return out;}
    void traceTexture(const D3DSURFACE_DESC& desc,const SkinImage& image,std::string_view result,bool stockWindow=false) noexcept {
        if(tracePath_.empty() || desc.Width<32 || desc.Height<20)return;
        try {
            if(traceLines_<128) {
                std::ofstream out(tracePath_,++traceLines_==1 ? std::ios::trunc:std::ios::app);
                out<<gameSkinKey(mint_ ? GameSkin::Mint:baseSkin_)<<' '<<result<<' '<<desc.Width<<'x'<<desc.Height<<" fmt="<<int(desc.Format)
                   <<" usage="<<desc.Usage<<" pool="<<int(desc.Pool);
                if(!image.pixels.empty()) {
                    out<<" samples="<<std::hex;
                    for(unsigned y:{0u,2u,8u,image.height/2,image.height-1})
                        for(unsigned x:{0u,2u,8u,image.width/2,image.width-1})out<<image.pixels[y*image.width+x]<<',';
                }
                out<<'\n';
            }
            // Opt-in captures of recognizable window textures. Never read a
            // framebuffer or dump arbitrary textures.
            if(result!="unmatched" || desc.Format!=D3DFMT_A4R4G4B4 || image.pixels.empty())return;
            const auto& pixels=image.pixels;
            const bool chat=desc.Width==512 && desc.Height==256 && pixels[0]==0 && pixels[128*512]==0xdd3399dd && pixels[128*512+2]==0xddccddee;
            if(stockWindow || chat) {
                if(frameCaptures_>=8)return;
                const auto name="unmatched-window-"+std::to_string(++frameCaptures_)+".tga";
                std::ofstream sample(tracePath_.parent_path()/name,std::ios::binary);
                const std::array<unsigned char,18> header{0,0,2,0,0,0,0,0,0,0,0,0,
                    static_cast<unsigned char>(desc.Width),static_cast<unsigned char>(desc.Width>>8),
                    static_cast<unsigned char>(desc.Height),static_cast<unsigned char>(desc.Height>>8),32,0x28};
                sample.write(reinterpret_cast<const char*>(header.data()),header.size());
                sample.write(reinterpret_cast<const char*>(pixels.data()),pixels.size()*sizeof(pixels[0]));
            }
        } catch(...) {}
    }
    unsigned reserveReplacement(std::size_t bytes) {
        constexpr std::size_t budget=24*1024*1024;
        while(true) {
            if(replacementBytes_+bytes<=budget) {
                for(unsigned i=0;i<replacements_.size();++i)if(!replacements_[i].texture)return i;
                if(replacements_.size()<192){replacements_.emplace_back();return static_cast<unsigned>(replacements_.size()-1);}
            }
            unsigned oldest=0;
            for(unsigned i=0;i<replacements_.size();++i)if(replacements_[i].texture &&
               (!replacements_[oldest].texture || replacements_[i].used<replacements_[oldest].used))oldest=i;
            auto& replaced=replacements_[oldest];
            replacementBytes_-=replaced.bytes;replaced.texture->Release();replaced={};
        }
    }
    static bool dimensions(const SkinImage& source,unsigned w,unsigned h) {
        return (w==source.width || w==power2(source.width)) && (h==source.height || h==power2(source.height));
    }
    void loadPanels() {
        panels_={};
        constexpr std::array bases{"wndtile00","wndtile200","wndtile300","wndedittile00","wndedittile200"};
        for(unsigned i=0;i<bases.size();++i) {
            auto& panel=panels_[i];
            panel.columns=3;panel.rows=i<3 ? 4:3;
            for(unsigned tile=0;tile<panel.columns*panel.rows;++tile) {
                auto name=std::string(bases[i]);name.resize(name.size()-2);
                if(tile<10)name+='0';name+=std::to_string(tile);name+=".tga";
                const auto found=std::find_if(sources_.begin(),sources_.end(),[&](const Source& source){return source.name==name;});
                if(found==sources_.end() || found->style.pixels.empty()){panel={};break;}
                if(!tile){panel.width=found->image.width;panel.height=found->image.height;}
                if(found->image.width!=panel.width || found->image.height!=panel.height) {panel={};break;}
                panel.pieces[tile]=&*found;
            }
        }
    }
    static std::uint32_t panelPixel(const TileSet& panel,unsigned x,unsigned y,unsigned w,unsigned h,bool themed,bool title=true) {
        const auto tw=panel.width,th=panel.height;
        const unsigned col=x<tw ? 0:x>=w-tw ? 2:1;
        const unsigned top=title ? panel.rows-2:1;
        const unsigned row=y<th*top ? y/th:y>=h-th ? panel.rows-1:panel.rows-2;
        const unsigned sx=col==2 ? x-(w-tw):x%tw,sy=row==panel.rows-1 ? y-(h-th):y%th;
        const auto& piece=*panel.pieces[row*3+col];
        const auto& image=themed ? piece.style:piece.image;
        return image.pixels[std::size_t(sy)*image.height/th*image.width+std::size_t(sx)*image.width/tw];
    }
    bool hasPanels() const {
        return std::any_of(panels_.begin(),panels_.end(),[](const TileSet& panel){return panel.width!=0;});
    }
    struct Stamp {const Source* source;unsigned x,y;};
    bool stampMatches(const SkinImage& actual,const Source& source,unsigned x,unsigned y,unsigned tolerance) const {
        const auto& image=source.image;
        if(image.width>actual.width-x || image.height>actual.height-y)return false;
        const auto matchesPixel=[&](unsigned u,unsigned v){
            return close(actual.pixels[(y+v)*actual.width+x+u],image.pixels[v*image.width+u],tolerance);
        };
        for(unsigned v=1;v<image.height;v+=5)for(unsigned u=1;u<image.width;u+=7)
            if(!matchesPixel(u,v))return false;
        for(unsigned v=0;v<image.height;++v)for(unsigned u=0;u<image.width;++u)
            if(!matchesPixel(u,v))return false;
        return true;
    }
    static void applyStamp(SkinImage& target,const Stamp& stamp) {
        const auto& source=*stamp.source;
        for(unsigned y=0;y<source.image.height;++y)for(unsigned x=0;x<source.image.width;++x) {
            if((source.image.pixels[y*source.image.width+x]>>24)==0)continue;
            target.pixels[(stamp.y+y)*target.width+stamp.x+x]=scaledPixel(source.style,x,y,source.image.width,source.image.height,false);
        }
    }
    static void copyArt(SkinImage& target,unsigned x,unsigned y,unsigned w,unsigned h,
                        const SkinImage& source,unsigned sx,unsigned sy,unsigned sw,unsigned sh) {
        if(x+w>target.width || y+h>target.height || sx+sw>source.width || sy+sh>source.height)return;
        for(unsigned v=0;v<h;++v)for(unsigned u=0;u<w;++u)
            target.pixels[(v+y)*target.width+u+x]=source.pixels[(sy+v*sh/h)*source.width+sx+u*sw/w];
    }
    void fitWingsSlot(SkinImage& image,bool gold) const {
        constexpr unsigned size=32, atlasY=231;
        const unsigned atlasX=gold ? 63:57, atlasWidth=gold ? 32:30;
        // The extra Homesickness cell has no historical atlas entry. Keep
        // its original silhouette coverage and use the neighboring cell's rim.
        std::array<float,size*size> coverage{};
        for(unsigned y=3;y+3<size;++y)for(unsigned x=3;x+3<size;++x) {
            const auto pixel=image.pixels[y*image.width+x];
            const int blue=pixel&255,red=(pixel>>16)&255;
            coverage[y*size+x]=std::clamp((blue-red-12)/61.f,0.f,1.f)*(pixel>>24)/255.f;
        }
        copyArt(image,0,0,size,size,inventoryAtlas_,atlasX,atlasY,atlasWidth,size);
        for(unsigned y=2;y+2<size;++y) {
            const auto* row=inventoryAtlas_.pixels.data()+(atlasY+y)*inventoryAtlas_.width+atlasX;
            const auto left=row[2],right=row[atlasWidth-3];
            for(unsigned x=2;x+2<size;++x) {
                const auto m=coverage[y*size+x];
                const auto inner=std::min({coverage[y*size+x-1],coverage[y*size+x+1],
                                           coverage[(y-1)*size+x],coverage[(y+1)*size+x]});
                const auto base=skinMix(left,right,(x-2)/27.f);
                const auto ink=gold ? 0x7d745b:0xe9bca6;
                const float opacity=gold ? .15f*m+.34f*(m-std::min(m,inner)):.55f*m;
                image.pixels[y*image.width+x]=(left&0xff000000u)|skinMix(base,ink,opacity);
            }
        }
    }
    bool inventoryArtwork(SkinImage& image,std::string_view name) const {
        if(inventoryAtlas_.pixels.empty())return false;
        const bool gold=baseSkin_==GameSkin::Gold;
        unsigned x=0,y=gold?29:25,w=0,h=gold?234:238;
        if(name=="invleft.tga" && image.width==47 && image.height==238){x=gold?12:8;w=gold?45:44;}
        if(name=="invright.tga" && image.width==45 && image.height==238){x=gold?199:181;w=gold?45:47;}
        if(name=="invtop.tga" && image.width==125 && image.height==24){x=gold?66:55;w=gold?128:125;h=24;}
        if(name=="invbottom.tga" && image.width==152 && image.height==32) {
            fitWingsSlot(image,gold);
            for(unsigned slot=0;slot<4;++slot)
                copyArt(image,32+slot*30,0,30,32,inventoryAtlas_,
                        gold ? 63+slot*33:57+slot*30,231,gold ? 32:30,32);
            return true;
        }
        if(!w)return false;
        copyArt(image,0,0,image.width,image.height,inventoryAtlas_,x,y,w,h);
        if(!gold && (name=="invleft.tga" || name=="invright.tga")) {
            // The classic full-window atlas intentionally leaves the inner
            // equipment edges open. Standalone Homesickness strips need closed
            // cells: mirror the atlas's own outer bevel, including its caps.
            const bool left=name=="invleft.tga";
            for(unsigned row=0;row<image.height;++row)for(unsigned edge=0;edge<4;++edge) {
                const auto from=left?edge:image.width-1-edge,to=left?image.width-1-edge:edge;
                image.pixels[row*image.width+to]=image.pixels[row*image.width+from];
            }
        }
        return true;
    }
    void paintInventoryMark(SkinImage& image,const std::vector<Stamp>& stamps) const {
        if(inventoryAtlas_.pixels.empty())return;
        const Stamp* left=nullptr;
        const Stamp* right=nullptr;
        for(const auto& stamp:stamps) {
            if(stamp.source->name=="invleft.tga")left=&stamp;
            if(stamp.source->name=="invright.tga")right=&stamp;
        }
        if(!left || !right || right->x<=left->x+50 || image.width<272)return;
        if(baseSkin_==GameSkin::Original) {
            // Preserve the actual pale logo and its scanline background as a
            // single piece. Subtracting a guessed paper color clipped the
            // lettering to white on alternating rows and erased its contrast.
            const unsigned start=left->x+left->source->image.width,gap=right->x-start;
            if(gap<125 || gap>180 || left->y+30+176>image.height)return;
            const unsigned margin=(gap-125)/2;
            for(unsigned v=0;v<176;++v)for(unsigned u=0;u<gap;++u) {
                const unsigned sx=u<margin?0:std::min(u-margin,124u);
                auto& pixel=image.pixels[(left->y+30+v)*image.width+start+u];
                pixel=(pixel&0xff000000u)|(inventoryAtlas_.pixels[(55+v)*inventoryAtlas_.width+55+sx]&0xffffffu);
            }
            return;
        }
        const auto x=left->x+left->source->image.width+6;
        const auto w=right->x-x-6;
        if(w<90 || w>180)return;
        const bool gold=baseSkin_==GameSkin::Gold;
        const unsigned sourceX=gold?65:55,sourceY=gold?57:55,sourceWidth=gold?130:125,height=134;
        for(unsigned v=0;v<height;++v) {
            const auto* row=inventoryAtlas_.pixels.data()+(sourceY+v)*inventoryAtlas_.width+sourceX;
            for(unsigned u=0;u<w;++u) {
                const unsigned sx=u*sourceWidth/w;
                const auto paper=skinMix(row[0],row[sourceWidth-1],float(sx)/(sourceWidth-1));
                const auto art=row[sx];
                auto& target=image.pixels[(left->y+33+v)*image.width+x+u];
                auto result=target&0xff000000u;
                const float taper=std::min(1.f,std::min({u,w-u-1,v,height-v-1})/12.f);
                for(unsigned shift:{0u,8u,16u}) {
                    const int delta=int((art>>shift)&255)-int((paper>>shift)&255);
                    const float contrast=gold ? 1.15f:1.75f;
                    const auto component=static_cast<int>((target>>shift)&255)+int(std::lround(delta*taper*contrast));
                    result|=static_cast<unsigned>(std::clamp(component,0,255))<<shift;
                }
                target=result;
            }
        }
    }
    SkinImage chatComposite(const SkinImage& actual,unsigned tolerance) const {
        if(actual.width<176 || actual.height<47)return {};
        const auto lookup=[&](std::string_view name)->const Source* {
            for(const auto& source:sources_)if(source.name==name && !source.style.pixels.empty())return &source;
            return nullptr;
        };
        const auto* middle=lookup("wndchatedit01.tga");
        const auto* right=lookup("wndchatedit02.tga");
        if(!middle || !right)return {};
        for(auto name:{"wndchatedit00.tga","wndchatedit00_1.tga"}) {
            const auto* left=lookup(name);
            if(!left)continue;
            for(unsigned y=0;y+left->image.height<=actual.height;++y) {
                if(!stampMatches(actual,*left,0,y,tolerance))continue;
                unsigned x=left->image.width;
                while(x<actual.width && !stampMatches(actual,*right,x,y,tolerance) && stampMatches(actual,*middle,x,y,tolerance))x+=middle->image.width;
                if(x==left->image.width || x>=actual.width || !stampMatches(actual,*right,x,y,tolerance))continue;
                auto result=actual;
                if(baseSkin_==GameSkin::Gold && panels_[2].width && middle->style.width==8 && right->style.width==16) {
                    const auto w=x+right->image.width;
                    const auto h=y+left->image.height;
                    for(unsigned v=0;v<h;++v)for(unsigned u=0;u<w;++u) {
                        // Gold's chat uses WndTile300..311, not the titled
                        // WndTile00 set. Preserve its pixels and alpha exactly.
                        result.pixels[v*result.width+u]=panelPixel(panels_[2],u,v,w,h,true,false);
                    }
                    // The client input is three pixels below Gold's input.
                    // Its macro button is a separate draw, not backdrop art.
                    constexpr unsigned inset=8,cap=8;
                    const unsigned end=w-inset-(nativeChatSend_?50:0),rows=nativeChatSend_?23:20;
                    const unsigned top=nativeChatSend_?h-31:y+21;
                    for(unsigned v=0;v<rows;++v)for(unsigned u=inset;u<end;++u) {
                        const unsigned edge=std::min(u-inset,end-u-1);
                        // Extend only the solid middle of the original field;
                        // its top/bottom border pixels are never stretched.
                        const unsigned sy=21+(nativeChatSend_?(v<10?v:v<13?10:v-3):v);
                        const auto pixel=edge<cap ? right->style.pixels[sy*16+cap-1-edge]:middle->style.pixels[sy*8+u%8];
                        if(pixel>>24)result.pixels[(v+top)*result.width+u]=pixel;
                    }
                } else {
                    applyStamp(result,{left,0,y});
                    for(unsigned u=left->image.width;u<x;u+=middle->image.width)applyStamp(result,{middle,u,y});
                    applyStamp(result,{right,x,y});
                }
                return result;
            }
        }
        return {};
    }
    std::vector<Stamp> inventoryStamps(const SkinImage& actual,unsigned w,unsigned h,unsigned tolerance) const {
        std::vector<Stamp> stamps;
        if(w!=272 || h<300 || h>actual.height)return stamps;
        for(const auto& source:sources_) {
            const bool lower=source.name=="invbottom.tga";
            if(source.style.pixels.empty() || !(lower || source.name=="invleft.tga" || source.name=="invright.tga" || source.name=="invtop.tga"))continue;
            for(unsigned y=lower?218:18;y<(lower?250u:38u);++y) {
                bool found=false;
                for(unsigned x=0;x+source.image.width<=w;++x)if(stampMatches(actual,source,x,y,tolerance)){
                    stamps.push_back({&source,x,y});found=true;break;
                }
                if(found)break;
            }
        }
        return stamps;
    }
    // Some clients flatten the currency static into the window before upload.
    // Replace both silhouettes, including the transparent parts of the new icon.
    void inventoryPurse(SkinImage& fitted,const SkinImage& actual,const TileSet& panel,unsigned w,unsigned h,unsigned tolerance) const {
        if(w!=272 || h<480 || baseSkin_!=GameSkin::Gold)return;
        for(const auto& source:sources_) {
            if(source.name!="buttmoney.tga" || source.image.width!=19 || source.image.height!=20 || source.style.pixels.size()!=380)continue;
            const auto opaque=std::count_if(source.image.pixels.begin(),source.image.pixels.end(),[](auto p){return (p>>24)>=224;});
            unsigned best=0,left=0,top=0;
            for(unsigned y=h-56;y<=h-40;++y)for(unsigned x=66;x<=78;++x) {
                unsigned matches=0;
                for(unsigned v=0;v<20;++v)for(unsigned u=0;u<19;++u) {
                    const auto p=source.image.pixels[v*19+u];
                    if((p>>24)>=224 && close(actual.pixels[(v+y)*actual.width+u+x],p,tolerance))++matches;
                }
                if(matches>best){best=matches;left=x;top=y;}
            }
            if(opaque<128 || best*10<unsigned(opaque)*9)return;
            for(unsigned v=0;v<20;++v)for(unsigned u=0;u<19;++u) {
                const auto bg=panelPixel(panel,left+u,top+v,w,h,true);
                const auto p=source.style.pixels[v*19+u];
                const unsigned alpha=p>>24,coverage=alpha+(bg>>24)*(255-alpha)/255;
                fitted.pixels[(v+top)*fitted.width+u+left]=coverage ? (coverage<<24)|skinMix(bg,p,float(alpha)/coverage):0;
            }
            return;
        }
    }
    std::array<unsigned,2> petGrid(const SkinImage& actual,const TileSet& parent,unsigned w,unsigned h,unsigned tolerance) const {
        if(w<112 || w>224 || h<108 || h>176)return {};
        const Source* source=nullptr;
        for(const auto& item:sources_)if(item.name=="wndelemitemblank.tga" && item.image.width==32 && item.image.height==32 && !item.style.pixels.empty()){source=&item;break;}
        if(!source)return {};
        for(unsigned top=16;top+92<=h;++top)for(unsigned left=8;left+96<=w;++left) {
            bool match=true;
            for(unsigned row=0;row<3 && match;++row)for(unsigned col=0;col<3 && match;++col)
                for(unsigned y=0;y<(row==2?32u:30u) && match;++y)for(unsigned x=0;x<32;++x) {
                    const unsigned px=left+col*32+x,py=top+row*30+y;
                    auto expected=panelPixel(parent,px,py,w,h,false);
                    if(row && y<2){const auto previous=source->image.pixels[(y+30)*32+x];expected=(expected&0xff000000u)|skinMix(expected,previous,float(previous>>24)/255.f);}
                    const auto ink=source->image.pixels[y*32+x];expected=(expected&0xff000000u)|skinMix(expected,ink,float(ink>>24)/255.f);
                    if(!close(actual.pixels[py*actual.width+px],expected,tolerance)){match=false;break;}
                }
            if(match)return {left,top};
        }
        return {};
    }
    void bakedControls(SkinImage& target,const SkinImage& actual,const TileSet& parent,unsigned w,unsigned h,unsigned tolerance) const {
        // AdditionalSkinTexture uses an 8px row pitch for 8x10 edit tiles:
        // the next row overwrites the last two pixels. Reconstruct that native
        // composition instead of darkening only the pale portion of a border.
        const auto baked=[&](std::uint32_t source,unsigned x,unsigned y) {
            const auto paper=panelPixel(parent,x,y,w,h,false);
            const float alpha=float(source>>24)/255.f;
            return (paper&0xff000000u)|skinMix(paper,source,alpha);
        };
        const auto corner=[&](const SkinImage& art,unsigned x,unsigned y,unsigned rows) {
            if(x+art.width>w || y+rows>h)return false;
            for(unsigned v=0;v<rows;++v)for(unsigned u=0;u<art.width;++u) {
                if(!(art.pixels[v*art.width+u]>>24))continue;
                const auto source=baked(art.pixels[v*art.width+u],x+u,y+v),pixel=actual.pixels[(y+v)*actual.width+x+u];
                if(!close(pixel,source,tolerance))return false;
            }
            return true;
        };
        for(unsigned p=3;p<panels_.size();++p) {
            const auto& panel=panels_[p];if(panel.width!=8 || panel.height!=10)continue;
            for(unsigned y=24;y+18<=h;++y)for(unsigned x=8;x+16<=w;++x) {
                if(!corner(panel.pieces[0]->image,x,y,8))continue;
                unsigned right=0,bottom=0;
                for(unsigned r=x+8;r+8<=w;r+=8)if(corner(panel.pieces[2]->image,r,y,8)){right=r+8;break;}
                if(!right)continue;
                for(unsigned b=y+8;b+10<=h;b+=8)
                    if(corner(panel.pieces[6]->image,x,b,6) && corner(panel.pieces[8]->image,right-8,b,6)){bottom=b+10;break;}
                // Compact stacked fields and the bottom tab can cover the
                // lower cap. Their verified top strip still has its own art.
                if(!bottom)bottom=y+8;
                for(unsigned v=0;v<bottom-y;++v)for(unsigned u=0;u<right-x;++u) {
                    const unsigned col=u<8?0:u+8>=right-x?2:1;
                    const unsigned row=v<8?0:v+10>=bottom-y?2:1;
                    const unsigned sy=row==2?v-(bottom-y-10):v%8,sx=u%8;
                    const auto& tile=*panel.pieces[row*3+col];
                    const auto index=(y+v)*actual.width+x+u;
                    if(close(actual.pixels[index],baked(tile.image.pixels[sy*8+sx],x+u,y+v),tolerance))
                        target.pixels[index]=scaledPixel(tile.style,sx,sy,8,10,false);
                }
                x=right-1;
            }
        }
        // A tab strip uses six distinct pieces, including a separator (04).
        // Pieces 02/03 can quantize to the same pixels as the middle; they are
        // not independent left/right caps and must not create tiny fake tabs.
        for(const auto start:{0u,10u}) {
            std::array<const Source*,6> pieces{};
            for(unsigned i=0;i<6;++i) {
                auto name="wndtabtile"+std::string(start+i<10?"0":"")+std::to_string(start+i)+".bmp";
                for(const auto& source:sources_)if(source.name==name && !source.style.pixels.empty())pieces[i]=&source;
            }
            if(std::any_of(pieces.begin(),pieces.end(),[](auto p){return !p || p->image.width!=8;}))continue;
            const unsigned height=pieces[0]->image.height;
            for(unsigned y=24;y+height<=h;++y)for(unsigned x=8;x+24<=w;++x) {
                if(!corner(pieces[0]->image,x,y,height))continue;
                std::vector<unsigned> run{0};
                for(unsigned pos=x+8;pos+8<=w;pos+=8) {
                    unsigned match=6;
                    for(unsigned i:{1u,4u,5u,2u,3u})if(corner(pieces[i]->image,pos,y,height)){match=i;break;}
                    if(match==6)break;
                    run.push_back(match);
                }
                if(run.size()<3)continue;
                for(unsigned cell=0;cell<run.size();++cell)for(unsigned v=0;v<height;++v)for(unsigned u=0;u<8;++u) {
                    const auto pixel=scaledPixel(pieces[run[cell]]->style,u,v,8,height,false);
                    if(pixel>>24)target.pixels[(y+v)*target.width+x+cell*8+u]=pixel;
                }
                x+=unsigned(run.size())*8-1;
            }
        }
        // Static attachment slots are painted into the parent by
        // AdditionalSkinTexture, rather than submitted as separate textures.
        for(const auto& source:sources_) {
            const bool pet=source.name=="wndelemitemblank.tga";
            if((source.name!="wndchgelemitem.bmp" && !pet) || source.style.pixels.empty() || source.image.width!=32 || source.image.height!=32)continue;
            if(pet) {
                const auto grid=petGrid(actual,parent,w,h,tolerance);
                if(grid[0]) {
                    for(unsigned row=0;row<3;++row)for(unsigned col=0;col<3;++col)
                        for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x) {
                            const auto px=grid[0]+col*32+x,py=grid[1]+row*30+y,ink=source.style.pixels[y*32+x];
                            target.pixels[py*target.width+px]=ink>>24 ? ink:panelPixel(parent,px,py,w,h,true);
                        }
                    continue;
                }
            }
            std::vector<std::array<unsigned,2>> petSlots;
            for(unsigned y=16;y+32<=h;++y)for(unsigned x=8;x+32<=w;++x) {
                bool match=corner(source.image,x,y,pet?30:32);
                if(pet && y>=30 && std::find(petSlots.begin(),petSlots.end(),std::array{x,y-30})!=petSlots.end()) {
                    match=true;
                    for(unsigned v=0;v<30 && match;++v)for(unsigned u=0;u<32;++u) {
                        auto expected=panelPixel(parent,x+u,y+v,w,h,false);
                        if(v<2) {const auto previous=source.image.pixels[(v+30)*32+u];expected=(expected&0xff000000u)|skinMix(expected,previous,float(previous>>24)/255.f);}
                        const auto pixel=source.image.pixels[v*32+u];expected=(expected&0xff000000u)|skinMix(expected,pixel,float(pixel>>24)/255.f);
                        if(!close(actual.pixels[(y+v)*actual.width+x+u],expected,tolerance)){match=false;break;}
                    }
                }
                if(!match)continue;
                if(pet)petSlots.push_back({x,y});
                for(unsigned v=0;v<32;++v)for(unsigned u=0;u<32;++u) {
                    const auto pixel=source.style.pixels[v*32+u];
                    if(pixel>>24)target.pixels[(y+v)*target.width+x+u]=pixel;
                    else if(pet)target.pixels[(y+v)*target.width+x+u]=panelPixel(parent,x+u,y+v,w,h,true);
                }
                x+=31;
            }
        }
    }

    SkinImage composedPanel(const SkinImage& actual,unsigned tolerance,bool& inventory,bool& rootWindow) const {
        std::array<bool,5> corners{};
        for(unsigned i=0;i<panels_.size();++i) {
            const auto& panel=panels_[i];
            if(!panel.width || actual.width<panel.width*2 || actual.height<panel.height*(panel.rows-1))continue;
            const auto& corner=panel.pieces[0]->image;
            corners[i]=true;
            for(unsigned y=0;y<corner.height && corners[i];y+=2)for(unsigned x=0;x<corner.width;x+=2) {
                if(!close(actual.pixels[y*actual.width+x],corner.pixels[y*corner.width+x],tolerance)){corners[i]=false;break;}
            }
        }
        if(std::none_of(corners.begin(),corners.end(),[](bool accepted){return accepted;}))return {};
        unsigned right=0,bottom=0;
        for(unsigned y=0;y<actual.height;++y)for(unsigned x=0;x<actual.width;++x) {
            const auto p=actual.pixels[y*actual.width+x];
            if((p>>24)<16 || !(p&0xffffffu) || (p&0xffffffu)==0xff00ff)continue;
            right=std::max(right,x+1);bottom=std::max(bottom,y+1);
        }
        for(unsigned i=0;i<panels_.size();++i) {
            if(!corners[i])continue;
            const auto& panel=panels_[i];
            std::vector<unsigned> widths,heights;
            widths.reserve(12);heights.reserve(12);
            const auto add=[](auto& values,unsigned extent,unsigned limit,unsigned minimum) {
                if(extent>=minimum && extent<=limit && values.size()<12 &&
                   std::find(values.begin(),values.end(),extent)==values.end())
                    values.push_back(extent);
            };
            const unsigned minWidth=panel.width*2,minHeight=panel.height*(panel.rows-1);
            add(widths,actual.width,actual.width,minWidth);add(widths,right,actual.width,minWidth);
            add(widths,(right+panel.width-1)/panel.width*panel.width,actual.width,minWidth);
            add(heights,actual.height,actual.height,minHeight);add(heights,bottom,actual.height,minHeight);
            add(heights,(bottom+panel.height-1)/panel.height*panel.height,actual.height,minHeight);
            // Some client uploads initialize the unused texture area with
            // opaque pixels. Locate the native corner tiles in that case.
            const auto cornerMatches=[&](unsigned x,unsigned y,const SkinImage& corner) {
                unsigned opaque=0,misses=0;
                for(unsigned dy=0;dy<corner.height;dy+=2)for(unsigned dx=0;dx<corner.width;dx+=2) {
                    const auto p=corner.pixels[dy*corner.width+dx];
                    if((p>>24)<128)continue;
                    ++opaque;
                    if(!close(actual.pixels[(y+dy)*actual.width+x+dx],p,tolerance))++misses;
                }
                return opaque>=6 && misses*8<=opaque;
            };
            const auto& topRight=panel.pieces[2]->image;
            const auto& bottomLeft=panel.pieces[(panel.rows-1)*3]->image;
            for(unsigned w=minWidth;w<actual.width && widths.size()<12;++w)
                if(cornerMatches(w-panel.width,0,topRight))add(widths,w,actual.width,minWidth);
            for(unsigned h=minHeight;h<actual.height && heights.size()<12;++h)
                if(cornerMatches(0,h-panel.height,bottomLeft))add(heights,h,actual.height,minHeight);
            for(unsigned w:widths)for(unsigned h:heights) {
                if(w<minWidth || h<minHeight || w>actual.width || h>actual.height)continue;
                // Compare recognizable corner and rail pixels before testing
                // the entire panel. No window is authorized by its size alone.
                const auto comparable=[&](unsigned x,unsigned y) {
                    return close(actual.pixels[y*actual.width+x],panelPixel(panel,x,y,w,h,false),tolerance);
                };
                bool same=true;
                for(unsigned y=0;y<h && same;y+=3)for(unsigned x:{0u,2u,w/3,w/2,w-5,w-2})
                    if(!comparable(x,y)){same=false;break;}
                for(unsigned y=0;y<h && same;++y)for(unsigned x=0;x<w;++x)
                    if(!comparable(x,y)){same=false;break;}
                std::vector<Stamp> stamps;
                if(!same) {
                    if(!cornerMatches(w-panel.width,0,topRight) || !cornerMatches(0,h-panel.height,bottomLeft))continue;
                    stamps=inventoryStamps(actual,w,h,tolerance);
                    if(stamps.size()<2) {
                        if(panel.rows!=4 || w<=24 || h<=42)continue;
                        const auto& bottomRight=panel.pieces[panel.rows*3-1]->image;
                        if(!cornerMatches(w-panel.width,h-panel.height,bottomRight))continue;
                        // A client panel can include a second, baked sheet over
                        // the center. Require all four corners and all rails.
                        unsigned sideMatches=0,capMatches=0;
                        for(unsigned y=1;y<h-1;++y)sideMatches+=comparable(1,y)+comparable(w-2,y);
                        for(unsigned x=1;x<w-1;++x)capMatches+=comparable(x,1)+comparable(x,h-2);
                        if(sideMatches*10<18*(h-2) || capMatches*10<18*(w-2))continue;
                        // Verify a complete framed inset with the characteristic
                        // pale client backing. Reject isolated foreign pixels.
                        const unsigned insetX=12,insetY=28;
                        unsigned changed=0,light=0,lightChanged=0;
                        for(unsigned y=insetY;y+12<h;++y)for(unsigned x=insetX;x+12<w;++x) {
                            const bool differs=!comparable(x,y);
                            changed+=differs;
                            const auto p=actual.pixels[y*actual.width+x];
                            const unsigned r=(p>>16)&255,g=(p>>8)&255,b=p&255;
                            if((p>>24)>=128 && std::min({r,g,b})>=170 && std::max({r,g,b})-std::min({r,g,b})<=28){++light;lightChanged+=differs;}
                        }
                        // Real client sheets have the same white fill as their
                        // parent. Counting only changed pixels rejects those
                        // sheets: only the grey edge and tabs differ. Require
                        // an actual inset corner before accepting this case.
                        bool inset=false;
                        if((lightChanged<96 || lightChanged*2<changed) && !petGrid(actual,panel,w,h,tolerance)[0]) {
                            if(changed>=96 && light*2>=(w-24)*(h-40))
                                for(unsigned p=3;p<panels_.size() && !inset;++p)if(panels_[p].width)
                                    for(unsigned y=24;y<=176 && y+panels_[p].height<h && !inset;++y)
                                        for(unsigned x=8;x<=32 && x+panels_[p].width<w && !inset;++x)
                                            inset=cornerMatches(x,y,panels_[p].pieces[0]->image);
                            if(!inset)continue;
                        }
                    }
                }
                SkinImage fitted{actual.width,actual.height,std::vector<std::uint32_t>(actual.pixels.size())};
                for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
                    const auto pixel=actual.pixels[y*actual.width+x];
                    auto& target=fitted.pixels[y*actual.width+x];
                    const bool rail=!same && stamps.size()<2 && (x<4 || y<4 || x+4>=w || y+4>=h);
                    target=(same || rail || comparable(x,y)) ? panelPixel(panel,x,y,w,h,true):pixel;
                    if(target==pixel && !same && stamps.size()<2 && baseSkin_==GameSkin::Gold &&
                       x>=12 && x+12<w && y>=28 && y+12<h) {
                        const unsigned r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                        if(std::min({r,g,b})>=170 && std::max({r,g,b})-std::min({r,g,b})<=28 && panels_[3].width)
                            target=panelPixel(panels_[3],x-12,y-28,w-24,h-40,true);
                    }
                }
                if(baseSkin_==GameSkin::Gold && stamps.empty() && &panel!=&panels_[2])
                    for(unsigned y=32;y+12<h;++y)for(unsigned x=12;x+12<w;++x){auto& pixel=fitted.pixels[y*actual.width+x];
                        if((pixel>>24)>0 && (pixel>>24)<232 && std::max({pixel>>16&255,pixel>>8&255,pixel&255})<64)pixel=(pixel&0xffffffu)|0xe8000000u;}
                if(stamps.empty() && !same)bakedControls(fitted,actual,panel,w,h,tolerance);
                for(const auto& stamp:stamps)applyStamp(fitted,stamp);
                paintInventoryMark(fitted,stamps);
                inventory=stamps.size()>=2;
                if(inventory)inventoryPurse(fitted,actual,panel,w,h,tolerance);
                rootWindow=panel.rows==4;
                return fitted;
            }
        }
        return {};
    }
    static int centerTwice(const SkinImage& image,unsigned left,unsigned width,bool vertical) {
        unsigned lo=vertical ? width:image.height,hi=0;
        for(unsigned y=0;y<image.height;++y) for(unsigned x=0;x<width;++x) {
            if((image.pixels[y*image.width+left+x]>>24)<128)continue;
            const auto p=vertical ? x:y;
            lo=std::min(lo,p);hi=std::max(hi,p);
        }
        return lo<=hi ? int(lo+hi):int((vertical ? width:image.height)-1);
    }
    static void fitTaskMenu(SkinImage& image,const Source& source) {
        if(source.name!="wndtaskmenu.tga" || image.width!=source.image.width || image.height==source.image.height)return;
        constexpr unsigned top=48,bottom=16;
        if(image.height<=top+bottom || source.image.height<=top+bottom)return;
        SkinImage fitted{image.width,source.image.height,std::vector<std::uint32_t>(image.width*source.image.height)};
        for(unsigned y=0;y<fitted.height;++y) {
            unsigned from=y;
            if(y>=fitted.height-bottom)from=image.height-(fitted.height-y);
            else if(y>=top)from=top+(y-top)*(image.height-top-bottom)/(fitted.height-top-bottom);
            std::copy_n(image.pixels.data()+from*image.width,image.width,fitted.pixels.data()+y*fitted.width);
        }
        image=std::move(fitted);
    }
    static std::vector<unsigned> taskbarCenters(const SkinImage& source) {
        if(source.height!=48 || source.width<800)return {};
        // Fit the supplied slot artwork over centers in the client's existing
        // task bar. The game still owns the items and their input hit boxes.
        std::vector<unsigned> centers;
        for(unsigned x=96;x+16<source.width;++x) {
            const auto center=source.pixels[26*source.width+x];
            const unsigned ink=center&255;
            if((center>>24)<192 || ink<80 || ink>180 ||
               std::abs(int(ink)-int((center>>16)&255))>10)continue;
            const auto pale=[&](unsigned u,unsigned v){
                return (source.pixels[v*source.width+u]&0xffffffu)>=0xe8e8e8u;
            };
            if(!pale(x-4,26) || !pale(x+4,26) || !pale(x,22) || !pale(x,30))continue;
            centers.push_back(x);
            x+=13;
        }
        return centers;
    }
    static void clearBakedTaskbarKeys(SkinImage& image) {
        // Classic bars bake 1..0 above the slots; Homesickness submits F1..F9
        // separately. Restore the adjacent original horizontal rail behind
        // those digits, without changing slots, alpha or native key labels.
        const auto centers=taskbarCenters(image);
        for(unsigned i=0;i<centers.size();++i) {
            const auto x=centers[i];
            if(!((i && x-centers[i-1]==32) || (i+1<centers.size() && centers[i+1]-x==32)))continue;
            unsigned glyph=0;
            for(unsigned y=0;y<9;++y)for(unsigned u=x-12;u<=x+12;++u) {
                const auto p=image.pixels[y*image.width+u],background=image.pixels[y*image.width+x+15];
                if(std::min({p>>16&255,p>>8&255,p&255})>=240 && std::min({background>>16&255,background>>8&255,background&255})<220)++glyph;
            }
            if(glyph<3)continue;
            for(unsigned y=0;y<12;++y)for(unsigned u=x-12;u<=x+12;++u)
                image.pixels[y*image.width+u]=image.pixels[y*image.width+x+15];
        }
    }
    void paintGoldTaskbar(SkinImage& image,const SkinImage& source) const {
        if(source.height!=48 || source.width<800 || goldTaskbar_.pixels.empty())return;
        const auto centers=taskbarCenters(source);
        // A grey mark beside the action arrow used to pass the pixel probe.
        // The old bitmap marks have a 26px pitch, but the client queue and its
        // hit rectangles use SKILL_SIZE=28. Do not copy the bitmap's drift.
        unsigned actionStart=0,actionIndex=0;
        for(unsigned i=0;i<centers.size();++i) {
            const auto x=centers[i];
            const bool regular=(i && x-centers[i-1]==32) || (i+1<centers.size() && centers[i+1]-x==32);
            const bool action=(i && x-centers[i-1]>=24 && x-centers[i-1]<=26) ||
                (i+1<centers.size() && centers[i+1]-x>=24 && centers[i+1]-x<=26);
            if(regular)copyArt(image,x-15,10,32,32,goldTaskbar_,35,33,35,36);
            else if(action) {
                // In the native resource layout the first queue cell begins
                // 17px before its bitmap mark (638/798/1054 at 800/1024/1280).
                if(!actionIndex)actionStart=x-17;
                copyArt(image,actionStart+28*actionIndex++,10,28,28,goldTaskbar_,35,33,35,36);
            }
        }
        if(actionStart>=37 && !goldAction_.pixels.empty()) {
            // The old sheet also bakes the blue launch mark underneath the
            // separate icon. Extend the adjacent empty rail behind the Gold S.
            for(unsigned y=10;y<42;++y)for(unsigned x=actionStart-37;x<actionStart-5;++x)
                image.pixels[y*image.width+x]=image.pixels[y*image.width+actionStart-4];
        }
    }
    static bool inventoryTool(std::string_view name) {
        return name=="wndinventorygarbage.dds" || name=="wndinventoryalign.tga" || name=="buttmoney.tga";
    }
    bool captionButton(SkinImage& image,const Source& source) const {
        const auto& native=source.image;const unsigned cell=native.width/4;
        const bool quantity=source.name.starts_with("butitem") && source.name!="butitemmulti.bmp" &&
                            source.name!="butitemchat.bmp" && native.height==16 && cell>=14;
        if(baseSkin_!=GameSkin::Gold || goldButton_.width!=296 || goldButton_.height!=24 ||
           !(source.name.starts_with("butt") || source.name.starts_with("butitem")) || source.name=="buttstart.bmp" || legacyChatButton(source.name) ||
           source.name.starts_with("buttcheck") || source.name.starts_with("buttradio") ||
           source.name.starts_with("buttvscr") || source.name.starts_with("butthscr") || source.name.starts_with("buttquick") ||
           native.width%4 || native.height<12 || native.height>48 || (!quantity && cell<native.height+4) || cell>320)return false;
        const auto blue=[](unsigned p){const int r=(p>>16)&255,g=(p>>8)&255,b=p&255;return (p>>24)>128 && b>r+24 && g>r+12;};
        if(std::size_t(std::count_if(native.pixels.begin(),native.pixels.end(),blue))<native.pixels.size()/30)return false;
        image=native;
        for(unsigned state=0;state<4;++state)for(unsigned y=0;y<native.height;++y) {
            // Blue native chrome is uniform across a text row. Recover its
            // most saturated background, then solve the white/black caption
            // coverage instead of scaling or painting over Cyrillic letters.
            unsigned background=0;int saturation=-1;
            for(unsigned x=4;x+4<cell;++x) {
                const auto p=native.pixels[y*native.width+state*cell+x];if(!blue(p))continue;
                const int amount=int(p&255)-int((p>>16)&255);
                if(amount>saturation){saturation=amount;background=p;}
            }
            if(saturation<0) {
                std::array<unsigned,6> samples{};
                for(unsigned i=0;i<3;++i){samples[i]=native.pixels[y*native.width+state*cell+5+i];samples[i+3]=native.pixels[y*native.width+state*cell+cell-6-i];}
                unsigned votes=0;
                for(auto candidate:samples){const auto n=unsigned(std::count(samples.begin(),samples.end(),candidate));if(n>votes){votes=n;background=candidate;}}
            }
            const auto fromY=y<4?y:y+4>=native.height?24-(native.height-y):4+(y-4)*16/(native.height-8);
            for(unsigned x=0;x<cell;++x) {
                const unsigned fromX=x<4?x:x+4>=cell?74-(cell-x):4+(x-4)*66/(cell-8);
                auto& target=image.pixels[y*native.width+state*cell+x];
                // Compact controls have lettering within two pixels of the
                // edge. Sample a thinner bevel, keeping all glyph pixels.
                const auto narrow=[](unsigned at,unsigned size,unsigned full,unsigned mapped) {
                    return at<2 ? at*2+1:at+2>=size ? full-2*(size-at):std::clamp(mapped,4u,full-5);
                };
                target=goldButton_.pixels[(quantity?narrow(y,native.height,24,fromY):fromY)*296+
                                          state*74+(quantity?narrow(x,cell,74,fromX):fromX)];
                if(quantity) {
                    if(x>=1 && x+1<cell && y>=3 && y+3<native.height) {
                        // A horizontal stroke can fill the entire sample row.
                        // Read the normal glyph directly, even on disabled frames.
                        const auto p=native.pixels[y*native.width+x];
                        const int red=p>>16&255,green=p>>8&255,blue=p&255;
                        const float coverage=std::clamp((std::min({red,green,blue})-130)/115.f,0.f,1.f)*
                            std::clamp(1.f-std::abs(blue-red)/70.f,0.f,1.f);
                        target=(target&0xff000000u)|skinMix(target,state==3?0x918675:0x211c14,coverage);
                    }
                    continue;
                }
                if(x<4 || x+4>=cell || y<3 || y+3>=native.height)continue;
                const auto pixel=native.pixels[y*native.width+state*cell+x];if((pixel>>24)<128)continue;
                // Separate white foreground from BOTH the blue background and
                // black shadow. Inverting the shadow creates a second bright
                // outline and makes small Cyrillic letters appear doubled.
                float coverage=0;
                const auto foreground=[](unsigned p,unsigned bg) {
                    const float span=float(int(bg&255)-int(bg>>16&255));
                    if(span<12)return 0.f;
                    const float remaining=std::clamp(float(int(p&255)-int(p>>16&255))/span,0.f,1.f);
                    return std::clamp((float(p>>16&255)-remaining*float(bg>>16&255))/255.f,0.f,1.f);
                };
                if(saturation>=0)coverage=foreground(pixel,background);
                else {
                    // Disabled grey artwork has no chroma to separate its ink.
                    // Reuse the normal state's glyph coverage at the same size.
                    unsigned bg=0;int span=-1;
                    for(unsigned at=4;at+4<cell;++at){const auto p=native.pixels[y*native.width+at];
                        const int delta=int(p&255)-int(p>>16&255);if(blue(p) && delta>span){span=delta;bg=p;}}
                    coverage=foreground(native.pixels[y*native.width+x],bg);
                }
                if(coverage>0)target=(target&0xff000000u)|skinMix(target,state==3?0x77736a:0x211c14,coverage);
            }
        }
        return true;
    }
    static void fitScrollParts(SkinImage& image,const Source& source) {
        const bool vertical=source.name.starts_with("buttvscr");
        if(!vertical && !source.name.starts_with("butthscr"))return;
        const auto& original=source.image;
        const bool arrow=original.width==64 && original.height==16 && image.width==56 && image.height==14;
        const bool strip=source.name.ends_with(".bmp") && image.width==original.width && image.height==original.height;
        if(!arrow && !strip)return;
        SkinImage fitted{original.width,original.height,std::vector<std::uint32_t>(original.width*original.height)};
        const unsigned states=arrow ? 4:1,w=image.width/states,dw=fitted.width/states;
        // Use the same native cross-axis pivot for the rail, caps, thumb and
        // arrows. The Gold files use differing offsets inside their bitmaps.
        const int to=vertical ? int(dw-1):int(fitted.height-1);
        for(unsigned s=0;s<states;++s) {
            const int from=centerTwice(image,s*w,w,vertical);
            const int shift=int(std::lround((to-from)*.5));
            for(unsigned y=0;y<image.height;++y) for(unsigned x=0;x<w;++x) {
                const int dx=int(x)+(vertical ? shift:arrow ? 1:0);
                const int dy=int(y)+(vertical ? arrow ? 1:0:shift);
                if(dx<0 || dx>=int(dw) || dy<0 || dy>=int(fitted.height))continue;
                fitted.pixels[dy*fitted.width+s*dw+dx]=image.pixels[y*image.width+s*w+x];
            }
        }
        image=std::move(fitted);
    }
    void load() {
        loaded_=true;
        Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
        Gdiplus::GdiplusStartup(&token,&input,nullptr);
        struct Shutdown {ULONG_PTR token;~Shutdown(){if(token)Gdiplus::GdiplusShutdown(token);}} shutdown{token};
        std::error_code ec;
        std::size_t bytes=0;
        for(const auto& entry:std::filesystem::directory_iterator(root_/L"Theme"/L"Default",ec)) {
            if(ec || sources_.size()>=512)break;
            if(!skinResource(entry.path().filename().string()) || !entry.is_regular_file(ec))continue;
            const auto size=entry.file_size(ec);if(ec || size>2*1024*1024)continue;
            auto image=readImage(entry.path());
            if(image.pixels.empty())continue;
            bytes+=image.pixels.size()*4;if(bytes>20*1024*1024)break;
            auto name=entry.path().filename().string();for(auto& c:name)if(c>='A' && c<='Z')c+=32;
            sources_.push_back({std::move(name),std::move(image),{}});
        }
        std::vector<std::string> icons(skinMenuIcons.begin(),skinMenuIcons.end());
        for(unsigned i=0;i<128;++i)for(const auto extension:{".dds",".tga"})
            icons.push_back("icon_cooltime_"+std::string(i<10?"00":i<100?"0":"")+std::to_string(i)+extension);
        for(const auto& name:icons) {
            auto image=readImage(root_/L"Icon"/name);
            if((image.width==32 || (image.width==16 && name.starts_with("icon_cooltime_"))) && image.height==image.width && !image.pixels.empty())
                sources_.push_back({name,std::move(image),{}});
        }
        // Native chat controls load Gold art directly, bypassing legacy textures.
        std::vector<std::string> nativeArt(skinNativeChatArt.begin(),skinNativeChatArt.end());
        nativeArt.push_back("ftools-chatsend.tga");
        for(const auto& name:nativeArt) {
            auto image=readImage(styleRoot_/"gold"/name);
            if(!image.pixels.empty())sources_.push_back({name,std::move(image),{},true});
        }
        std::sort(sources_.begin(),sources_.end(),[](const Source& a,const Source& b){
            const auto rank=[](const std::string& name){return name.size()==13 && name.starts_with("wndtile") ? 0:name.starts_with("wndtile") ? 1:2;};
            const int one=rank(a.name),two=rank(b.name);return one!=two ? one<two:a.name<b.name;
        });
    }
    void loadStyle() {
        Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;Gdiplus::GdiplusStartup(&token,&input,nullptr);
        struct Shutdown {ULONG_PTR token;~Shutdown(){if(token)Gdiplus::GdiplusShutdown(token);}} shutdown{token};
        std::size_t bytes=0;
        const auto pack=std::string(gameSkinKey(baseSkin_));
        const bool packAvailable=!readImage(styleRoot_/pack/"wndtile00.tga").pixels.empty() && !readImage(styleRoot_/pack/"wndtile07.tga").pixels.empty();
        inventoryAtlas_={};
        goldTaskbar_={};
        goldAction_={};
        goldButton_={};
        goldStartCaption_={};
        tooltipFill_=tooltipEdge_=0;
        if(packAvailable && baseSkin_==GameSkin::Gold) {
            auto taskbar=readImage(styleRoot_/pack/"wndnewtaskbar.tga");
            if(taskbar.width==544 && taskbar.height==92)goldTaskbar_=std::move(taskbar);
            auto action=readImage(styleRoot_/pack/"slot03.tga");
            if(action.width==50 && action.height==50)goldAction_=std::move(action);
            auto button=readImage(styleRoot_/pack/"buttnormal00.tga");
            if(button.width==296 && button.height==24)goldButton_=std::move(button);
            const auto fill=readImage(styleRoot_/pack/"wndtooltiptile04.tga"),edge=readImage(styleRoot_/pack/"wndtooltiptile01.tga");
            if(!fill.pixels.empty() && std::all_of(fill.pixels.begin(),fill.pixels.end(),[&](auto p){return p==fill.pixels[0];}))tooltipFill_=fill.pixels[0];
            for(auto p:edge.pixels)if((p>>24)==255){tooltipEdge_=p;break;}
        }
        if(packAvailable && (baseSkin_==GameSkin::Original || baseSkin_==GameSkin::Gold)) {
            auto atlas=readImage(styleRoot_/pack/"wndinventory3d.tga");
            if((baseSkin_==GameSkin::Gold && atlas.width==256 && atlas.height==484) ||
               (baseSkin_==GameSkin::Original && atlas.width==240 && atlas.height==464))inventoryAtlas_=std::move(atlas);
        }
        for(auto& source:sources_)source.style={};
        for(auto& source:sources_) {
            if(baseSkin_==GameSkin::Homesickness)continue;
            if(!packAvailable)continue;
            if(source.nativeGold) {
                if(baseSkin_==GameSkin::Gold)source.style=source.image;
                continue;
            }
            const auto directory=std::string(gameSkinKey(baseSkin_));
            if(baseSkin_==GameSkin::Gold && source.name=="buttstart.bmp") {
                auto caption=source;caption.name="buttstartcaption.bmp";
                captionButton(goldStartCaption_,caption);
            }
            auto image=readImage(styleRoot_/directory/source.name);
            if(inventoryTool(source.name)) {
                if(baseSkin_==GameSkin::Gold) {
                    source.style=inventoryControlArt(source.name,source.image);
                    if(!mint_ && source.name=="buttmoney.tga" && source.image.width==19 && source.image.height==20) {
                        const auto bag=readImage(styleRoot_/directory/"registermoney.tga");
                        if(bag.width==32 && bag.height==32 && std::any_of(bag.pixels.begin(),bag.pixels.end(),[](auto p){return p>>24;})) {
                            // The square Gold texture has five empty rows below the purse.
                            // Center its visible area without stretching it to the control.
                            auto& pixels=source.style.pixels;
                            std::fill(pixels.begin(),pixels.end(),0u);
                            for(unsigned y=0;y<18;++y)for(unsigned x=0;x<19;++x)
                                pixels[(y+2)*19+x]=scaledPixel(bag,x,y,19,19,true);
                        }
                    }
                }
                else if(image.width==source.image.width && image.height==source.image.height)source.style=std::move(image);
                continue;
            }
            if(source.name.starts_with("butitem") && captionButton(image,source)) {
                source.style=std::move(image);continue;
            }
            if(source.name.starts_with("butitem") && source.name!="butitemmulti.bmp" && image.width==source.image.width && image.height==source.image.height && !image.pixels.empty()) {
                source.style=std::move(image);continue;
            }
            if(baseSkin_!=GameSkin::Gold && (source.name=="wndnewcharacterwhite.tga" || source.name=="wndnewcharacter01.tga" || source.name=="wndchgelemitem.bmp" || source.name=="wndelemitemblank.tga" || source.name=="wndposttable.tga"))continue;
            if(skinMenuIcon(source.name)) {
                // Stock menu icons use exact Gold artwork. Only custom client
                // glyphs and cooldown masks receive the theme adaptation below.
                if(baseSkin_!=GameSkin::Gold)continue;
                if(source.name.starts_with("icon_cooltime_")) {
                    image=source.image;
                    // Keep the 128 native quarter masks in their original order.
                    // A translucent dark mask replaces the separate white/yellow wash.
                    for(auto& pixel:image.pixels) {
                        if((pixel&0xffffffu)==0xff00ff){pixel&=0xffffffu;continue;}
                        pixel=((pixel>>24)*160/255)<<24;
                    }
                    source.style=std::move(image);continue;
                }
                if(source.name=="icon_actionskill.dds" && !goldAction_.pixels.empty()) {
                    image=source.image;
                    for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x)image.pixels[y*32+x]=scaledPixel(goldAction_,x,y,32,32,true);
                } else if(source.name.starts_with("icon_hunter_")) {
                    const auto frame=readImage(styleRoot_/directory/"icon_applet.dds");
                    if(frame.width!=32 || frame.height!=32)continue;
                    image=frame;
                    // Keep the native silhouette and some identifying color.
                    // A subdued rim and shaded ink avoid solid bright plaques
                    // beside the small, detailed original Gold applet icons.
                    for(auto& pixel:image.pixels)
                        pixel=(pixel&0xff000000u)|skinMix(0x100f0b,pixel,.52f);
                    for(unsigned y=4;y<28;++y)for(unsigned x=4;x<28;++x) {
                        const auto pixel=source.image.pixels[y*32+x];
                        const int r=pixel>>16&255,g=pixel>>8&255,b=pixel&255;
                        const float alpha=float(pixel>>24)/255.f*std::clamp((255.f-std::min({r,g,b}))/32.f,0.f,1.f);
                        const float light=(.2126f*r+.7152f*g+.0722f*b)/255.f;
                        const auto metal=skinMix(0x342d1e,0xc3ac77,light);
                        const auto ink=skinMix(pixel,metal,.65f);
                        image.pixels[y*32+x]=0xff000000u|skinMix(0x15140f,ink,alpha);
                    }
                }
                if(image.width==32 && image.height==32 && !image.pixels.empty())source.style=std::move(image);
                continue;
            }
            if(fixedWindowArt(source.name) && (image.width!=source.image.width || image.height!=source.image.height))continue;
            const bool darkStyle=baseSkin_==GameSkin::Gold;
            const bool legacyButton=darkStyle && (legacyChatButton(source.name) || (source.name=="buttstart.bmp" && image.pixels.empty()));
            const bool legacySurface=darkStyle && (legacyTaskbar(source.name) || source.name.starts_with("wndchatedit"));
            // These are Homesickness status layouts, with native field positions
            // different from historical clients. Preserve their labels/gauges.
            const bool clientStatus=source.name.starts_with("wndstatus");
            if(baseSkin_==GameSkin::Original && image.pixels.empty() && source.name.starts_with("butt") && source.name!="buttsend.bmp")continue;
            bool styledEquipment=false;
            if(baseSkin_==GameSkin::Gold && (source.name=="wndnewcharacterwhite.tga" || source.name=="wndnewcharacter01.tga")) {
                const auto reference=readImage(styleRoot_/directory/"wndnewcharacter01.tga");
                if(reference.width!=200 || reference.height!=432)continue;
                const auto line=reference.pixels[28*200+10];image=source.image;
                for(auto& pixel:image.pixels) {
                    if(!(pixel>>24) || (pixel&0xffffffu)==0xff00ff)continue;
                    const unsigned light=std::min({pixel>>16&255,pixel>>8&255,pixel&255});
                    pixel=(std::min(pixel>>24,232u)<<24)|skinMix(0,line,std::clamp((255.f-light)/128.f,0.f,1.f));
                }
            } else if(baseSkin_==GameSkin::Gold && source.name=="wndposttable.tga" && source.image.width==242 && source.image.height==240 && !goldTaskbar_.pixels.empty()) {
                image=source.image;
                for(unsigned y=0;y<240;++y)for(unsigned x=0;x<242;++x) {
                    const unsigned u=x<41?x:x-41,width=x<41?41:201,v=y%40;
                    const unsigned sx=u<4?u:u+4>=width?35-(width-u):17;
                    const unsigned sy=v<4?v:v+4>=40?36-(40-v):18;
                    image.pixels[y*242+x]=goldTaskbar_.pixels[(33+sy)*goldTaskbar_.width+35+sx];
                }
            } else if(baseSkin_==GameSkin::Gold && source.name=="wndelemitemblank.tga" && source.image.width==32 && source.image.height==32 && !goldTaskbar_.pixels.empty()) {
                // Buff-pet rows have a 30px pitch despite a 32px texture.
                // Keep both caps inside that pitch instead of overlapping them.
                image={32,32,std::vector<std::uint32_t>(1024)};
                copyArt(image,1,0,30,30,goldTaskbar_,35,33,35,36);
            } else if(baseSkin_==GameSkin::Gold && source.name=="wndchgelemitem.bmp" && !goldTaskbar_.pixels.empty()) {
                image=source.image;std::fill(image.pixels.begin(),image.pixels.end(),0);
                copyArt(image,0,0,image.width,image.height,goldTaskbar_,35,33,35,36);
            } else if(captionButton(image,source)) {
                // Original Gold state artwork with the native localized caption.
            } else if((baseSkin_==GameSkin::Gold || baseSkin_==GameSkin::Original) && source.name=="butitemmulti.bmp" &&
               source.image.width==56 && source.image.height==16) {
                const auto button=readImage(styleRoot_/pack/"buttwndexit.tga");
                image=source.image;
                if(button.height==14 && (button.width==56 || button.width==60)) {
                    std::fill(image.pixels.begin(),image.pixels.end(),0);
                    for(unsigned i=0;i<4;++i)copyArt(image,i*14,1,14,14,button,i*(button.width/4),0,button.width/4,14);
                }
            } else if(source.name=="wndbuttmacrochat.bmp" && baseSkin_==GameSkin::Gold && source.image.width==20 && source.image.height==15) {
                const auto reference=readImage(styleRoot_/pack/"ftools-chatmacro.tga");
                if(reference.width==20 && reference.height==16)image=reference;
                // Keep the original glyph at 1:1 pixel size in the native 20x15
                // canvas. Only the sixteenth row (one dark tail-shadow pixel)
                // lies outside it; never resample the lettering or bubble rim.
                if(image.width==20 && image.height==16) {
                    auto fitted=source.image;
                    copyArt(fitted,0,0,20,15,image,0,0,20,15);
                    image=std::move(fitted);
                } else image=source.image;
            } else if((source.name.starts_with("butt") || source.name.starts_with("butitem")) && source.name!="buttstart.bmp" &&
                      image.pixels.empty() && baseSkin_==GameSkin::Gold && !legacyButton) {
                // Baked localized lettering is not a white panel background.
                // Keep its neutral antialiasing and shadow pixels unchanged.
                image=source.image;
                for(auto& pixel:image.pixels)pixel=skinLegacyButton(pixel,baseSkin_);
            } else if(source.name=="buttsend.bmp" && image.pixels.empty()) {
                image=source.image;
                for(auto& pixel:image.pixels)
                    pixel=baseSkin_==GameSkin::Gold ? skinLegacyButton(pixel,baseSkin_):skinExtensionPixel(pixel,baseSkin_);
            } else if(baseSkin_==GameSkin::Gold && source.name=="buttstart.bmp" && source.image.width==256 && source.image.height==20) {
                const auto button=readImage(styleRoot_/pack/"buttmainmenu.tga");
                if(button.width==300 && button.height==12) {
                    image=source.image;std::fill(image.pixels.begin(),image.pixels.end(),0);
                    for(unsigned i=0;i<4;++i) {
                        // Keep the Gold end caps, extending only the empty
                        // rail. Reuse the client's readable localized caption.
                        for(unsigned y=0;y<20;++y)for(unsigned x=0;x<64;++x) {
                            const auto sx=x<2 ? x:x>=62 ? 75-(64-x):60;
                            const auto sy=y<2 ? y:y>=18 ? 12-(20-y):5;
                            image.pixels[y*256+i*64+x]=button.pixels[sy*300+i*75+sx];
                        }
                        for(unsigned y=2;y<18;++y)for(unsigned x=10;x<55;++x) {
                            const auto pixel=source.image.pixels[y*256+x];
                            const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                            if(std::max({r,g,b})-std::min({r,g,b})<=8) {
                                image.pixels[y*256+i*64+x]=source.image.pixels[y*256+i*64+x];
                                continue;
                            }
                            const auto background=source.image.pixels[y*256+55];
                            float best=1e9f,coverage=0;unsigned ink=0;
                            for(unsigned value:{0u,255u}) {
                                float dot=0,length=0;
                                for(unsigned shift:{0u,8u,16u}) {
                                    const float from=(background>>shift)&255,delta=float(value)-from;
                                    dot+=(float((pixel>>shift)&255)-from)*delta;length+=delta*delta;
                                }
                                const float alpha=length ? std::clamp(dot/length,0.f,1.f):0;
                                float error=0;
                                for(unsigned shift:{0u,8u,16u}) {
                                    const float from=(background>>shift)&255;
                                    error+=std::abs(float((pixel>>shift)&255)-(from+(float(value)-from)*alpha));
                                }
                                if(error<best){best=error;coverage=alpha;ink=value*0x010101u;}
                            }
                            if(best<=12 && coverage>.08f) {
                                auto& target=image.pixels[y*256+i*64+x];
                                if(i==3)coverage*=.6f;
                                target=0xff000000u|skinMix(target,ink,coverage);
                            }
                        }
                    }
                } else {
                    if(image.pixels.empty())image=source.image;
                    for(auto& pixel:image.pixels)pixel=skinLegacyButton(pixel,baseSkin_);
                }
            } else if(baseSkin_==GameSkin::Gold && source.name.starts_with("wndchatedit") &&
                      image.height==47 && image.width && image.width<=source.image.width) {
                if(source.name=="wndchatedit00.tga" || source.name=="wndchatedit00_1.tga") {
                    // Only the field belongs in the backdrop. The client
                    // draws wndButtMacroChat separately, including hover.
                    const auto field=readImage(styleRoot_/pack/"wndchatedit01.tga");
                    if(image.width==32 && field.width==8 && field.height==47 && source.image.width==128) {
                        auto fitted=source.image;
                        std::fill(fitted.pixels.begin(),fitted.pixels.end(),0);
                        for(unsigned u=0;u<fitted.width;u+=8)copyArt(fitted,u,3,8,44,field,0,0,8,44);
                        image=std::move(fitted);
                    }
                } else {
                    auto fitted=image;std::fill(fitted.pixels.begin(),fitted.pixels.end(),0);
                    copyArt(fitted,0,3,image.width,44,image,0,0,image.width,44);
                    image=std::move(fitted);
                }
            } else if(legacySurface) {
                image=source.image;
                for(auto& pixel:image.pixels)pixel=skinLegacySurface(pixel,baseSkin_);
                if(baseSkin_==GameSkin::Gold && source.name.starts_with("wndtaskbar"))paintGoldTaskbar(image,source.image);
            } else if(legacyButton) {
                // The six channel states occupy different cell widths in V19.
                // Center the native icon in each clickable Homesickness cell.
                const bool channel=source.name=="buttchatchat.bmp" || source.name=="buttchatwhisper.bmp" ||
                    source.name=="buttchatshout.bmp" || source.name=="buttchattroupe.bmp" || source.name=="buttchatguild.bmp";
                const bool chatAction=baseSkin_==GameSkin::Gold &&
                    (source.name=="buttchatfilter.bmp" || source.name=="buttchatsystem.bmp");
                const auto icon=(channel || chatAction) ? readImage(styleRoot_/directory/(source.name=="buttchatchat.bmp" ?
                    "buttchatchat02.tga":source.name.substr(0,source.name.size()-4)+".tga")):SkinImage{};
                image=source.image;
                if(icon.width==156 && icon.height==16 && image.width==276 && image.height==17) {
                    std::fill(image.pixels.begin(),image.pixels.end(),0);
                    for(unsigned state=0;state<6;++state)for(unsigned y=0;y<16;++y)
                        for(unsigned x=0;x<26;++x)
                            image.pixels[y*276+state*46+10+x]=skinPixel(icon.pixels[y*156+state*26+x],baseSkin_);
                } else if(chatAction && icon.width==80 && icon.height==20 &&
                          ((image.width==176 && image.height==16) || (image.width==276 && image.height==17))) {
                    // The client uses four push button states or six toggle
                    // states. Keep their UVs and the native mouse target.
                    const unsigned states=image.width==176 ? 4:6;
                    constexpr std::array<unsigned,6> toggleArt{0,1,2,2,3,3};
                    const auto cell=image.width/states;
                    std::fill(image.pixels.begin(),image.pixels.end(),0);
                    for(unsigned i=0;i<states;++i)
                        copyArt(image,i*cell+(cell-image.height)/2,0,image.height,image.height,
                                icon,20*(states==4?i:toggleArt[i]),0,20,20);
                } else {
                    for(auto& pixel:image.pixels)pixel=skinLegacyButton(pixel,baseSkin_);
                }
            } else if(image.pixels.empty() || clientStatus) {
                image=source.image;
                styledEquipment=inventoryArtwork(image,source.name) || styleEquipmentSlots(image,source.name,baseSkin_);
                if(!styledEquipment) {
                    const auto extension=baseSkin_==GameSkin::Original ? GameSkin::Original:GameSkin::Gold;
                    for(auto& pixel:image.pixels)pixel=skinExtensionPixel(pixel,extension);
                }
            }
            if(darkStyle)fitScrollParts(image,source);
            if(baseSkin_==GameSkin::Original && source.name.starts_with("wndtaskbar"))clearBakedTaskbarKeys(image);
            fitTaskMenu(image,source);
            if(source.name=="wndstatus2.tga" && image.width==220 && image.height==112)paintStatusLabels(source.image,image);
            if(image.pixels.empty())continue;
            bytes+=image.pixels.size()*4;if(bytes>20*1024*1024)break;
            source.style=std::move(image);
        }
        loadPanels();
    }
    void paintStatusLabels(const SkinImage& source,SkinImage& image) {
        // Reuse the theme's original baked labels, including every RGB/alpha
        // antialiasing pixel. Do not recolor them or rasterize another font.
        const bool original=baseSkin_==GameSkin::Original;
        const auto atlas=readImage(styleRoot_/(original ? "original":"gold")/"wndstatus2.tga");
        const auto preserveInstalled=[&] {
            // A missing label atlas must never produce damaged lettering.
            image=source;
            for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x)if(y<22 || y>=image.height-7 || x<6 || x>=image.width-6) {
                auto& pixel=image.pixels[y*image.width+x];pixel=skinExtensionPixel(pixel,original?GameSkin::Original:GameSkin::Gold);
            }
        };
        if(atlas.width!=220 || atlas.height!=112){preserveInstalled();return;}
        if(original){image=atlas;return;}
        // The Gold atlas has an additional historical field. Reuse its original
        // frame and empty-gauge pixels, but align only the four supported fields
        // with the installed client's existing fill/value positions.
        image=atlas;
        for(unsigned y=24;y<101;++y)for(unsigned x=6;x<214;++x)image.pixels[y*image.width+x]=atlas.pixels[y*atlas.width+20];
        constexpr std::array<int,4> gaugeShift{-3,-2,-1,2};
        for(unsigned row=0;row<4;++row)for(unsigned sy=27+14*row;sy<=41+14*row;++sy)for(unsigned x=97;x<=210;++x) {
            auto pixel=atlas.pixels[sy*atlas.width+x];
            image.pixels[(int(sy)+gaugeShift[row])*image.width+x]=pixel;
        }
        struct Label {unsigned left=220,top=112,right=0,bottom=0;};
        std::array<Label,4> labels{};unsigned found=0;bool running=false;
        const unsigned limit=original ? 98:94;
        for(unsigned y=24;y<98;++y) {
            unsigned left=220,right=0;
            for(unsigned x=65;x<limit;++x) {
                const auto pixel=atlas.pixels[y*atlas.width+x];const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                const bool ink=original ? b-r>25 && b>=g:r-b>35 && g-b>20 && r>100;
                if(ink){left=std::min(left,x);right=std::max(right,x);}
            }
            if(left==220){running=false;continue;}
            if(!running){if(found==labels.size())break;labels[found++]={left,y,right,y};running=true;}
            else {auto& label=labels[found-1];label.left=std::min(label.left,left);label.right=std::max(label.right,right);label.bottom=y;}
        }
        if(found!=labels.size()){preserveInstalled();return;}
        constexpr std::array<unsigned,4> baselines{35,50,65,81};
        for(unsigned row=0;row<labels.size();++row) {
            const auto& label=labels[row];const int shift=int(baselines[row])-int(label.bottom);
            for(unsigned sy=label.top-1;sy<=label.bottom+1;++sy) {
                const int dy=int(sy)+shift;if(dy<25 || dy>=86)continue;
                // Match the source row's background across the small text column.
                for(unsigned x=68;x<99;++x)image.pixels[dy*image.width+x]=atlas.pixels[sy*atlas.width+20];
                for(unsigned x=label.left-1;x<=label.right+1 && x<99;++x)image.pixels[dy*image.width+x]=atlas.pixels[sy*atlas.width+x];
            }
        }
    }
    static std::uint32_t expected(const SkinImage& source,unsigned x,unsigned y,unsigned w,unsigned h,int mode) {
        if(mode==0)return source.pixels[y*source.width+x];
        const float fx=std::clamp((x+.5f)*source.width/w-.5f,0.f,float(source.width-1));
        const float fy=std::clamp((y+.5f)*source.height/h-.5f,0.f,float(source.height-1));
        if(mode==1)return source.pixels[std::min(unsigned(y*source.height/h),source.height-1)*source.width+std::min(unsigned(x*source.width/w),source.width-1)];
        const unsigned ax=unsigned(fx),ay=unsigned(fy),bx=std::min(ax+1,source.width-1),by=std::min(ay+1,source.height-1);
        const auto top=skinMix(source.pixels[ay*source.width+ax],source.pixels[ay*source.width+bx],fx-ax);
        const auto bottom=skinMix(source.pixels[by*source.width+ax],source.pixels[by*source.width+bx],fx-ax);
        return 0xff000000u|skinMix(top,bottom,fy-ay);
    }
    static std::uint32_t scaledPixel(const SkinImage& image,unsigned x,unsigned y,unsigned w,unsigned h,bool linear) {
        if(!linear || (w==image.width && h==image.height))
            return image.pixels[std::size_t(y)*image.height/h*image.width+std::size_t(x)*image.width/w];
        const float u=std::clamp((x+.5f)*image.width/w-.5f,0.f,float(image.width-1));
        const float v=std::clamp((y+.5f)*image.height/h-.5f,0.f,float(image.height-1));
        const unsigned x0=unsigned(u),y0=unsigned(v),x1=std::min(x0+1,image.width-1),y1=std::min(y0+1,image.height-1);
        const float tx=u-x0,ty=v-y0;
        const std::array samples{image.pixels[y0*image.width+x0],image.pixels[y0*image.width+x1],
                                 image.pixels[y1*image.width+x0],image.pixels[y1*image.width+x1]};
        const std::array weights{(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
        float alpha=0;std::array<float,3> colors{};
        for(unsigned i=0;i<samples.size();++i) {
            const float coverage=weights[i]*(samples[i]>>24);
            alpha+=coverage;
            for(unsigned channel=0;channel<3;++channel)colors[channel]+=coverage*((samples[i]>>(channel*8))&255);
        }
        if(alpha<.5f)return 0;
        auto pixel=std::uint32_t(std::lround(alpha))<<24;
        for(unsigned channel=0;channel<3;++channel)pixel|=std::uint32_t(std::lround(colors[channel]/alpha))<<(channel*8);
        return pixel;
    }
    static bool close(std::uint32_t actual,std::uint32_t source,unsigned tolerance) {
        if(!(source>>24) || (source&0xffffffu)==0xff00ff)return true;
        for(unsigned shift:{0u,8u,16u})if(std::abs(int((actual>>shift)&255)-int((source>>shift)&255))>int(tolerance))return false;
        return true;
    }
    static bool matches(const SkinImage& source,const SkinImage& actual,unsigned tolerance,int mode) {
        const unsigned w=mode ? actual.width:source.width,h=mode ? actual.height:source.height;
        if(w>actual.width || h>actual.height)return false;
        // Fast rejection before the complete comparison. No signature based only
        // on a color, texture address or dimensions can authorize replacement.
        for(unsigned i=0;i<97;++i) {
            const unsigned p=(std::uint64_t(i)*(w*h-1))/96,x=p%w,y=p/w;
            if(!close(actual.pixels[y*actual.width+x],expected(source,x,y,actual.width,actual.height,mode),tolerance))return false;
        }
        unsigned visible=0;
        for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
            const auto pixel=expected(source,x,y,actual.width,actual.height,mode);
            if((pixel>>24) && (pixel&0xffffffu)!=0xff00ff)++visible;
            if(!close(actual.pixels[y*actual.width+x],pixel,tolerance))return false;
        }
        return visible>=16;
    }
    static unsigned bytesPerPixel(D3DFORMAT format) {
        switch(format) {
        case D3DFMT_A8R8G8B8:case D3DFMT_X8R8G8B8:case D3DFMT_A8B8G8R8:case D3DFMT_X8B8G8R8:return 4;
        case D3DFMT_R8G8B8:return 3;
        case D3DFMT_A4R4G4B4:case D3DFMT_A1R5G5B5:case D3DFMT_X1R5G5B5:case D3DFMT_R5G6B5:return 2;
        default:return 0;
        }
    }
    static std::uint32_t unpack(const unsigned char* p,D3DFORMAT format) {
        std::uint32_t v=0;std::memcpy(&v,p,bytesPerPixel(format));
        switch(format) {
        case D3DFMT_A8R8G8B8:return v;
        case D3DFMT_X8R8G8B8:case D3DFMT_R8G8B8:return v|0xff000000u;
        case D3DFMT_A8B8G8R8:case D3DFMT_X8B8G8R8:
            return (format==D3DFMT_A8B8G8R8 ? v&0xff000000u:0xff000000u)|(v&0x0000ff00u)|(v&255u)<<16|(v>>16&255u);
        case D3DFMT_A4R4G4B4:return ((v&0xf000)*0x11000)|((v&0xf00)*0x1100)|((v&0xf0)*0x110)|((v&15)*17);
        case D3DFMT_R5G6B5:return 0xff000000u|(((v>>11)&31)*255/31<<16)|(((v>>5)&63)*255/63<<8)|((v&31)*255/31);
        default:return ((format==D3DFMT_X1R5G5B5 || (v&0x8000)) ? 0xff000000u:0)|(((v>>10)&31)*255/31<<16)|(((v>>5)&31)*255/31<<8)|((v&31)*255/31);
        }
    }
    static SkinImage decodeMenuDxt1(const unsigned char* data,unsigned pitch,unsigned width=32) {
        SkinImage image{width,width,std::vector<std::uint32_t>(width*width)};
        const auto color=[](unsigned v){return 0xff000000u|(((v>>11)*255+15)/31<<16)|(((v>>5&63)*255+31)/63<<8)|((v&31)*255+15)/31;};
        for(unsigned by=0;by<width/4;++by)for(unsigned bx=0;bx<width/4;++bx) {
            const auto* block=data+by*pitch+bx*8;
            const unsigned a=block[0]|unsigned(block[1])<<8,b=block[2]|unsigned(block[3])<<8;
            std::array<unsigned,4> colors{color(a),color(b),0xff000000u,a>b?0xff000000u:0u};
            for(unsigned shift:{0u,8u,16u}) {
                const unsigned one=colors[0]>>shift&255,two=colors[1]>>shift&255;
                colors[2]|=((a>b ? (2*one+two)/3:(one+two)/2)<<shift);
                if(a>b)colors[3]|=((one+2*two)/3)<<shift;
            }
            for(unsigned y=0;y<4;++y)for(unsigned x=0;x<4;++x) {
                auto pixel=colors[(block[4+y]>>(x*2))&3];
                if((pixel&0xffffffu)==0xff00ff)pixel&=0xffffffu;
                image.pixels[(by*4+y)*width+bx*4+x]=pixel;
            }
        }
        return image;
    }
    static SkinImage readTexture(IDirect3DTexture9* texture,const D3DSURFACE_DESC& desc) {
        SkinImage image{desc.Width,desc.Height,std::vector<std::uint32_t>(desc.Width*desc.Height)};
        D3DLOCKED_RECT lock{};
        if(FAILED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)))return {};
        if(desc.Format==D3DFMT_DXT1 && (desc.Width==32 || desc.Width==16) && desc.Height==desc.Width) {
            auto image=lock.Pitch>=int(desc.Width*2) ? decodeMenuDxt1(static_cast<const unsigned char*>(lock.pBits),lock.Pitch,desc.Width):SkinImage{};
            texture->UnlockRect(0);return image;
        }
        const auto bpp=bytesPerPixel(desc.Format);
        for(unsigned y=0;y<desc.Height;++y)for(unsigned x=0;x<desc.Width;++x)
            image.pixels[y*desc.Width+x]=unpack(static_cast<const unsigned char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch+x*bpp,desc.Format);
        texture->UnlockRect(0);
        return image;
    }
    bool hasPanelCorner(IDirect3DTexture9* texture,const D3DSURFACE_DESC& desc) const {
        if(desc.Format!=D3DFMT_A4R4G4B4 || desc.Width<64 || desc.Height<48 || desc.Pool!=D3DPOOL_MANAGED)return false;
        D3DLOCKED_RECT lock{};
        if(FAILED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY)))return false;
        const auto* bits=static_cast<const unsigned char*>(lock.pBits);
        const bool found=std::any_of(panels_.begin(),panels_.end(),[&](const TileSet& panel) {
            if(panel.rows!=4 || !panel.width || panel.width>desc.Width || panel.height>desc.Height)return false;
            const auto& corner=panel.pieces[0]->image;
            unsigned samples=0;
            for(unsigned y=0;y<corner.height;y+=4)for(unsigned x=0;x<corner.width;x+=4) {
                const auto expected=corner.pixels[y*corner.width+x];
                if((expected>>24)<128 || (expected&0xffffffu)==0xff00ff)continue;
                if(!close(unpack(bits+ptrdiff_t(y)*lock.Pitch+x*2,desc.Format),expected,17))return false;
                ++samples;
            }
            return samples>=6;
        });
        texture->UnlockRect(0);
        return found;
    }
    const SkinImage* nativeVariant(IDirect3DDevice9* device,const Source& source,const D3DSURFACE_DESC& desc,bool& deferred) {
        using Load=HRESULT(WINAPI*)(IDirect3DDevice9*,const wchar_t*,UINT,UINT,UINT,DWORD,D3DFORMAT,D3DPOOL,DWORD,DWORD,D3DCOLOR,void*,PALETTEENTRY*,IDirect3DTexture9**);
        const auto module=GetModuleHandleW(L"d3dx9_43.dll");
        const auto load=module ? reinterpret_cast<Load>(GetProcAddress(module,"D3DXCreateTextureFromFileExW")):nullptr;
        if(!load)return nullptr;
        for(const auto& item:nativeVariants_)
            if(item.source==&source && item.format==desc.Format && item.width==desc.Width && item.height==desc.Height)
                return item.image.pixels.empty() ? nullptr:&item.image;
        const auto bytes=std::size_t(desc.Width)*desc.Height*4;
        if(nativeVariants_.size()>=384 || nativeVariantBytes_+bytes>16*1024*1024)return nullptr;
        if(nativeProbes_>=4){deferred=true;return nullptr;}
        ++nativeProbes_;
        const auto filename=source.nativeGold ? styleRoot_/"gold"/source.name:skinMenuIcon(source.name) ? root_/L"Icon"/source.name:root_/L"Theme"/L"Default"/source.name;
        // The client uses D3DX's triangle filter with mirrored edges. Replay its
        // resize in system memory to recognize the exact resulting texels.
        constexpr DWORD filter=0x70004;
        IDirect3DTexture9* reference=nullptr;
        SkinImage image;
        if(SUCCEEDED(load(device,filename.c_str(),desc.Width,desc.Height,1,0,desc.Format,D3DPOOL_SYSTEMMEM,filter,filter,0xffff00ff,nullptr,nullptr,&reference)) && reference) {
            D3DSURFACE_DESC actual{};
            if(SUCCEEDED(reference->GetLevelDesc(0,&actual)) && actual.Width==desc.Width && actual.Height==desc.Height && actual.Format==desc.Format)
                image=readTexture(reference,desc);
            reference->Release();
        }
        nativeVariantBytes_+=image.pixels.size()*4;
        nativeVariants_.push_back({&source,desc.Format,desc.Width,desc.Height,std::move(image)});
        return nativeVariants_.back().image.pixels.empty() ? nullptr:&nativeVariants_.back().image;
    }
    static bool taskbarButtonDraw(IDirect3DDevice9* device,const GameSkinDrawState& state,
                                 const void* vertices,unsigned count,unsigned stride) {
        DWORD fvf=0;
        if(count<3 || count>12 || FAILED(device->GetFVF(&fvf)) || (fvf&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW)return false;
        std::array<unsigned char,12*64> data{};
        if(vertices) {
            SIZE_T read=0;
            if(stride<24 || stride>64 || !ReadProcessMemory(GetCurrentProcess(),vertices,data.data(),stride*count,&read) || read!=stride*count)
                return false;
        } else {
            IDirect3DVertexBuffer9* stream=nullptr;UINT offset=0,streamStride=0;
            if(FAILED(device->GetStreamSource(0,&stream,&offset,&streamStride)) || !stream)return false;
            D3DVERTEXBUFFER_DESC desc{};void* pointer=nullptr;
            const auto first=std::uint64_t(offset)+std::uint64_t(state.firstVertex)*streamStride;
            stride=streamStride;
            const bool read=stride>=24 && stride<=64 && SUCCEEDED(stream->GetDesc(&desc)) &&
                !(desc.Usage&D3DUSAGE_WRITEONLY) && first+stride*count<=desc.Size &&
                SUCCEEDED(stream->Lock(UINT(first),stride*count,&pointer,D3DLOCK_READONLY));
            if(read){std::memcpy(data.data(),pointer,stride*count);stream->Unlock();}
            stream->Release();
            if(!read)return false;
        }
        float minY=1e9f,maxY=-1e9f;
        for(unsigned i=0;i<count;++i) {
            float y=0;std::memcpy(&y,data.data()+i*stride+sizeof(float),sizeof y);
            if(!std::isfinite(y))return false;
            minY=std::min(minY,y);maxY=std::max(maxY,y);
        }
        IDirect3DSurface9* target=nullptr;
        if(FAILED(device->GetRenderTarget(0,&target)) || !target)return false;
        D3DSURFACE_DESC info{};
        const auto described=target->GetDesc(&info);
        target->Release();
        return SUCCEEDED(described) && info.Height>=100 && maxY-minY>=18 && maxY-minY<=23 &&
            minY>=float(info.Height)-43 && maxY>=float(info.Height)-20 && maxY<=float(info.Height);
    }
    static bool screenDraw(IDirect3DDevice9* device) {
        DWORD fvf=0;
        if(FAILED(device->GetFVF(&fvf)))return false;
        if((fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW)return true;
        if(!fvf) {
            IDirect3DVertexDeclaration9* declaration=nullptr;
            if(FAILED(device->GetVertexDeclaration(&declaration)) || !declaration)return false;
            std::array<D3DVERTEXELEMENT9,MAXD3DDECLLENGTH+1> elements{};UINT count=elements.size();
            const auto result=declaration->GetDeclaration(elements.data(),&count);
            declaration->Release();
            return SUCCEEDED(result) && count>1 && elements.front().Stream==0 && elements.front().Offset==0 &&
                elements.front().Type==D3DDECLTYPE_FLOAT4 && elements.front().Usage==D3DDECLUSAGE_POSITIONT;
        }
        if((fvf&D3DFVF_POSITION_MASK)!=D3DFVF_XYZ)return false;
        // ImGui's DX9 backend uses this vertex layout with scissoring and
        // separate alpha blending for both its font atlas and solid shapes.
        if(fvf==(D3DFVF_XYZ|D3DFVF_DIFFUSE|D3DFVF_TEX1)) {
            DWORD scissor=0,separateAlpha=0;
            if(SUCCEEDED(device->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor)) && scissor &&
               SUCCEEDED(device->GetRenderState(D3DRS_SEPARATEALPHABLENDENABLE,&separateAlpha)) && separateAlpha)return false;
        }
        DWORD depth=0,depthWrites=0;D3DMATRIX projection{};D3DVIEWPORT9 viewport{};
        if(FAILED(device->GetRenderState(D3DRS_ZENABLE,&depth)) ||
           (depth!=D3DZB_FALSE && (FAILED(device->GetRenderState(D3DRS_ZWRITEENABLE,&depthWrites)) || depthWrites)) ||
           FAILED(device->GetTransform(D3DTS_PROJECTION,&projection)) || FAILED(device->GetViewport(&viewport)))return false;
        if(std::abs(projection._34)>.0001f || std::abs(projection._44-1)>.0001f ||
           std::abs(std::abs(projection._11)*viewport.Width-2)>.02f ||
           std::abs(std::abs(projection._22)*viewport.Height-2)>.02f)return false;
        IDirect3DVertexShader9* shader=nullptr;
        if(FAILED(device->GetVertexShader(&shader)))return false;
        if(!shader)return true;
        shader->Release();return false;
    }
    static void enableSurfaceBlend(IDirect3DDevice9* device,GameSkinDrawState& state) {
        for(unsigned i=0;i<state.BlendStates.size();++i)
            if(FAILED(device->GetRenderState(state.BlendStates[i],&state.blend[i])))return;
        for(unsigned i=0;i<state.AlphaStates.size();++i)
            if(FAILED(device->GetTextureStageState(0,state.AlphaStates[i],&state.alphaStage[i])))return;
        state.surfaceBlend=true;
        constexpr std::array<DWORD,5> desired{TRUE,D3DBLEND_SRCALPHA,D3DBLEND_INVSRCALPHA,D3DBLENDOP_ADD,FALSE};
        for(unsigned i=0;i<desired.size();++i)
            if(state.blend[i]!=desired[i])device->SetRenderState(state.BlendStates[i],desired[i]);
        const auto [operation,arg1,arg2]=state.alphaStage;
        const bool uses1=(arg1&D3DTA_SELECTMASK)==D3DTA_TEXTURE;
        const bool uses2=(arg2&D3DTA_SELECTMASK)==D3DTA_TEXTURE;
        // Keep the native window fade when the original stage already uses
        // texture alpha. The old action-bar path sometimes bypasses it.
        if((operation==D3DTOP_SELECTARG1 && uses1)||(operation==D3DTOP_SELECTARG2 && uses2)||
           (operation==D3DTOP_MODULATE && (uses1||uses2)))return;
        device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
        device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TEXTURE);
    }
    static bool containsBox(const std::array<float,4>& area,const std::array<float,4>& box,float tolerance=0) {
        return area[2]>area[0] && area[3]>area[1] && box[0]>=area[0]-tolerance && box[1]>=area[1]-tolerance &&
               box[2]<=area[2]+tolerance && box[3]<=area[3]+tolerance;
    }
    void panelRegions(const std::array<float,4>& box,bool inventory,LabelScope scope,const NativeItemGrids& grids={}) noexcept {
        // Status gauges share the font draw path. Register only the name
        // strip for both the native ink mapper and the DX9 contrast shader.
        if(scope==LabelScope::TitleOnly) {
            labelRegion_={box[0],box[1],box[2],std::min(box[3],box[1]+20)};
            registerDark(labelRegion_);
            return;
        }
        const bool labels=scope==LabelScope::Window;
        registerDark(box);
        if(labels || inventory)labelRegion_=box;
        const float width=box[2]-box[0],height=box[3]-box[1];
        // The fixed message dialog can submit its history as a separate
        // text run before the child IDs are available. Exclude the composer.
        if(labels && messageRegion_[2]<=messageRegion_[0] && std::abs(width-336)<=2 && std::abs(height-288)<=2)
            messageRegion_={box[0]+6,box[1]+24,box[2]-22,box[3]-56};
        // Child bounds follow the actual window, including runtime resizing.
        // The collector can draw before its child registry is available.
        // In that case use its resource tab at (8,8)-(419,230) in client space.
        itemGrids_=grids;
        if(itemGrids_.empty() && labels && std::abs(width-544)<=2 && std::abs(height-272)<=2)
            itemGrids_.addTab({box[0]+12,box[1]+28,box[0]+423,box[1]+250});
        // The separate backpack has seven 32px rows below its search box.
        // The grid ends above the item tab, sort controls and balance.
        if(labels && width>=264 && width<=276 && height>=344 && height<=356) {
            if(itemGrids_.empty())itemGrids_.boxes[0]={box[0]+12,box[1]+52,box[0]+240,box[1]+278};
            return;
        }
        // The client may submit equipment and the base window separately.
        // Only use this fallback on a previously matched dark window texture.
        if(!inventory && !(labels && std::abs(width-272)<=2 && std::abs(height-624)<=2))return;
        if(box[2]-box[0]<260 || box[3]-box[1]<480)return;
        pennyRegion_={box[0]+88,box[3]-45,box[2]-13,box[3]-22};
        // The native grid starts below search and ends above tabs and penya.
        if(itemGrids_.empty())itemGrids_.boxes[0]={box[0]+12,box[1]+292,box[2]-26,box[3]-74};
    }
    void registerDark(std::array<float,4> box) noexcept {
        // Keep exact, disjoint coverage for nested popups. Only join strips
        // sharing an entire edge, never the empty corners of overlapping boxes.
        for(unsigned i=0;i<regionCount_;) {
            const auto& other=darkRegions_[i];
            if(containsBox(other,box))return;
            if(containsBox(box,other) ||
               (box[0]==other[0] && box[2]==other[2] && box[1]<=other[3] && box[3]>=other[1]) ||
               (box[1]==other[1] && box[3]==other[3] && box[0]<=other[2] && box[2]>=other[0])) {
                box={std::min(box[0],other[0]),std::min(box[1],other[1]),std::max(box[2],other[2]),std::max(box[3],other[3])};
                darkRegions_[i]=darkRegions_[--regionCount_];i=0;
            }else ++i;
        }
        if(regionCount_<darkRegions_.size())darkRegions_[regionCount_++]=box;
        else darkRegions_.back()=box;
    }
public:
    void nativeTextPanel(IDirect3DDevice9* device) noexcept {
        if(baseSkin_!=GameSkin::Gold)return;
        NativeSkinTextPanel panel;
        if(!nativeGameTextPanel(device,panel) || !panel.texture)return;
        const auto end=textRoots_.begin()+textRootCount_;
        const auto found=std::find_if(textRoots_.begin(),end,[&](const auto& entry){return entry.texture==panel.texture;});
        if(found==end || !found->index || found->index>replacements_.size())return;
        const auto& replacement=replacements_[found->index-1];
        if(!replacement.texture || replacement.version!=found->version || !replacement.window || !replacement.dark)return;
        // A child control can be drawn after a sibling changed the scissor or
        // text scope. Its verified root owns the text, regardless of which
        // child backdrop was drawn last. Keep light button caption exclusions.
        panelRegions(panel.bounds,replacement.inventory,replacement.labels,panel.grids);
    }
    bool surfaceInk(NativeSkinSurface& surface) noexcept {return mapSurfaceInk(surface);}
    void nativeChatSend(bool active){if(nativeChatSend_!=active){nativeChatSend_=active;reset();}}
    GameSkinRenderer(){LARGE_INTEGER tick{};QueryPerformanceCounter(&tick);generation_=tick.QuadPart;replacements_.reserve(192);}
    GameSkinRenderer(const GameSkinRenderer&)=delete;
    GameSkinRenderer& operator=(const GameSkinRenderer&)=delete;
    ~GameSkinRenderer(){reset();}
    void root(const std::filesystem::path& root,const std::filesystem::path& styles={}){
        reset();nativeChatSend_=false;root_=root;styleRoot_=styles.empty()?root/L"FTools-skins":styles;
        nativeVariants_.clear();nativeVariantBytes_=0;panels_={};sources_.clear();loaded_=false;
        tracePath_.clear();traceLines_=0;frameCaptures_=0;textTraceCount_=0;std::error_code ec;
        if(std::filesystem::is_regular_file(styleRoot_/L"FTools-theme-diagnostics.enable",ec))tracePath_=styleRoot_/L"theme-render.log";
    }
    void reset(){if(startCaptionTexture_)startCaptionTexture_->Release();startCaptionTexture_=nullptr;if(actionTexture_)actionTexture_->Release();actionTexture_=nullptr;for(auto& item:replacements_)if(item.texture)item.texture->Release();replacements_.clear();replacementBytes_=0;useClock_=0;++generation_;lightRegionCount_=0;probes_=fontProbes_=0;panelProbes_=0;controlProbes_=0;regionCount_=0;pennyRegion_={};itemGrids_={};labelRegion_={};tooltipRegion_={};messageRegion_={};actionBarDraw_=false;cooldownSource_={};cooldownTarget_={};textRootCount_=0;if(textShader_)textShader_->Release();textShader_=nullptr;shaderAttempted_=false;if(surfaceShader_)surfaceShader_->Release();surfaceShader_=nullptr;surfaceAttempted_=false;}
    void select(GameSkin skin) {
        skin=validGameSkin(static_cast<int>(skin));
        const bool mint=skin==GameSkin::Mint;
        const auto base=mint ? GameSkin::Gold:skin;
        const bool changed=baseSkin_!=base || mint_!=mint;
        if(changed){reset();baseSkin_=base;mint_=mint;}
        if(skin!=GameSkin::Homesickness && !loaded_){load();loadStyle();}
        else if(changed && loaded_)loadStyle();
        lightRegionCount_=0;probes_=fontProbes_=0;panelProbes_=0;controlProbes_=0;nativeProbes_=0;regionCount_=0;pennyRegion_={};itemGrids_={};labelRegion_={};tooltipRegion_={};messageRegion_={};actionBarDraw_=false;cooldownSource_={};cooldownTarget_={};textRootCount_=0;
    }
    unsigned textInk(IDirect3DDevice9* device,int x,int y,unsigned color,const char* text=nullptr) noexcept {
        if(ItemSlotDraw::active())return color;
        nativeTextPanel(device);
        const auto result=baseTextInk(device,x,y,color,text);
        if(!mint_)return result;
        for(unsigned i=0;i<lightRegionCount_;++i){const auto& b=lightRegions_[i];if(x>=b[0] && y>=b[1] && x<b[2] && y<b[3])return result;}
        for(unsigned i=0;i<regionCount_;++i){const auto& b=darkRegions_[i];if(x>=b[0] && y>=b[1] && x<b[2] && y<b[3])return themePixel(result);}
        return result;
    }
    unsigned baseTextInk(IDirect3DDevice9* device,int x,int y,unsigned color,const char* text) noexcept {
        if(baseSkin_!=GameSkin::Gold || !device)return color;
        std::array<float,4> message{};
        if(nativeGameMessageText(device,message)) {
            messageRegion_=message;registerDark(message);tooltipRegion_={};
        }
        const bool tooltip=x>=tooltipRegion_[0] && y>=tooltipRegion_[1] && x<tooltipRegion_[2] && y<tooltipRegion_[3];
        if(tooltip && !mint_ && color==0xff0000e1u && text)
            prepareBonusHeading(device,x,y,text);
        if(tooltip && text && !tracePath_.empty() && textTraceCount_<textTraceKeys_.size())try {
            // Existing opt-in theme diagnostics: at most 128 distinct native
            // tooltip text calls. Hex avoids encoding assumptions or log control
            // characters; no framebuffer, arbitrary memory or chat is captured.
            std::array<unsigned char,96> bytes{};SIZE_T read=0;
            if(ReadProcessMemory(GetCurrentProcess(),text,bytes.data(),bytes.size(),&read) && read==bytes.size()) {
                std::uint64_t key=1469598103934665603ull;
                for(auto c:bytes){if(!c)break;key=(key^c)*1099511628211ull;}
                key^=(std::uint64_t(unsigned(x))<<32)^unsigned(y)^color;
                if(std::find(textTraceKeys_.begin(),textTraceKeys_.begin()+textTraceCount_,key)==textTraceKeys_.begin()+textTraceCount_) {
                    std::ofstream out(tracePath_.parent_path()/"theme-text.log",textTraceCount_?std::ios::app:std::ios::trunc);
                    textTraceKeys_[textTraceCount_++]=key;
                    out<<"native-text x="<<x<<" y="<<y<<" color="<<std::hex<<color<<" bytes=";
                    constexpr char hex[]="0123456789abcdef";
                    for(auto c:bytes){if(!c)break;out<<hex[c>>4]<<hex[c&15];}out<<'\n';
                }
            }
        } catch(...) {}
        for(unsigned i=0;i<lightRegionCount_;++i){const auto& b=lightRegions_[i];if(x>=b[0] && y>=b[1] && x<b[2] && y<b[3])return color;}
        bool inside=false;
        for(unsigned i=0;i<regionCount_;++i){const auto& b=darkRegions_[i];if(x>=b[0] && y>=b[1] && x<b[2] && y<b[3]){inside=true;break;}}
        if(!inside)return color;
        const unsigned r=color>>16&255,g=color>>8&255,b=color&255;
        const auto high=std::max({r,g,b}),low=std::min({r,g,b});
        if(!tooltip && x>=messageRegion_[0] && y>=messageRegion_[1] && x<messageRegion_[2] && y<messageRegion_[3]) {
            if(r>g+64 && r>b+64)return (color&0xff000000u)|0xffce72u;
            if((b>r+64 && b>g+64) || (high>=96 && high<240 && high-low<20))
                return (color&0xff000000u)|0x78d8ffu;
            if((color&0xffffffu)==0x78d8ffu)return color;
        }
        if(!tooltip)for(const auto& grid:itemGrids_.boxes)
            if(grid[2]>grid[0] && x>=grid[0]-2 && y>=grid[1]-2 && x<grid[2]+2 && y<grid[3]+2)return color;
        const auto icons=vendorIcons();
        if(!tooltip && y>=icons[1] && y<icons[3] &&
           ((x>=icons[0] && x<icons[2]) || (x>=icons[0]+220 && x<icons[2]+220)))return color;
        if(!tooltip && x>=labelRegion_[0] && x<labelRegion_[2] && y>=labelRegion_[1] && y<labelRegion_[1]+20) {
            if((b>r+12 && b>g+8) || (high-low<20 && high<220))
                return (color&0xff000000u)|(mint_ ? 0xe9ac21u:0x361a08u);
            if(!mint_ && low>=220)return (color&0xff000000u)|0xffdc79u;
        }
        if(!tooltip && b>=96 && b>r+64 && b>g+64)return (color&0xff000000u)|0xffd346u;
        if(high<166 && high-low<20)return (color&0xff000000u)|(high<20 ? 0xf4f0e2:0xd9d6cd);
        if(tooltip && r>g+32 && b>g+32)return (color&0xff000000u)|0x8ddd78u;
        if(tooltip && b>r+32 && b>g+12)return (color&0xff000000u)|0xffc95eu;
        if(!tooltip && b>r+32 && b>g+12)return (color&0xff000000u)|0xe8c878u;
        return color;
    }
    bool wanted() const{return baseSkin_!=GameSkin::Homesickness && available();}
    const std::filesystem::path& resources() const noexcept {return styleRoot_;}
    unsigned matched() const{return static_cast<unsigned>(std::count_if(replacements_.begin(),replacements_.end(),[](const auto& entry){return entry.texture!=nullptr;}));}
    bool available() const{return std::any_of(sources_.begin(),sources_.end(),[](const auto& source){return !source.style.pixels.empty();});}
    static SkinImage readImage(const std::filesystem::path& path) {
        SkinImage image;
        auto extension=path.extension().string();for(auto& c:extension)if(c>='A' && c<='Z')c+=32;
        if(extension==".dds") {
            // Menu DDS assets use A1R5G5B5 or DXT1. Reject other formats,
            // oversized and truncated inputs before allocating.
            std::ifstream file(path,std::ios::binary);std::array<std::uint32_t,32> header{};
            if(!file.read(reinterpret_cast<char*>(header.data()),128) || header[0]!=0x20534444 || header[1]!=124 ||
               (header[3]!=32 && header[3]!=16) || header[4]!=header[3] || header[19]!=32 || header[28])return {};
            if(header[20]==4 && header[21]==0x31545844) {
                std::array<unsigned char,512> blocks{};
                if(!file.read(reinterpret_cast<char*>(blocks.data()),header[3]*header[3]/2))return {};
                return decodeMenuDxt1(blocks.data(),header[3]*2,header[3]);
            }
            if(header[3]!=32 || header[20]!=0x41 || header[21] || header[22]!=16 || header[23]!=0x7c00 || header[24]!=0x3e0 ||
               header[25]!=0x1f || header[26]!=0x8000 || (header[2]&8 && header[5]!=64))return {};
            std::array<unsigned char,2048> data{};
            if(!file.read(reinterpret_cast<char*>(data.data()),data.size()))return {};
            image.width=image.height=32;image.pixels.resize(1024);
            for(unsigned i=0;i<1024;++i) {
                const unsigned v=data[i*2]|unsigned(data[i*2+1])<<8;
                const auto channel=[](unsigned five){return (five*255+15)/31;};
                auto pixel=(v&0x8000 ? 0xff000000u:0u)|(channel(v>>10&31)<<16)|(channel(v>>5&31)<<8)|channel(v&31);
                if((pixel&0xffffffu)==0xff00ff)pixel&=0xffffffu;
                image.pixels[i]=pixel;
            }
        } else if(extension==".tga") {
            std::ifstream file(path,std::ios::binary);unsigned char header[18]{};
            if(!file.read(reinterpret_cast<char*>(header),18))return {};
            image.width=header[12]+256u*header[13];image.height=header[14]+256u*header[15];
            if(header[1] || header[2]!=2 || (header[16]!=24 && header[16]!=32) || !image.width || !image.height || image.width>2048 || image.height>2048 || image.width*image.height>1024*1024)return {};
            const unsigned stride=header[16]/8;
            std::vector<unsigned char> data(image.width*image.height*stride);
            file.seekg(header[0],std::ios::cur);if(!file.read(reinterpret_cast<char*>(data.data()),data.size()))return {};
            image.pixels.resize(image.width*image.height);
            for(unsigned y=0;y<image.height;++y)for(unsigned x=0;x<image.width;++x) {
                const auto sy=(header[17]&32) ? y:image.height-1-y,sx=(header[17]&16) ? image.width-1-x:x;
                const auto* p=data.data()+(sy*image.width+sx)*stride;
                image.pixels[y*image.width+x]=(stride==4 ? std::uint32_t(p[3])<<24:0xff000000u)|(p[2]<<16)|(p[1]<<8)|p[0];
            }
        } else if(extension==".bmp") {
            Gdiplus::Bitmap bitmap(path.c_str());if(bitmap.GetLastStatus()!=Gdiplus::Ok)return {};
            image.width=bitmap.GetWidth();image.height=bitmap.GetHeight();
            if(!image.width || !image.height || image.width>2048 || image.height>2048 || image.width*image.height>1024*1024)return {};
            Gdiplus::Rect rect(0,0,image.width,image.height);Gdiplus::BitmapData data{};
            if(bitmap.LockBits(&rect,Gdiplus::ImageLockModeRead,PixelFormat32bppARGB,&data)!=Gdiplus::Ok)return {};
            image.pixels.resize(image.width*image.height);
            for(unsigned y=0;y<image.height;++y)std::memcpy(image.pixels.data()+y*image.width,static_cast<char*>(data.Scan0)+ptrdiff_t(y)*data.Stride,image.width*4);
            bitmap.UnlockBits(&data);
            for(auto& pixel:image.pixels)if((pixel&0xffffffu)==0xff00ff)pixel&=0xffffffu;
        }
        return image;
    }
    // Must run on the native render thread. A successful call transfers the
    // original GetTexture reference to the caller, which restores it after draw.
    IDirect3DBaseTexture9* apply(IDirect3DDevice9* device,GameSkinDrawState* state=nullptr,const void* vertices=nullptr,
                                unsigned count=0,unsigned stride=0) {
        lastDark_=false;lastLightControl_=false;lastCooldown_=false;
        lastWindow_=false;
        lastStockWindow_=false;
        lastInventory_=false;
        lastLabels_=LabelScope::None;
        if(!wanted())return nullptr;
        if(!screenDraw(device))return nullptr;
        IDirect3DBaseTexture9* base=nullptr;
        if(FAILED(device->GetTexture(0,&base)) || !base)return nullptr;
        std::unique_ptr<IDirect3DBaseTexture9,void(*)(IDirect3DBaseTexture9*)> owned(base,[](IDirect3DBaseTexture9* value){value->Release();});
        const auto fail=[]()->IDirect3DBaseTexture9*{return nullptr;};
        if(base->GetType()!=D3DRTYPE_TEXTURE)return fail();
        auto* texture=static_cast<IDirect3DTexture9*>(base);
        Tag tag{};DWORD size=sizeof tag;
        const bool cached=SUCCEEDED(base->GetPrivateData(TagKey,&tag,&size)) && size==sizeof tag && tag.owner==reinterpret_cast<std::uintptr_t>(this) && tag.generation==generation_ &&
            (!tag.index || (tag.index<=replacements_.size() && replacements_[tag.index-1].texture && replacements_[tag.index-1].version==tag.version));
        if(!cached) {
            D3DSURFACE_DESC desc{};
            const auto described=texture->GetLevelDesc(0,&desc);
            const bool stockWindow=SUCCEEDED(described) && hasPanelCorner(texture,desc);
            lastStockWindow_=stockWindow;
            if(probes_<8)++probes_;
            else {
                const bool smallControl=SUCCEEDED(described) && desc.Width<=256 && (desc.Height<=20 || (desc.Width==32 && desc.Height==32)) &&
                    std::any_of(sources_.begin(),sources_.end(),[&](const Source& source){
                        return !source.style.pixels.empty() && dimensions(source.image,desc.Width,desc.Height);
                    });
                // Item icons from a newly opened window can use all ordinary
                // probes. Reserve a few for recognizable window chrome.
                if(smallControl && controlProbes_<4)++controlProbes_;
                else {
                    if(panelProbes_>=4 || FAILED(described) || desc.Width>2048 || desc.Height>2048 ||
                       desc.Width*desc.Height>1024*1024 || !stockWindow)return fail();
                    ++panelProbes_;
                }
            }
            tag={reinterpret_cast<std::uintptr_t>(this),generation_,0,0,stockWindow};
            if(SUCCEEDED(described) && desc.Width<=2048 && desc.Height<=2048 && desc.Width*desc.Height<=1024*1024 && (bytesPerPixel(desc.Format) || (desc.Format==D3DFMT_DXT1 && (desc.Width==32 || desc.Width==16) && desc.Height==desc.Width)) && !(desc.Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DEPTHSTENCIL))) {
                const bool candidate=std::any_of(sources_.begin(),sources_.end(),[&](const Source& source){return !source.style.pixels.empty() && dimensions(source.image,desc.Width,desc.Height);});
                const bool panelCandidate=hasPanels() && desc.Width>=16 && desc.Height>=20;
                const auto actual=(candidate || panelCandidate) ? readTexture(texture,desc):SkinImage{};
                if(!actual.pixels.empty()) {
                    const auto bpp=bytesPerPixel(desc.Format);
                    const unsigned tolerance=desc.Format==D3DFMT_A4R4G4B4 ? 17: bpp==2 ? 8:0;
                    const Source* recognized=nullptr;int recognizedMode=0;bool deferred=false;
                    for(int mode=0;mode<4 && !recognized;++mode) {
                        for(const auto& source:sources_) {
                            const auto& image=source.image;
                            if(source.style.pixels.empty() || !dimensions(image,desc.Width,desc.Height))continue;
                            if(mode && image.width==desc.Width && image.height==desc.Height)continue;
                            bool match=false;
                            if(mode==3) {
                                const auto* variant=nativeVariant(device,source,desc,deferred);
                                match=variant && matches(*variant,actual,0,0);
                            } else match=matches(image,actual,skinMenuIcon(source.name) ? std::max(tolerance,2u):tolerance,mode);
                            if(match){recognized=&source;recognizedMode=mode;break;}
                        }
                    }
                    bool inventory=false,rootWindow=false,chatFrame=false;
                    auto panel=!recognized && panelCandidate ? composedPanel(actual,tolerance,inventory,rootWindow):SkinImage{};
                    if(!recognized && panel.pixels.empty()) {
                        panel=chatComposite(actual,tolerance);
                        chatFrame=rootWindow=!panel.pixels.empty();
                    }
                    if(!recognized && panel.pixels.empty() && deferred)return fail();
                    traceTexture(desc,actual,recognized ? std::string_view(recognized->name):panel.pixels.empty() ? "unmatched":"composed-frame",stockWindow);
                    D3DLOCKED_RECT lock{};
                    if(recognized || !panel.pixels.empty()) {
                        const auto& image=recognized ? recognized->style:panel;
                        const auto width=desc.Width,height=desc.Height;
                        // Pretransformed XYZRHW draws do not apply fixed-function
                        // texture transforms. Match the native upload dimensions
                        // and occupied rectangle instead, retaining its exact UVs.
                        const auto usedWidth=!recognized || recognizedMode ? width:recognized->image.width;
                        const auto usedHeight=!recognized || recognizedMode ? height:recognized->image.height;
                        IDirect3DTexture9* replacement=nullptr;DWORD flags=0;
                        if(FAILED(device->CreateTexture(width,height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&replacement,nullptr))) {
                            flags=D3DLOCK_DISCARD;
                            device->CreateTexture(width,height,1,D3DUSAGE_DYNAMIC,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&replacement,nullptr);
                        }
                        if(replacement) {
                            if(SUCCEEDED(replacement->LockRect(0,&lock,nullptr,flags))) {
                                for(unsigned y=0;y<height;++y) {
                                    auto* row=static_cast<char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch;std::memset(row,0,width*4);
                                    if(y<usedHeight)for(unsigned x=0;x<usedWidth;++x) {
                                        const auto pixel=themePixel(scaledPixel(image,x,y,usedWidth,usedHeight,recognizedMode>=2));
                                        std::memcpy(row+x*4,&pixel,4);
                                    }
                                }
                                unsigned visible=0,dark=0;for(auto pixel:image.pixels)if((pixel>>24)>=32){++visible;if(((pixel>>16)&255)+((pixel>>8)&255)+(pixel&255)<300)++dark;}
                                replacement->UnlockRect(0);
                                const auto bytes=std::size_t(width)*height*4;
                                const auto slot=reserveReplacement(bytes);
                                const auto version=++useClock_;
                                const bool darkStyle=baseSkin_==GameSkin::Gold;
                                const bool surface=darkStyle && (!recognized || inventoryTool(recognized->name) || legacyTaskbar(recognized->name) || recognized->name.starts_with("wndchatedit") ||
                                    (baseSkin_==GameSkin::Gold && recognized->name=="buttstart.bmp"));
                                // Fixed message boxes are uploaded as ready-made bitmaps.
                                // They own text and title bounds just like composed frames.
                                const bool status=recognized && darkStyle && !mint_ && recognized->name.starts_with("wndstatus");
                                if(status || (recognized && fixedWindowArt(recognized->name)))rootWindow=true;
                                const bool windowLabels=(rootWindow && !inventory && !chatFrame) ||
                                    (recognized && recognized->name.starts_with("wndnewcharacter"));
                                const auto labels=status ? LabelScope::TitleOnly : windowLabels ? LabelScope::Window : LabelScope::None;
                                const bool taskbarButton=recognized && recognized->name=="buttstart.bmp";
                                replacements_[slot]={replacement,recognized && recognized->name.starts_with("icon_cooltime_"),visible && dark*2>visible,rootWindow || (recognized && (recognized->name=="wndtaskmenu.tga" || recognized->name.starts_with("wndnewcharacter"))),
                                                     surface,taskbarButton,inventory,recognized && legacyTaskbar(recognized->name),labels,recognized && !inventoryTool(recognized->name) && (recognized->name.starts_with("butt") || recognized->name.starts_with("butitem")) && visible && dark*2<=visible,bytes,version,version,0,0,{},0};
                                replacements_[slot].usedWidth=usedWidth;replacements_[slot].usedHeight=usedHeight;
                                if(recognized && legacyTaskbar(recognized->name)) {
                                    const auto centers=taskbarCenters(recognized->image);
                                    for(unsigned i=0;i<centers.size();++i)
                                        if((i && centers[i]-centers[i-1]==32) || (i+1<centers.size() && centers[i+1]-centers[i]==32))
                                            replacements_[slot].regularSlots.push_back(centers[i]-15);
                                    replacements_[slot].layoutWidth=recognized->image.width;
                                }
                                replacementBytes_+=bytes;tag.index=slot+1;tag.version=version;
                            }else replacement->Release();
                        }
                    }
                }else if(candidate || panelCandidate)traceTexture(desc,{},"unreadable");
            }else if(SUCCEEDED(described))traceTexture(desc,{},"unsupported");
            if(FAILED(base->SetPrivateData(TagKey,&tag,sizeof tag,0)))return fail();
        }
        lastStockWindow_=tag.stockWindow;
        if(!tag.index || tag.index>replacements_.size())return fail();
        auto& replacement=replacements_[tag.index-1];
        if(replacement.taskbarButton && (!state || !taskbarButtonDraw(device,*state,vertices,count,stride))) {
            if(baseSkin_!=GameSkin::Gold || goldStartCaption_.pixels.empty())return fail();
            D3DSURFACE_DESC desc{},cached{};replacement.texture->GetLevelDesc(0,&desc);
            if(startCaptionTexture_ && (FAILED(startCaptionTexture_->GetLevelDesc(0,&cached)) || cached.Width!=desc.Width || cached.Height!=desc.Height || startCaptionWidth_!=replacement.usedWidth || startCaptionHeight_!=replacement.usedHeight)) {
                startCaptionTexture_->Release();startCaptionTexture_=nullptr;
            }
            if(!startCaptionTexture_) {
                DWORD flags=0;
                if(FAILED(device->CreateTexture(desc.Width,desc.Height,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&startCaptionTexture_,nullptr))) {
                    flags=D3DLOCK_DISCARD;
                    if(FAILED(device->CreateTexture(desc.Width,desc.Height,1,D3DUSAGE_DYNAMIC,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&startCaptionTexture_,nullptr)))return fail();
                }
                D3DLOCKED_RECT lock{};
                if(FAILED(startCaptionTexture_->LockRect(0,&lock,nullptr,flags))){startCaptionTexture_->Release();startCaptionTexture_=nullptr;return fail();}
                for(unsigned y=0;y<desc.Height;++y)for(unsigned x=0;x<desc.Width;++x) {
                    const auto pixel=x<replacement.usedWidth && y<replacement.usedHeight ?
                        themePixel(scaledPixel(goldStartCaption_,x,y,replacement.usedWidth,replacement.usedHeight,false)):0u;
                    std::memcpy(static_cast<char*>(lock.pBits)+y*lock.Pitch+x*4,&pixel,4);
                }
                startCaptionTexture_->UnlockRect(0);
                startCaptionWidth_=replacement.usedWidth;startCaptionHeight_=replacement.usedHeight;
            }
            if(FAILED(device->SetTexture(0,startCaptionTexture_)))return fail();
            lastLightControl_=true;replacement.used=++useClock_;return owned.release();
        }
        if(FAILED(device->SetTexture(0,replacement.texture)))return fail();
        replacement.used=++useClock_;
        lastCooldown_=replacement.cooldown;
        lastDark_=replacement.dark;
        lastWindow_=replacement.window;
        if(lastWindow_ && lastDark_) {
            auto end=textRoots_.begin()+textRootCount_;
            auto found=std::find_if(textRoots_.begin(),end,[&](const auto& entry){return entry.texture==base;});
            if(found!=end)*found={base,tag.index,tag.version};
            else if(textRootCount_<textRoots_.size())textRoots_[textRootCount_++]={base,tag.index,tag.version};
        }
        lastInventory_=replacement.inventory;
        lastLabels_=replacement.labels;lastLightControl_=replacement.lightControl;
        if(replacement.taskbar) {
            actionBarDraw_=true;regularSlotBoxes_.clear();std::array<float,4> bounds{};
            if(nativeGamePanelBounds(base,bounds) && std::abs(bounds[2]-bounds[0]-replacement.layoutWidth)<=1)
                for(auto x:replacement.regularSlots)regularSlotBoxes_.push_back({bounds[0]+x,bounds[1]+10,bounds[0]+x+32,bounds[1]+42});
        }
        if(state && replacement.surface)enableSurfaceBlend(device,*state);
        return owned.release();
    }
    void begin(IDirect3DDevice9* device,GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) {
        nativeTextPanel(device);
        if(baseSkin_==GameSkin::Gold && nativeGameMessageText(device,messageRegion_)) {
            registerDark(messageRegion_);tooltipRegion_={};
        }
        if((baseSkin_==GameSkin::Gold || baseSkin_==GameSkin::Original) && nativeGameHotkeyText(device) && screenDraw(device)) {
            applyTextShader(device,state,false,false,true);return;
        }
        if(baseSkin_==GameSkin::Gold && nativeGamePenyaText(device) && screenDraw(device)) {
            applyTextShader(device,state,false,true,false,true);return;
        }
        if(actionButton(device,state))return;
        if(plainPanel(device,state,vertices,count,stride))return;
        state.original=apply(device,&state,vertices,count,stride);
        if(baseSkin_!=GameSkin::Gold)return;
        if((!state.original && lastStockWindow_) || (state.original && lastWindow_)) {
            regionCount_=0;lightRegionCount_=0;tooltipRegion_={};messageRegion_={};
            pennyRegion_={};itemGrids_={};
            labelRegion_={};
            actionBarDraw_=false;regularSlotBoxes_.clear();cooldownSource_={};cooldownTarget_={};
        }
        if(baseSkin_==GameSkin::Gold && state.original && lastWindow_)
            nativeGameMessageBounds(state.original,messageRegion_);
        if(baseSkin_==GameSkin::Gold && state.original) {
            std::array<float,4> focus{};
            if(nativeGameFocusedEdit(state.original,focus))applyTextShader(device,state,false,false,false,false,&focus);
        }
        if(actionBarDraw_ && !state.original)fitActionIcon(device,state,vertices,count,stride);
        if(state.original && lastCooldown_)fitCooldown(state,vertices,count,stride);
        std::array<unsigned char,384*64> vertexBytes;
        bool copied=false;
        // Client window buffers are WRITEONLY. Use the verified native window
        // owning this texture rather than trying to read its GPU buffer or
        // guessing that the current viewport is the inventory rectangle.
        std::array<float,4> nativeBounds{};
        NativeItemGrids grids;
        const bool nativeRoot=state.original && lastDark_ && lastWindow_ && nativeGamePanelBounds(state.original,nativeBounds,&grids);
        if(nativeRoot) {
            // A scissor can cover only the edit child during a title draw.
            panelRegions(nativeBounds,lastInventory_,lastLabels_,grids);
        }
        if(nativeRoot && !vertices) {
            count=3;stride=24;vertexBytes.fill(0);
            const std::array<std::array<float,2>,3> points{{{nativeBounds[0],nativeBounds[1]},
                {nativeBounds[2],nativeBounds[1]},{nativeBounds[2],nativeBounds[3]}}};
            for(unsigned i=0;i<points.size();++i)std::memcpy(vertexBytes.data()+i*stride,points[i].data(),8);
            vertices=vertexBytes.data();copied=true;
        }
        if(state.original && lastDark_ && lastWindow_ && !vertices && count>=3 && count<=384) {
            IDirect3DVertexBuffer9* stream=nullptr;UINT offset=0,streamStride=0;
            if(SUCCEEDED(device->GetStreamSource(0,&stream,&offset,&streamStride)) && stream) {
                D3DVERTEXBUFFER_DESC desc{};DWORD fvf=0;
                const auto first=std::uint64_t(offset)+std::uint64_t(state.firstVertex)*streamStride;
                const auto size=std::uint64_t(count)*streamStride;
                void* data=nullptr;
                if(streamStride>=24 && streamStride<=64 && size<=vertexBytes.size() &&
                   SUCCEEDED(device->GetFVF(&fvf)) && (fvf&D3DFVF_POSITION_MASK)==D3DFVF_XYZRHW &&
                   SUCCEEDED(stream->GetDesc(&desc)) && !(desc.Usage&D3DUSAGE_WRITEONLY) && first+size<=desc.Size &&
                   SUCCEEDED(stream->Lock(UINT(first),UINT(size),&data,D3DLOCK_READONLY))) {
                    std::memcpy(vertexBytes.data(),data,std::size_t(size));stream->Unlock();
                    vertices=vertexBytes.data();stride=streamStride;copied=true;
                }
                stream->Release();
            }
        }
        if(state.original && (lastDark_ || lastLightControl_) && vertices && count>=3 && count<=384 && stride>=24 && stride<=64) {
            SIZE_T read=0;
            if(copied || (ReadProcessMemory(GetCurrentProcess(),vertices,vertexBytes.data(),std::size_t(count)*stride,&read) && read==std::size_t(count)*stride)) {
                std::array<float,4> box{1e9f,1e9f,-1e9f,-1e9f};bool valid=true;
                for(unsigned i=0;i<count;++i){float xy[2]{};std::memcpy(xy,vertexBytes.data()+i*stride,8);
                    if(!std::isfinite(xy[0]) || !std::isfinite(xy[1])){valid=false;break;}
                    box[0]=std::min(box[0],xy[0]);box[1]=std::min(box[1],xy[1]);box[2]=std::max(box[2],xy[0]);box[3]=std::max(box[3],xy[1]);}
                if(valid && box[2]>box[0] && box[3]>box[1]) {
                    if(!nativeRoot && lastWindow_ && lastDark_)panelRegions(box,lastInventory_,lastLabels_);
                    if(lastLabels_==LabelScope::TitleOnly)return;
                    DWORD scissor=0;RECT clip{};
                    if(SUCCEEDED(device->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor)) && scissor && SUCCEEDED(device->GetScissorRect(&clip))) {
                        box[0]=std::max(box[0],float(clip.left));box[1]=std::max(box[1],float(clip.top));box[2]=std::min(box[2],float(clip.right));box[3]=std::min(box[3],float(clip.bottom));
                    }
                    if(box[2]>box[0] && box[3]>box[1]) {
                        if(lastLightControl_) {
                            if(lightRegionCount_<lightRegions_.size())lightRegions_[lightRegionCount_++]=box;
                            return;
                        }
                        registerDark(box);
                    }
                }
            }
        } else if(state.original && lastDark_ && lastWindow_ && regionCount_<darkRegions_.size()) {
            // Some window backdrops use write-only buffers. Restrict contrast
            // to a native clip rather than guessing their on-screen bounds.
            DWORD scissor=0;RECT clip{};
            bool clipped=SUCCEEDED(device->GetRenderState(D3DRS_SCISSORTESTENABLE,&scissor)) && scissor && SUCCEEDED(device->GetScissorRect(&clip));
            if(!clipped) {
                D3DVIEWPORT9 viewport{};IDirect3DSurface9* target=nullptr;
                if(SUCCEEDED(device->GetViewport(&viewport)) && SUCCEEDED(device->GetRenderTarget(0,&target)) && target) {
                    D3DSURFACE_DESC info{};
                    if(SUCCEEDED(target->GetDesc(&info)) && (viewport.Width<info.Width || viewport.Height<info.Height)) {
                        clip={LONG(viewport.X),LONG(viewport.Y),LONG(viewport.X+viewport.Width),LONG(viewport.Y+viewport.Height)};
                        clipped=true;
                    }
                    target->Release();
                }
            }
            if(clipped && clip.right>clip.left && clip.bottom>clip.top && clip.right-clip.left<=820 && clip.bottom-clip.top<=700)
                panelRegions({float(clip.left),float(clip.top),float(clip.right),float(clip.bottom)},lastInventory_,lastLabels_);
        } else if(!state.original && regionCount_ && !ItemSlotDraw::active()) {
            const auto font=fontTexture(device);
            if(font!=FontTexture::None) applyTextShader(device,state,font==FontTexture::AlphaOnly,font==FontTexture::BakedInk);
        }
    }
private:
    bool actionButton(IDirect3DDevice9* device,GameSkinDrawState& state) {
        if(baseSkin_!=GameSkin::Gold || goldAction_.pixels.empty() || !screenDraw(device))return false;
        IDirect3DBaseTexture9* base=nullptr;if(FAILED(device->GetTexture(0,&base)) || !base)return false;
        std::unique_ptr<IDirect3DBaseTexture9,void(*)(IDirect3DBaseTexture9*)> owned(base,[](auto* p){p->Release();});
        D3DSURFACE_DESC info{};
        if(base->GetType()!=D3DRTYPE_TEXTURE || FAILED(static_cast<IDirect3DTexture9*>(base)->GetLevelDesc(0,&info)) ||
           info.Width!=32 || info.Height!=32 || !nativeGameActionButton(base))return false;
        if(!actionTexture_) {
            DWORD flags=0;
            if(FAILED(device->CreateTexture(32,32,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&actionTexture_,nullptr))) {
                flags=D3DLOCK_DISCARD;
                device->CreateTexture(32,32,1,D3DUSAGE_DYNAMIC,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&actionTexture_,nullptr);
            }
            D3DLOCKED_RECT lock{};
            if(!actionTexture_)return false;
            if(FAILED(actionTexture_->LockRect(0,&lock,nullptr,flags))){actionTexture_->Release();actionTexture_=nullptr;return false;}
            for(unsigned y=0;y<32;++y)for(unsigned x=0;x<32;++x) {
                const auto pixel=themePixel(scaledPixel(goldAction_,x,y,32,32,true));
                std::memcpy(static_cast<char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch+x*4,&pixel,4);
            }
            actionTexture_->UnlockRect(0);
        }
        if(FAILED(device->SetTexture(0,actionTexture_)))return false;
        state.original=owned.release();enableSurfaceBlend(device,state);return true;
    }
    void fitActionIcon(IDirect3DDevice9* device,GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) {
        if(baseSkin_!=GameSkin::Gold || !vertices || (count!=4 && count!=6) || (stride!=24 && stride!=28))return;
        DWORD fvf=0;if(FAILED(device->GetFVF(&fvf)) || (fvf&D3DFVF_POSITION_MASK)!=D3DFVF_XYZRHW)return;
        SIZE_T got=0;if(!ReadProcessMemory(GetCurrentProcess(),vertices,state.adjustedVertices.data(),count*stride,&got) || got!=count*stride)return;
        std::array<float,4> box{1e9f,1e9f,-1e9f,-1e9f};
        for(unsigned i=0;i<count;++i) {
            float xy[2];std::memcpy(xy,state.adjustedVertices.data()+i*stride,8);
            if(!std::isfinite(xy[0]) || !std::isfinite(xy[1]))return;
            box[0]=std::min(box[0],xy[0]);box[1]=std::min(box[1],xy[1]);box[2]=std::max(box[2],xy[0]);box[3]=std::max(box[3],xy[1]);
        }
        const float nativeWidth=box[2]-box[0],nativeHeight=box[3]-box[1];
        if(nativeWidth<30 || nativeWidth>34 || nativeHeight<30 || nativeHeight>34)return;
        float targetX=0,targetY=0,size=0;
        for(const auto& cell:regularSlotBoxes_)if(std::abs(box[0]+.5f-cell[0])<=2 && std::abs(box[1]+.5f-cell[1])<=3) {
            targetX=cell[0]+1.5f;targetY=cell[1]+1.5f;size=28;break;
        }
        if(!size) {
            std::array<float,2> origin{};if(!nativeGameActionOrigin(origin) || std::abs(box[1]+.5f-origin[1])>1)return;
            const int cell=int(std::lround((box[0]+.5f-origin[0])/28));
            if(cell<0 || cell>=5 || std::abs(box[0]+.5f-origin[0]-cell*28)>1)return;
            targetX=box[0]+1;targetY=box[1]+1;size=26;
        }
        IDirect3DBaseTexture9* base=nullptr;if(FAILED(device->GetTexture(0,&base)) || !base)return;
        D3DSURFACE_DESC info{};
        const bool icon=base->GetType()==D3DRTYPE_TEXTURE && SUCCEEDED(static_cast<IDirect3DTexture9*>(base)->GetLevelDesc(0,&info)) && (info.Width==32 || info.Width==64) && info.Height==info.Width;
        base->Release();if(!icon)return;
        std::array<float,4> uv{1e9f,1e9f,-1e9f,-1e9f};
        for(unsigned i=0;i<count;++i) {
            float value[2];std::memcpy(value,state.adjustedVertices.data()+i*stride+stride-8,8);
            if(!std::isfinite(value[0]) || !std::isfinite(value[1]))return;
            uv[0]=std::min(uv[0],value[0]);uv[1]=std::min(uv[1],value[1]);uv[2]=std::max(uv[2],value[0]);uv[3]=std::max(uv[3],value[1]);
        }
        // Item sprites can occupy a larger backing texture. Accept their full
        // or padded image, but never resize small glyphs from a shared atlas.
        if(std::abs(uv[0])>.001f || std::abs(uv[1])>.001f || uv[2]<.49f || uv[3]<.49f || uv[2]>1.001f || uv[3]>1.001f)return;
        for(unsigned i=0;i<count;++i) {
            float xy[2];std::memcpy(xy,state.adjustedVertices.data()+i*stride,8);
            if((xy[0]!=box[0] && xy[0]!=box[2]) || (xy[1]!=box[1] && xy[1]!=box[3]))return;
            xy[0]=targetX+(xy[0]-box[0])*(size/nativeWidth);xy[1]=targetY+(xy[1]-box[1])*(size/nativeHeight);
            std::memcpy(state.adjustedVertices.data()+i*stride,xy,8);
        }
        cooldownSource_=box;cooldownTarget_={targetX,targetY,targetX+size,targetY+size};
        state.adjusted=true;
    }
    void fitCooldown(GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) {
        if(!vertices || (count!=4 && count!=6) || (stride!=24 && stride!=28) || cooldownTarget_[2]<=cooldownTarget_[0])return;
        SIZE_T read=0;if(!ReadProcessMemory(GetCurrentProcess(),vertices,state.adjustedVertices.data(),count*stride,&read) || read!=count*stride)return;
        std::array<float,4> box{1e9f,1e9f,-1e9f,-1e9f};
        for(unsigned i=0;i<count;++i) {
            float xy[2];std::memcpy(xy,state.adjustedVertices.data()+i*stride,8);
            if(!std::isfinite(xy[0]) || !std::isfinite(xy[1]))return;
            box[0]=std::min(box[0],xy[0]);box[1]=std::min(box[1],xy[1]);box[2]=std::max(box[2],xy[0]);box[3]=std::max(box[3],xy[1]);
        }
        if(box[2]-box[0]<14 || box[2]-box[0]>18 || box[3]-box[1]<14 || box[3]-box[1]>18 ||
           box[0]<cooldownSource_[0]-2 || box[1]<cooldownSource_[1]-2 || box[2]>cooldownSource_[2]+2 || box[3]>cooldownSource_[3]+2)return;
        const unsigned col=(box[0]+box[2])/2>cooldownSource_[0]+16,row=(box[1]+box[3])/2>cooldownSource_[1]+16;
        const float half=(cooldownTarget_[2]-cooldownTarget_[0])/2;
        for(unsigned i=0;i<count;++i) {
            float xy[2];std::memcpy(xy,state.adjustedVertices.data()+i*stride,8);
            if((xy[0]!=box[0] && xy[0]!=box[2]) || (xy[1]!=box[1] && xy[1]!=box[3]))return;
            xy[0]=cooldownTarget_[0]+(col+(xy[0]==box[2]))*half;
            xy[1]=cooldownTarget_[1]+(row+(xy[1]==box[3]))*half;
            std::memcpy(state.adjustedVertices.data()+i*stride,xy,8);
        }
        state.adjusted=true;
    }
    void prepareBonusHeading(IDirect3DDevice9* device,int x,int y,const char* text) noexcept {
        // The jewellery tooltip prints a left-aligned placeholder in the rich
        // text run, then draws a centred bold caption at x and x+1. The first
        // run has already been submitted when TextOut identifies the caption.
        // Match only the client's CP1251 caption, including its terminator.
        constexpr char caption[]="\xc1\xee\xed\xf3\xf1 \xe2\xee\xe7\xe2\xfb\xf8\xe5\xed\xe8\xff";
        const auto& tip=tooltipRegion_;
        if(x<tip[0]+5 || y<tip[1]+3 || y+14>=tip[3] ||
           (bonusHeading_[1]==y && bonusHeading_[0]+1==x))return;
        char bytes[sizeof caption];SIZE_T got=0;
        if(!ReadProcessMemory(GetCurrentProcess(),text,bytes,sizeof bytes,&got) ||
           got!=sizeof bytes || std::memcmp(bytes,caption,sizeof bytes)!=0)return;
        // Limit the backing to one line inside the tooltip. Keep both native
        // bold passes, the preceding set bonus and the meter below untouched.
        const D3DRECT row{LONG(tip[0])+4,y,LONG(tip[2])-4,y+14};
        if(row.x2>row.x1 && SUCCEEDED(device->Clear(1,&row,D3DCLEAR_TARGET,0xff000000u,1,0)))
            bonusHeading_={x,y};
    }
    bool mapSurfaceInk(NativeSkinSurface& surface) noexcept {
        if(baseSkin_!=GameSkin::Gold || !tooltipFill_ || !tooltipEdge_)return false;
        const auto& box=surface.bounds;
        for(auto coordinate:box)if(!std::isfinite(coordinate))return false;
        const float width=box[2]-box[0],height=box[3]-box[1];
        if(width<0 || height<0 || width>1024 || height>900)return false;
        // RenderRadar adds a white 32px base before its four quarter masks.
        // Suppress only that exact fill inside the last verified hotbar icon.
        if(surface.color==0x78ffffff && !surface.outline && cooldownTarget_[2]>cooldownTarget_[0] &&
           box[2]-box[0]==32 && box[3]-box[1]==32 && std::abs(box[0]-cooldownSource_[0]-.5f)<=1 &&
           std::abs(box[1]-cooldownSource_[1]-1.5f)<=1){surface.color=0;return true;}
        const auto color=surface.color;const unsigned r=(color>>16)&255,g=(color>>8)&255,b=color&255;
        std::array<float,4> edit{};
        const bool neutral=std::max({r,g,b})-std::min({r,g,b})<=8;
        const bool cyan=b>r+20 && int(g)>=int(r)-8;
        const auto& tip=tooltipRegion_;
        // The native experience stripe can be narrower than the usual
        // minimum control size at low levels. Match its ink and row height.
        if(!mint_ && !surface.outline && (color&0xffffffu)==0x29cdfbu &&
           height>=11 && height<=14 && width>0 && containsBox(tip,box,1)) {
            progressFill_=box;
            surface.color=(color&0xff000000u)|0xf6cc4du;
            return true;
        }
        const bool stripe=cyan && containsBox(tip,box,2) &&
            ((width<=2 && height>=8 && (std::abs(box[0]-tip[0])<=2 || std::abs(box[2]-tip[2])<=2)) ||
             (height<=2 && width>=8 && (std::abs(box[1]-tip[1])<=2 || std::abs(box[3]-tip[3])<=2)));
        if(stripe){surface.color=themePixel(tooltipEdge_);return true;}
        // A caret can be a zero-width line. Selected text is painted one
        // glyph at a time and may touch the inner edge of the field.
        const bool selection=!surface.outline && height>=8 && height<=32 && neutral && r<100 &&
            nativeGameFocusedEdit(nullptr,edit) && containsBox(edit,box,2);
        if(!selection && (width<16 || height<12))return false;
        // A pale list backing is not an item tooltip. Treating it as one
        // turns every dark quantity stroke in the grid into light text.
        const bool gridBacking=!surface.outline && std::any_of(itemGrids_.boxes.begin(),itemGrids_.boxes.end(),[&](const auto& grid){
            return grid[2]>grid[0] && containsBox(box,grid,14) &&
                std::abs(width-(grid[2]-grid[0]))<=20 && std::abs(height-(grid[3]-grid[1]))<=24;
        });
        const bool context=color==0xc8000000u || (color&0xffffffu)==0x333c40u;
        const bool highlight=neutral && height<=32 && containsBox(tip,box,1) && height<tip[3]-tip[1];
        const bool fill=!selection && !highlight && (context || ((color>>24)>=128 && std::min({r,g,b})>=220 && std::max({r,g,b})-std::min({r,g,b})<=4));
        // A native UI outline may precede its fill or have a separately tiled
        // background. Its verified draw scope is sufficient; do not require a
        // previous plain-fill call to discover the cyan border.
        bool border=!fill && cyan && (surface.outline || tooltipRegion_[2]>tooltipRegion_[0]);
        if(!surface.outline)for(unsigned i=0;i<4 && border;++i)border=std::abs(box[i]-tooltipRegion_[i])<=2;
        if(!fill && !border && !highlight && !selection)return false;
        const auto art=themePixel(selection ? (box[2]-box[0]<=2 ? 0xfff6cc4du:0xff765c25u):highlight ? 0xff59451du:context ? (tooltipFill_&0xffffffu)|0xe8000000u:fill ? tooltipFill_:tooltipEdge_);
        surface.color=((fill ? std::max<unsigned>(art>>24,color>>24):(art>>24)*(color>>24)/255)<<24)|(art&0xffffffu);
        if(fill && !gridBacking) {
            bonusHeading_={};progressFill_={};
            tooltipRegion_=box;registerDark(box);
            for(unsigned i=0;i<lightRegionCount_;) {
                if(containsBox(box,lightRegions_[i]))lightRegions_[i]=lightRegions_[--lightRegionCount_];
                else ++i;
            }
        }
        return true;
    }
    static IDirect3DPixelShader9* compileShader(IDirect3DDevice9* device,const char* text,std::size_t length,const char* name) {
        D3DCAPS9 caps{};
        if(FAILED(device->GetDeviceCaps(&caps)) || caps.PixelShaderVersion<D3DPS_VERSION(3,0))return nullptr;
        const auto library=LoadLibraryExW(L"d3dcompiler_47.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);if(!library)return nullptr;
        const auto compile=reinterpret_cast<pD3DCompile>(GetProcAddress(library,"D3DCompile"));
        ID3DBlob* code=nullptr;ID3DBlob* errors=nullptr;IDirect3DPixelShader9* shader=nullptr;
        if(compile && SUCCEEDED(compile(text,length,name,nullptr,nullptr,"main","ps_3_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,&errors)))
            device->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()),&shader);
        if(code)code->Release();if(errors)errors->Release();FreeLibrary(library);
        return shader;
    }
    // RenderLine and some edit fills have no native rectangle callback. Use
    // pixel position only for these untextured, write-only screen primitives.
    bool bufferedSurface(IDirect3DDevice9* device,GameSkinDrawState& state,unsigned count) {
        const bool line=count==2 || count==5 || count==8;
        if(!line && count!=4 && count!=6)return false;
        std::array<float,4> edit{};
        const bool focused=nativeGameFocusedEdit(nullptr,edit);
        if(!focused && (!line || tooltipRegion_[2]<=tooltipRegion_[0]))return false;
        if(!surfaceAttempted_) {
            surfaceAttempted_=true;
            constexpr char code[]=R"(
float4 edit : register(c0);
float4 tip : register(c1);
float4 accent : register(c2);
float4 selection : register(c3);
float4 main(float4 ink:COLOR0,float2 position:VPOS):COLOR0 {
    if(edit.z>edit.x && all(position>=edit.xy-1) && all(position<edit.zw+1) &&
       max(ink.r,max(ink.g,ink.b))<.04 && ink.a>.95)
        return float4(accent.w>0 ? accent.rgb:selection.rgb,ink.a);
    if(accent.w>0 && tip.z>tip.x && ink.b>ink.r+.08 && ink.g>=ink.r-.035) {
        float2 edge=min(position-tip.xy,tip.zw-position-1);
        if(abs(min(edge.x,edge.y))<=2)return float4(accent.rgb,ink.a);
    }
    return ink;
})";
            surfaceShader_=compileShader(device,code,sizeof code-1,"FTools.GameSkinSurface");
        }
        if(!surfaceShader_ || FAILED(device->GetPixelShaderConstantF(0,state.constants,state.ShaderRegisters)))return false;
        float values[16]{};
        if(focused)std::copy(edit.begin(),edit.end(),values);
        std::copy(tooltipRegion_.begin(),tooltipRegion_.end(),values+4);
        const std::array colors{themePixel(tooltipEdge_),themePixel(0xff765c25)};
        for(unsigned i=0;i<2;++i)for(unsigned j=0;j<3;++j)values[8+4*i+j]=float((colors[i]>>(16-j*8))&255)/255.f;
        values[11]=line?1.f:0.f;
        state.textShader=true;
        device->SetPixelShaderConstantF(0,values,4);device->SetPixelShader(surfaceShader_);
        return true;
    }
    bool plainPanel(IDirect3DDevice9* device,GameSkinDrawState& state,const void* vertices,unsigned count,unsigned stride) {
        if(baseSkin_!=GameSkin::Gold || !tooltipFill_ || !tooltipEdge_)return false;
        DWORD fvf=0;if(FAILED(device->GetFVF(&fvf)) ||
           (fvf&~D3DFVF_TEX1)!=(D3DFVF_XYZRHW|D3DFVF_DIFFUSE))return false;
        IDirect3DBaseTexture9* texture=nullptr;
        if(FAILED(device->GetTexture(0,&texture)))return false;
        if(texture){texture->Release();return false;}
        IDirect3DPixelShader9* shader=nullptr;if(FAILED(device->GetPixelShader(&shader)))return false;
        if(shader){shader->Release();return false;}
        struct Vertex {float x,y,z,rhw;DWORD color;};std::array<Vertex,8> data{};SIZE_T got=0;
        NativeSkinSurface surface{};
        if(!vertices && nativeGameSurface(device,surface)) {
            // Native fills and outlines use WRITEONLY buffers. Their scoped
            // CPU arguments supply bounds/ink without reading GPU memory.
            const auto& b=surface.bounds;count=4;
            data={Vertex{b[0],b[1],0,1,surface.color},Vertex{b[2],b[1],0,1,surface.color},
                  Vertex{b[0],b[3],0,1,surface.color},Vertex{b[2],b[3],0,1,surface.color}};
        } else if(!vertices)return bufferedSurface(device,state,count);
        else {
            const auto expected=(fvf&D3DFVF_TEX1) ? 28u:20u;
            if(stride!=expected || count<2 || count>8)return false;
            std::array<unsigned char,8*28> bytes;
            if(!ReadProcessMemory(GetCurrentProcess(),vertices,bytes.data(),count*stride,&got) || got!=count*stride)return false;
            for(unsigned i=0;i<count;++i)std::memcpy(&data[i],bytes.data()+i*stride,sizeof(Vertex));
        }
        std::array<float,4> box{1e9f,1e9f,-1e9f,-1e9f};
        for(unsigned i=0;i<count;++i) {
            const auto& v=data[i];if(!std::isfinite(v.x) || !std::isfinite(v.y) || v.color!=data[0].color || v.rhw!=1.f)return false;
            box[0]=std::min(box[0],v.x);box[1]=std::min(box[1],v.y);box[2]=std::max(box[2],v.x);box[3]=std::max(box[3],v.y);
        }
        for(unsigned i=0;i<count;++i)if((data[i].x!=box[0] && data[i].x!=box[2]) || (data[i].y!=box[1] && data[i].y!=box[3]))return false;
        surface.bounds=box;surface.color=data[0].color;
        if(!surfaceInk(surface))return false;
        for(unsigned i=0;i<state.ColorStates.size();++i)if(FAILED(device->GetTextureStageState(0,state.ColorStates[i],&state.colorStage[i])))return false;
        if(FAILED(device->GetRenderState(D3DRS_TEXTUREFACTOR,&state.textureFactor)))return false;
        enableSurfaceBlend(device,state);if(!state.surfaceBlend)return false;
        state.plainSurface=true;
        device->SetRenderState(D3DRS_TEXTUREFACTOR,surface.color);
        device->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_SELECTARG1);
        device->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TFACTOR);
        device->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1);
        device->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_TFACTOR);
        return true;
    }
    enum class FontTexture { None, White, AlphaOnly, BakedInk };
    FontTexture fontTexture(IDirect3DDevice9* device) {
        DWORD fvf=0;if(FAILED(device->GetFVF(&fvf)) || (fvf&~D3DFVF_POSITION_MASK)!=(D3DFVF_DIFFUSE|D3DFVF_TEX1) || !screenDraw(device))return FontTexture::None;
        IDirect3DBaseTexture9* base=nullptr;if(FAILED(device->GetTexture(0,&base)) || !base)return FontTexture::None;
        std::unique_ptr<IDirect3DBaseTexture9,void(*)(IDirect3DBaseTexture9*)> owned(base,[](IDirect3DBaseTexture9* p){p->Release();});
        if(base->GetType()!=D3DRTYPE_TEXTURE)return FontTexture::None;
        constexpr GUID key={0x6570a794,0x6799,0x4ddd,{0x8e,0x7d,0xaf,0x90,0xa9,0xe9,0xf6,0xb7}};
        Tag tag{};DWORD size=sizeof tag;
        if(SUCCEEDED(base->GetPrivateData(key,&tag,&size)) && size==sizeof tag && tag.owner==reinterpret_cast<std::uintptr_t>(this) && tag.generation==generation_)return static_cast<FontTexture>(tag.index);
        if(fontProbes_>=8)return FontTexture::None;
        auto* texture=static_cast<IDirect3DTexture9*>(base);D3DSURFACE_DESC desc{};D3DLOCKED_RECT lock{};auto font=FontTexture::None;
        if(SUCCEEDED(texture->GetLevelDesc(0,&desc)) && desc.Width<=1024 && desc.Height<=1024 &&
           (bytesPerPixel(desc.Format) || desc.Format==D3DFMT_A8 || desc.Format==D3DFMT_A8L8 || desc.Format==D3DFMT_A4L4) &&
           !(desc.Usage&(D3DUSAGE_RENDERTARGET|D3DUSAGE_DEPTHSTENCIL)) && SUCCEEDED(texture->LockRect(0,&lock,nullptr,D3DLOCK_READONLY))) {
            ++fontProbes_;
            unsigned visible=0,bright=0;bool neutral=true,uniform=true,glyphPalette=true;std::uint32_t color=0;
            for(unsigned y=0;y<desc.Height;++y)for(unsigned x=0;x<desc.Width;++x) {
                const auto* row=static_cast<const unsigned char*>(lock.pBits)+ptrdiff_t(y)*lock.Pitch;
                std::uint32_t p;
                if(desc.Format==D3DFMT_A8) p=(std::uint32_t(row[x])<<24)|0xffffffu;
                else if(desc.Format==D3DFMT_A8L8) p=(std::uint32_t(row[x*2+1])<<24)|(row[x*2]*0x010101u);
                else if(desc.Format==D3DFMT_A4L4) p=(std::uint32_t((row[x]>>4)*17)<<24)|((row[x]&15)*0x111111u);
                else p=unpack(row+x*bytesPerPixel(desc.Format),desc.Format);
                if((p>>24)<32)continue;
                if(!visible)color=p&0xffffffu;
                ++visible;
                const int r=(p>>16)&255,g=(p>>8)&255,b=p&255;
                if(std::max({r,g,b})-std::min({r,g,b})>3)neutral=false;
                if(std::abs(r-int((color>>16)&255))>3 || std::abs(g-int((color>>8)&255))>3 || std::abs(b-int(color&255))>3)uniform=false;
                if(r>=180)++bright;
                if(std::max({r,g,b})-std::min({r,g,b})>18 && !(b>r+16 && b>g+8))glyphPalette=false;
            }
            texture->UnlockRect(0);
            // The font cache is populated on demand, sometimes after
            // the first draw. Never permanently reject a blank atlas.
            if(visible<8)return FontTexture::None;
            if(neutral && visible>=32 && bright*3>=visible && visible<desc.Width*desc.Height*9/10)
                font=desc.Format==D3DFMT_A8 ? FontTexture::AlphaOnly:FontTexture::White;
            else if((uniform || glyphPalette) && visible>=8 && visible<desc.Width*desc.Height/2 && desc.Width>=256 && desc.Height>=128)
                font=FontTexture::BakedInk;
        }
        tag={reinterpret_cast<std::uintptr_t>(this),generation_,static_cast<unsigned>(font),0};base->SetPrivateData(key,&tag,sizeof tag,0);return font;
    }
    void applyTextShader(IDirect3DDevice9* device,GameSkinDrawState& state,bool alphaOnly,bool bakedInk=false,bool hotkey=false,bool penya=false,const std::array<float,4>* focus=nullptr) {
        DWORD colorOp=0,alphaOp=0,arg1=0,arg2=0,alpha1=0,alpha2=0;
        if(FAILED(device->GetTextureStageState(0,D3DTSS_COLOROP,&colorOp)) || colorOp!=D3DTOP_MODULATE ||
           FAILED(device->GetTextureStageState(0,D3DTSS_ALPHAOP,&alphaOp)) ||
           FAILED(device->GetTextureStageState(0,D3DTSS_ALPHAARG1,&alpha1)) || FAILED(device->GetTextureStageState(0,D3DTSS_ALPHAARG2,&alpha2)) ||
           FAILED(device->GetTextureStageState(0,D3DTSS_COLORARG1,&arg1)) || FAILED(device->GetTextureStageState(0,D3DTSS_COLORARG2,&arg2)) ||
           !((arg1==D3DTA_TEXTURE && arg2==D3DTA_DIFFUSE) || (arg2==D3DTA_TEXTURE && arg1==D3DTA_DIFFUSE)))return;
        const bool textureAlpha=(alphaOp==D3DTOP_SELECTARG1 && alpha1==D3DTA_TEXTURE)||(alphaOp==D3DTOP_SELECTARG2 && alpha2==D3DTA_TEXTURE);
        const bool modulatedAlpha=alphaOp==D3DTOP_MODULATE && ((alpha1==D3DTA_TEXTURE && alpha2==D3DTA_DIFFUSE)||(alpha2==D3DTA_TEXTURE && alpha1==D3DTA_DIFFUSE));
        if(!textureAlpha && !modulatedAlpha)return;
        IDirect3DPixelShader9* current=nullptr;if(FAILED(device->GetPixelShader(&current)))return;
        if(current){current->Release();return;}
        if(!shaderAttempted_) {
            shaderAttempted_=true;
            constexpr char shader[]=R"(
sampler2D image : register(s0);
float4 areas[32] : register(c0);
float4 control : register(c32);
float4 penny : register(c33);
float4 labels : register(c34);
float4 hotkeys : register(c35);
float4 lightControls[32] : register(c36);
float4 tooltip : register(c68);
float4 message : register(c69);
float4 focusedEdit : register(c70);
float4 accent : register(c71);
float4 senderInk : register(c72);
float4 focusInk : register(c73);
float4 progress : register(c74);
float4 vendor : register(c75);
float4 itemGrids[3] : register(c76);
float3 mintColor(float3 rgb) {
    float warm=min(rgb.r-rgb.b,2*(rgb.g-rgb.b))*255;
    float amount=saturate((warm-3)/30);
    float light=dot(rgb,float3(.2126,.7152,.0722));
    float3 metal=light<.64 ? lerp(float3(4,10,8),float3(104,187,159),light/.64)/255
        : lerp(float3(104,187,159),float3(209,244,231),(light-.64)/.36)/255;
    return lerp(rgb,metal,amount);
}
float4 main(float2 uv:TEXCOORD0,float4 ink:COLOR0,float2 position:VPOS):COLOR0 {
    float4 texel=tex2D(image,uv);
    float4 result=texel*ink;
    if(control.z>0.5) result.a=texel.a;
    if(focusedEdit.z>focusedEdit.x) {
        float2 edge=min(position-focusedEdit.xy,focusedEdit.zw-position-1);
        if(min(edge.x,edge.y)>=1 && min(edge.x,edge.y)<2 && result.a>0.5)
            result.rgb=focusInk.rgb;
        return result;
    }
    if(hotkeys.x>0.5) {
        // This scope is the verified taskbar F-key TextOut call only. Keep
        // glyph coverage and metrics; remove the native blue title-font ink.
        float shade=min(result.r,min(result.g,result.b));
        result.rgb=accent.rgb*shade;
        return result;
    }
    if(hotkeys.y>0.5) {
        result.rgb=accent.rgb*max(result.r,max(result.g,result.b));
        return result;
    }
    for(int light=0;light<32;++light) {
        if(light>=hotkeys.z)break;
        if(position.x>=lightControls[light].x && position.y>=lightControls[light].y &&
           position.x<=lightControls[light].z && position.y<=lightControls[light].w)return result;
    }
    float3 lettering=control.w>0.5 ? result.rgb:ink.rgb;
    bool popup=tooltip.z>tooltip.x && all(position>=tooltip.xy) && all(position<tooltip.zw);
    if(popup && all(position>=progress.xy) && all(position<progress.zw)) {
        result.rgb=float3(43,27,6)/255;
        return result;
    }
    if(!popup) {
        [unroll] for(int slot=0;slot<3;++slot) {
            float4 grid=itemGrids[slot];
            if(grid.z>grid.x && all(position>=grid.xy-2) && all(position<grid.zw+2))return result;
        }
    }
    if(!popup && position.y>=vendor.y && position.y<vendor.w &&
       ((position.x>=vendor.x && position.x<vendor.z) ||
        (position.x>=vendor.x+220 && position.x<vendor.z+220)))return result;
    bool inPanel=labels.z>labels.x && all(position>=labels.xy) && all(position<labels.zw);
    if(!popup && inPanel && position.y<labels.y+20) {
        // Native TextOut may have already tinted the pen. Recover the face
        // from the atlas so a blue halo never inherits the gold face tint.
        if(hotkeys.w==1) {
            float3 face=float3(255,220,121)/255;
            float3 edge=float3(54,26,8)/255;
            float light=min(texel.r,min(texel.g,texel.b));
            bool facePen=all(ink.rgb>.85) || all(abs(ink.rgb-face)<.01);
            result.rgb=lerp(edge,face,facePen ? saturate((light-.54)/.46):0);
            return result;
        }
        float3 glyph=result.rgb;
        float dim=min(glyph.r,min(glyph.g,glyph.b));
        if((glyph.b>glyph.r+.045 && glyph.b>glyph.g+.03) || dim<.86) {
            result.rgb=lerp(float3(.51,.28,.025),float3(1,.79,.12),saturate(dim*1.65));
            if(hotkeys.w>1.5)result.rgb=mintColor(result.rgb);
        }
        return result;
    }
    if(!popup && message.z>message.x && all(position>=message.xy) && all(position<message.zw)) {
        // Rich text can bypass TextOut. Use the original pen before the
        // atlas and the general dark-panel contrast pass alter the hue.
        float3 pen=ink.rgb;
        if(max(pen.r,max(pen.g,pen.b))>.95 && min(pen.r,min(pen.g,pen.b))>.95)pen=lettering;
        if(pen.r>pen.g+.25 && pen.r>pen.b+.25) {
            result.rgb=senderInk.rgb;return result;
        }
        if((pen.b>pen.r+.25 && pen.b>pen.g+.08) ||
           (abs(pen.r-pen.b)<.04 && abs(pen.g-pen.b)<.04 && pen.r>.1 && pen.r<.92)) {
            result.rgb=float3(120,216,255)/255;return result;
        }
        if(max(lettering.r,max(lettering.g,lettering.b))-min(lettering.r,min(lettering.g,lettering.b))>.08) {
            if(hotkeys.w>1.5)result.rgb=mintColor(lettering);
            return result;
        }
    }
    if(hotkeys.w>0.5 && tooltip.z>tooltip.x && position.x>=tooltip.x && position.x<tooltip.z &&
       position.y>=tooltip.y && position.y<tooltip.w) {
        float shade=(control.y>0.5 || control.w>0.5) ? 1:texel.r;
        if(lettering.r>lettering.g+32.0/255 && lettering.b>lettering.g+32.0/255) {
            result.rgb=float3(141,221,120)/255*shade;return result;
        }
        if(lettering.b>lettering.r+32.0/255 && lettering.b>lettering.g+12.0/255) {
            result.rgb=accent.rgb*shade;return result;
        }
    }
    // List selection is a vertex color, even when the font atlas also
    // contains dark glyphs. Do not lose that signal in the texture product.
    if(!popup && inPanel && ((ink.b>.37 && ink.b>max(ink.r,ink.g)+.25) ||
       (lettering.b>.37 && lettering.b>max(lettering.r,lettering.g)+.25))) {
        result.rgb=focusInk.rgb;return result;
    }
    if(labels.z>labels.x && lettering.b>lettering.r+.12 && lettering.b>lettering.g+.08 &&
       position.x>=labels.x && position.x<=labels.z && position.y>=labels.y && position.y<=labels.w) {
        result.rgb=accent.rgb*((control.y>0.5 || control.w>0.5) ? 1:texel.r);return result;
    }
    if(penny.z>penny.x && lettering.b>lettering.r+0.12 && lettering.g>lettering.r+0.08 && lettering.b>=lettering.g &&
       position.x>=penny.x && position.x<=penny.z && position.y>=penny.y && position.y<=penny.w) {
        result.rgb=accent.rgb*((control.y>0.5 || control.w>0.5) ? 1:texel.r);
        return result;
    }
    float high=max(lettering.r,max(lettering.g,lettering.b)),low=min(lettering.r,min(lettering.g,lettering.b));
    // Edit strings and title fonts may bypass the native TextOut path.
    // Handle blue pen colors and glyphs with a baked per-pixel blue halo.
    bool blue=lettering.b>lettering.r+.12 && lettering.b>lettering.g+.06;
    if((high<0.65 && high-low<0.08) || blue) {
        for(int i=0;i<32;++i) {
            if(i>=control.x)break;
            if(position.x>=areas[i].x && position.y>=areas[i].y && position.x<=areas[i].z && position.y<=areas[i].w) {
                if(blue) {
                    float shade=(control.y>0.5 || control.w>0.5) ? 1:texel.r;
                    result.rgb=accent.rgb*shade;break;
                }
                result.rgb=((control.y>0.5 || control.w>0.5) ? float3(1,1,1):texel.rgb)*(high<0.08 ? 1:0.86);break;
            }
        }
    }
    if(hotkeys.w>1.5 && min(lettering.r-lettering.b,2*(lettering.g-lettering.b))>3.0/255) {
        for(int i=0;i<32;++i) {
            if(i>=control.x)break;
            if(position.x>=areas[i].x && position.y>=areas[i].y && position.x<=areas[i].z && position.y<=areas[i].w) {
                float shade=(control.y>0.5 || control.w>0.5) ? 1:texel.r;
                result.rgb=mintColor(lettering)*shade;break;
            }
        }
    }
    return result;
})";
            textShader_=compileShader(device,shader,sizeof shader-1,"FTools.GameSkinText");
        }
        if(!textShader_ || FAILED(device->GetPixelShaderConstantF(0,state.constants,state.ShaderRegisters)))return;
        float values[GameSkinDrawState::ShaderRegisters*4]{};
        std::memcpy(values,darkRegions_.data(),regionCount_*sizeof darkRegions_[0]);values[32*4]=float(regionCount_);
        values[32*4+1]=alphaOnly ? 1.f:0.f;
        values[32*4+2]=textureAlpha ? 1.f:0.f;
        values[32*4+3]=bakedInk ? 1.f:0.f;
        values[35*4]=hotkey ? 1.f:0.f;values[35*4+1]=penya ? 1.f:0.f;values[35*4+2]=float(lightRegionCount_);
        values[35*4+3]=baseSkin_==GameSkin::Gold ? (mint_ ? 2.f:1.f):0.f;
        const std::array inks{baseSkin_==GameSkin::Original ? 0xffa45d3cu:themePixel(0xffffc95e),themePixel(0xffffce72),themePixel(0xfff6cc4d)};
        for(unsigned i=0;i<inks.size();++i)for(unsigned j=0;j<3;++j)values[(71+i)*4+j]=float((inks[i]>>(16-j*8))&255)/255.f;
        std::memcpy(values+36*4,lightRegions_.data(),lightRegionCount_*sizeof lightRegions_[0]);
        std::copy(tooltipRegion_.begin(),tooltipRegion_.end(),values+68*4);
        std::copy(messageRegion_.begin(),messageRegion_.end(),values+69*4);
        if(focus)std::copy(focus->begin(),focus->end(),values+70*4);
        state.textShader=true;
        std::copy(progressFill_.begin(),progressFill_.end(),values+74*4);
        const auto icons=vendorIcons();
        std::copy(icons.begin(),icons.end(),values+75*4);
        std::memcpy(values+76*4,itemGrids_.boxes.data(),sizeof itemGrids_.boxes);
        std::copy(pennyRegion_.begin(),pennyRegion_.end(),values+33*4);
        std::copy(labelRegion_.begin(),labelRegion_.end(),values+34*4);
        device->SetPixelShaderConstantF(0,values,state.ShaderRegisters);device->SetPixelShader(textShader_);
    }
};
}
