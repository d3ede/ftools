#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace ftools {
// Legacy color-key art needs clean transparent RGB for straight-alpha filtering.
// Only near-key pixels connected to transparent background are treated as key.
inline void cleanItemIcon(std::span<std::uint32_t> pixels,unsigned width,unsigned height) {
    if(!width || !height || width>512 || height>512 || pixels.size()!=width*height) return;
    std::vector<unsigned> queue;
    queue.reserve(pixels.size());
    std::vector<unsigned char> visited(pixels.size());
    const auto nearKey=[](std::uint32_t p) {
        // Legacy 5/6-bit artwork contains several quantized near-magenta shades.
        return ((p>>16)&255)>=230 && ((p>>8)&255)<=48 && (p&255)>=230;
    };
    const auto neighbors=[&](unsigned at,auto visit) {
        const int x=static_cast<int>(at%width),y=static_cast<int>(at/width);
        for(int dy=-1;dy<=1;++dy) for(int dx=-1;dx<=1;++dx) {
            const int nx=x+dx,ny=y+dy;
            if((dx || dy) && nx>=0 && ny>=0 && nx<static_cast<int>(width) && ny<static_cast<int>(height))
                visit(static_cast<unsigned>(ny)*width+static_cast<unsigned>(nx));
        }
    };
    for(unsigned i=0;i<pixels.size();++i) {
        const bool border=i<width || i>=pixels.size()-width || i%width==0 || i%width==width-1;
        if(!(pixels[i]>>24) || (pixels[i]&0xffffffu)==0xff00ffu || (border && nearKey(pixels[i]))) {
            pixels[i]&=0xffffffu; visited[i]=1; queue.push_back(i);
        }
    }
    for(std::size_t next=0;next<queue.size();++next) neighbors(queue[next],[&](unsigned i) {
        if(!visited[i] && nearKey(pixels[i])) {
            pixels[i]&=0xffffffu; visited[i]=1; queue.push_back(i);
        }
    });
    // Extrude visible edge colors into transparent texels. Clearing to black
    // would replace the purple fringe with a dark one during bilinear sampling.
    queue.clear();
    for(unsigned i=0;i<pixels.size();++i) {
        visited[i]=(pixels[i]>>24)!=0;
        if(visited[i]) queue.push_back(i);
    }
    if(queue.empty()) { for(auto& p:pixels) p=0; return; }
    for(std::size_t next=0;next<queue.size();++next) {
        const auto edge=queue[next];
        neighbors(edge,[&](unsigned i) {
            if(!visited[i]) {pixels[i]=pixels[edge]&0xffffffu;visited[i]=1;queue.push_back(i);}
        });
    }
}
}
