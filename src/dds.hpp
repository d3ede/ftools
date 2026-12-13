#pragma once
#include <array>
#include <bit>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>
#include "icon_alpha.hpp"

namespace ftools {
struct IconPixels { uint32_t width=0,height=0; std::vector<uint32_t> pixels; };
// Bounded legacy DDS subset used by client item icons; first mip only.
// https://learn.microsoft.com/windows/win32/direct3ddds/dx-graphics-dds-pguide
inline std::optional<IconPixels> decodeDds(std::span<const unsigned char> data,unsigned limit=512,bool clean=true) {
    if(!limit || limit>2048 || data.size()<128 || data.size()>(limit>512?16u:2u)*1024*1024) return std::nullopt;
    auto u32=[&](size_t p) { return uint32_t(data[p])|(uint32_t(data[p+1])<<8)|(uint32_t(data[p+2])<<16)|(uint32_t(data[p+3])<<24); };
    auto u16=[&](size_t p) { return uint16_t(data[p]|(uint16_t(data[p+1])<<8)); };
    if(u32(0)!=0x20534444 || u32(4)!=124 || u32(76)!=32 || u32(112)!=0 || u32(24)>1) return std::nullopt;
    const uint32_t width=u32(16),height=u32(12),flags=u32(80),format=u32(84);
    if(!width || !height || width>limit || height>limit) return std::nullopt;
    IconPixels result{width,height,std::vector<uint32_t>(width*height)};
    if(flags&4) {
        const bool dxt1=format==0x31545844,dxt3=format==0x33545844,dxt5=format==0x35545844;
        if(!dxt1 && !dxt3 && !dxt5) return std::nullopt;
        const size_t block=dxt1 ? 8 : 16;
        if(data.size()<128+((width+3)/4)*((height+3)/4)*block) return std::nullopt;
        size_t offset=128;
        auto rgb=[](uint16_t c) { return std::array<uint32_t,3>{((c>>11)&31u)*255/31,((c>>5)&63u)*255/63,(c&31u)*255/31}; };
        for(uint32_t by=0;by<height;by+=4) for(uint32_t bx=0;bx<width;bx+=4,offset+=block) {
            const size_t colors=offset+(dxt1 ? 0 : 8);
            const uint16_t c0=u16(colors),c1=u16(colors+2);
            std::array<std::array<uint32_t,3>,4> palette{rgb(c0),rgb(c1)};
            for(size_t c=0;c<3;++c) {
                palette[2][c]=(c0>c1 || !dxt1) ? (2*palette[0][c]+palette[1][c])/3 : (palette[0][c]+palette[1][c])/2;
                palette[3][c]=(c0>c1 || !dxt1) ? (palette[0][c]+2*palette[1][c])/3 : 0;
            }
            std::array<uint32_t,8> alpha{}; uint64_t alphaBits=0;
            if(dxt5) {
                alpha[0]=data[offset]; alpha[1]=data[offset+1];
                if(alpha[0]>alpha[1]) for(unsigned i=2;i<8;++i) alpha[i]=((8-i)*alpha[0]+(i-1)*alpha[1])/7;
                else { for(unsigned i=2;i<6;++i) alpha[i]=((6-i)*alpha[0]+(i-1)*alpha[1])/5; alpha[6]=0; alpha[7]=255; }
                for(unsigned i=0;i<6;++i) alphaBits|=uint64_t(data[offset+2+i])<<(8*i);
            }
            const uint32_t colorBits=u32(colors+4);
            for(unsigned p=0;p<16;++p) {
                const uint32_t x=bx+p%4,y=by+p/4;
                if(x>=width || y>=height) continue;
                const auto index=(colorBits>>(2*p))&3;
                uint32_t a=(dxt1 && c0<=c1 && index==3) ? 0 : 255;
                if(dxt3) a=((data[offset+p/2]>>((p%2)*4))&15)*17;
                if(dxt5) a=alpha[(alphaBits>>(3*p))&7];
                const auto& c=palette[index]; result.pixels[y*width+x]=(a<<24)|(c[0]<<16)|(c[1]<<8)|c[2];
            }
        }
    } else {
        const uint32_t bits=u32(88),red=u32(92),green=u32(96),blue=u32(100),alpha=u32(104);
        if(!(flags&0x40) || (bits!=16 && bits!=24 && bits!=32) || !red || !green || !blue ||
           (red&green) || (red&blue) || (green&blue) || (alpha&(red|green|blue))) return std::nullopt;
        const auto validMask=[&](uint32_t mask) {
            if(!mask) return true;
            if(bits<32 && (mask>>bits)) return false;
            const auto shifted=mask>>std::countr_zero(mask);
            return (shifted&(shifted+1))==0;
        };
        if(!validMask(red) || !validMask(green) || !validMask(blue) || !validMask(alpha)) return std::nullopt;
        size_t stride=width*(bits/8);
        if(u32(8)&8) { if(u32(20)<stride || u32(20)>stride+4096) return std::nullopt; stride=u32(20); }
        if(data.size()<128+stride*height) return std::nullopt;
        auto channel=[](uint32_t value,uint32_t mask,uint32_t fallback) {
            if(!mask) return fallback;
            const auto shift=std::countr_zero(mask); const uint32_t max=mask>>shift;
            return static_cast<uint32_t>((uint64_t((value&mask)>>shift)*255)/max);
        };
        for(uint32_t y=0;y<height;++y) for(uint32_t x=0;x<width;++x) {
            const size_t at=128+y*stride+x*(bits/8); uint32_t value=0;
            for(unsigned byte=0;byte<bits/8;++byte) value|=uint32_t(data[at+byte])<<(byte*8);
            const uint32_t r=channel(value,red,0),g=channel(value,green,0),b=channel(value,blue,0);
            uint32_t a=channel(value,alpha,255);
            if(!alpha && r==255 && g==0 && b==255) a=0; // native legacy icon color key
            result.pixels[y*width+x]=(a<<24)|(r<<16)|(g<<8)|b;
        }
    }
    if(clean)cleanItemIcon(result.pixels,width,height);
    return result;
}
}
