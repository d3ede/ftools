#pragma once
#include "game_skin.hpp"

namespace ftools {
// Pixel art at native control size. Dots are transparent black, including
// the padding sampled by bilinear filtering. Mint uses the same masks.
inline SkinImage inventoryControlArt(std::string_view name,const SkinImage& source) {
    constexpr std::string_view bin[]={
        ".......000000.......",
        "......07555530......",
        "......06000040......",
        "..0000076666500000..",
        ".078888877776655530.",
        "07666666655555444320",
        "05555555544444433320",
        ".000000000000000000.",
        "..0756665555444430..",
        "..0742353245323430..",
        "..0741252134213430..",
        "..0741252134213430..",
        "..0741252134213430..",
        "..0641252134213430..",
        "..0641252134213430..",
        "..064125213421340...",
        "..064125213421340...",
        "..054125213421340...",
        "..055345434433430...",
        "...07665555444330...",
        "....033333333320....",
        ".....0000000000.....",
    };
    constexpr std::string_view arrow[]={
        "....0....",
        "...070...",
        "..07860..",
        ".0787650.",
        "078777650",
        "066676540",
        "000565000",
        "..06540..",
        "..06540..",
        "..06540..",
        "..06540..",
        "..06540..",
        "..05540..",
        "..05530..",
        "..05530..",
        "..05430..",
        "..05430..",
        "..04320..",
        "...000...",
    };
    constexpr std::string_view purse[]={
        "....0000..0000...",
        "...067650765430..",
        "...057665654430..",
        "....0555544430...",
        ".....03333330....",
        "....0787776650...",
        ".....044443300...",
        "....0655444430...",
        "...076554444430..",
        "..07654445544430.",
        ".076544576644430.",
        ".0654456655544320",
        ".0654456655544320",
        ".0544445665443320",
        ".0544334454433320",
        "..04433333333220.",
        "...023333332220..",
        "....0000000000...",
    };
    constexpr unsigned colors[]={0x1b1108,0x382009,0x603910,0x936026,0xbc8231,0xdea746,0xf6cb67,0xffe399,0xfff9d5};
    SkinImage result{source.width,source.height,std::vector<std::uint32_t>(source.pixels.size())};
    const auto paint=[&](const auto& rows,unsigned left,unsigned top,unsigned state=0,bool flip=false) {
        for(unsigned y=0;y<std::size(rows);++y) {
            const auto row=rows[flip ? std::size(rows)-y-1:y];
            for(unsigned x=0;x<row.size();++x) {
                if(row[x]=='.')continue;
                const auto tone=unsigned(row[x]-'0');
                auto rgb=colors[tone];
                if(state==1 && tone)rgb=skinMix(rgb,0xfff6bb,.32f);
                if(state==2 && tone)rgb=skinMix(rgb,0x452a0b,.22f);
                if(state==3)rgb=skinMix(rgb,0x393631,.65f);
                result.pixels[(top+y+(state==2))*result.width+left+x]=0xff000000u|rgb;
            }
        }
    };
    if(name=="wndinventorygarbage.dds" && source.width==32 && source.height==32)
        paint(bin,6,5);
    else if(name=="wndinventoryalign.tga" && source.width==104 && source.height==26) {
        for(unsigned state=0;state<4;++state) {
            paint(arrow,state*26+3,3,state);
            paint(arrow,state*26+14,3,state,true);
        }
    } else if(name=="buttmoney.tga" && source.width==19 && source.height==20)
        paint(purse,1,1);
    else return source;
    return result;
}
}
