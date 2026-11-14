#include "dds.hpp"
#include <cassert>
#include <iostream>
using namespace ftools;
void transparentEdges() {
    constexpr unsigned width=7,height=7;
    std::array<uint32_t,width*height> p;
    p.fill(0xffff00ff); // opaque legacy color-key background
    for(unsigned y=1;y<6;++y) for(unsigned x=1;x<6;++x) p[y*width+x]=0xff228844;
    p[3*width+3]=0xfff708f7; // real near-pink detail, enclosed by opaque artwork
    p[width+1]=0xfff708ff; // quantized key touching the background
    p[width+2]=0xffff29ff; // green-channel key residue found in native 16-bit art
    p[width+3]=0xffe718ee;
    p[4*width]=0x00ff00ff; // already transparent key RGB must not bleed
    cleanItemIcon(p,width,height);
    assert(!(p[0]>>24) && !(p[width+1]>>24) && !(p[width+2]>>24) && !(p[width+3]>>24));
    assert(p[3*width+3]==0xfff708f7 && p[2*width+2]==0xff228844);
    assert((p[width+1]&0xffffff)==0x228844);
    // Straight-alpha bilinear interpolation at the green edge has green RGB,
    // with half coverage: no magenta and no replacement black fringe.
    const auto a=p[width+1],b=p[2*width+1];
    assert(((a>>24)+(b>>24))/2==127 && (a&0xffffff)==(b&0xffffff));
    auto once=p;cleanItemIcon(p,width,height);assert(p==once);
    std::array<uint32_t,4> empty{0xffff00ff,0xfff708ff,0x00ff00ff,0xfff700f7};
    cleanItemIcon(empty,2,2);for(auto pixel:empty) assert(pixel==0);
    std::array<uint32_t,4> alpha{0x00ff00ff,0x80123456,0xff123456,0x00112233};
    cleanItemIcon(alpha,2,2);assert(alpha[1]==0x80123456 && alpha[2]==0xff123456);
    assert(alpha[0]==0x00123456 && alpha[3]==0x00123456);
    auto saved=alpha;cleanItemIcon(alpha,3,2);assert(alpha==saved);
}
int main() {
    transparentEdges();
    std::vector<unsigned char> d(144);
    auto set=[&](size_t p,uint32_t v) { for(unsigned i=0;i<4;++i) d[p+i]=static_cast<unsigned char>(v>>(8*i)); };
    set(0,0x20534444); set(4,124); set(12,4); set(16,4); set(76,32); set(80,4); set(84,0x31545844);
    // DXT1 red/blue endpoints, each palette entry represented in the first row.
    d[128]=0; d[129]=0xf8; d[130]=0x1f; d[131]=0; d[132]=0xe4;
    auto image=decodeDds(d); assert(image && image->pixels[0]==0xffff0000 && image->pixels[1]==0xff0000ff);
    assert(image->pixels[2]==0xffaa0055 && image->pixels[3]==0xff5500aa);
    auto keyed=d;
    keyed[128]=0x3f;keyed[129]=0xf8;keyed[130]=0xe0;keyed[131]=0x07; // quantized magenta / green
    keyed[132]=4;keyed[133]=keyed[134]=keyed[135]=0;
    auto keyImage=decodeDds(keyed);
    assert(keyImage && keyImage->pixels[0]==0x0000ff00 && keyImage->pixels[1]==0xff00ff00);
    d[128]=0; d[129]=0; d[130]=0xff; d[131]=0xff;
    image=decodeDds(d); assert(image && (image->pixels[3]>>24)==0);
    // DXT3 explicit nibble alpha.
    set(84,0x33545844); d[128]=0x80; d[136]=0; d[137]=0xf8; d[138]=0x1f; d[139]=0; set(140,0);
    image=decodeDds(d); assert(image && (image->pixels[0]>>24)==0 && (image->pixels[1]>>24)==136);
    // DXT5 alpha endpoints plus the special transparent/opaque selectors.
    set(84,0x35545844); d[128]=10; d[129]=20; d[130]=0x3e; d[131]=0;
    image=decodeDds(d); assert(image && (image->pixels[0]>>24)==0 && (image->pixels[1]>>24)==255);
    // 24-bit icons use a magenta color key, with row padding respected.
    d.resize(144); set(80,0x40); set(84,0); set(88,24); set(92,0xff0000); set(96,0xff00); set(100,0xff); set(104,0);
    set(12,1); set(16,2); set(8,8); set(20,8);
    d[128]=255; d[129]=0; d[130]=255; d[131]=0; d[132]=255; d[133]=0;
    image=decodeDds(d); assert(image && image->pixels.size()==2 && image->pixels[0]==0x0000ff00 && image->pixels[1]==0xff00ff00);
    set(16,1); set(88,16); set(20,2); set(80,0x41); set(92,0x7c00); set(96,0x3e0); set(100,0x1f); set(104,0x8000);
    d[128]=0x1f; d[129]=0xfc;
    image=decodeDds(d); assert(image && (image->pixels[0]>>24)==0); // key applies despite declared alpha
    set(16,2); set(88,24); set(80,0x40); set(92,0xff0000); set(96,0xff00); set(100,0xff); set(104,0); set(20,8);
    set(20,5); assert(!decodeDds(d)); set(20,8);
    set(16,513); assert(!decodeDds(d)); set(16,2);
    set(112,0x200); assert(!decodeDds(d)); set(112,0);
    set(92,0xff01); assert(!decodeDds(d)); set(92,0xff0000);
    d.resize(132); assert(!decodeDds(d));
    for(size_t size=0;size<128;++size) assert(!decodeDds(std::span(d).first(std::min(size,d.size()))));
    std::cout<<"Bounded DDS RGB/color-key, DXT1/3/5 alpha, padding and malformed input checks passed\n";
}
