#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>
#include <string>
#include <stdexcept>
#include <ostream>
#include "HroMapValidationCore.h"
namespace hro_minimap {
using Byte=std::uint8_t;
using RGB=std::array<Byte,3>;
struct Point {int x=0,y=0;};
struct Grid {int w=0,h=0;std::vector<Byte> types;};
struct Image {int w=0,h=0;std::vector<Byte> pixels;std::array<RGB,256> palette{};};
inline bool valid(const Grid& g) {
    return g.w>=2&&g.h>=2&&g.w<=4096&&g.h<=4096&&g.types.size()==std::size_t(g.w)*g.h;
}
inline bool playable(const Grid& g,int x,int y) {
    return x>=0&&y>=0&&x<g.w-1&&y<g.h-1&&hro_validation::walkable(g.types[std::size_t(y)*g.w+x]);
}
inline std::array<RGB,256> palette() {
    std::array<RGB,256> p{};
    for(int i=0;i<256;++i)p[i]={Byte(i),Byte(i),Byte(i)};
    p[0]={255,0,255}; // client transparent padding
    p[1]={153,153,153}; // blocked
    p[2]={25,25,25}; // walkable
    p[3]={60,80,120}; // water, optional
    p[4]={255,0,0}; // manual portal marker
    // Technical palette: one distinct RGB value per original GAT type.
    p[16]={255,255,255};p[17]={0,0,0};p[18]={192,192,192};
    p[19]={0,128,255};p[20]={255,220,0};p[21]={128,0,128};p[22]={0,255,128};
    p[23]={255,128,0}; // unknown
    return p;
}
inline Image technical(const Grid& g) {
    if(!valid(g))throw std::invalid_argument("invalid GAT");
    Image a{g.w,g.h,std::vector<Byte>(g.types.size()),palette()};
    // Exact GAT types, including reserved row/column, without resampling.
    for(int y=0;y<g.h;++y)for(int x=0;x<g.w;++x){
        Byte t=g.types[std::size_t(g.h-1-y)*g.w+x];
        a.pixels[std::size_t(y)*g.w+x]=t<=6?Byte(16+t):Byte(23);
    }
    return a;
}
inline Image classic(const Grid& g,int size,bool water,const std::vector<Point>& markers={}) {
    if(!valid(g)||(size!=128&&size!=256&&size!=512))throw std::invalid_argument("invalid minimap dimensions");
    Image a{size,size,std::vector<Byte>(std::size_t(size)*size,0),palette()};
    // Keep the original aspect ratio, matching BrowEdit's existing minimap.
    const int maxDim=(std::max)(g.w,g.h);
    const int cw=(std::max)(1,g.w*size/maxDim),ch=(std::max)(1,g.h*size/maxDim);
    const int ox=(size-cw)/2,oy=(size-ch)/2;
    for(int py=0;py<ch;++py)for(int px=0;px<cw;++px){
        int x=px*g.w/cw,y=(ch-1-py)*g.h/ch;
        a.pixels[std::size_t(oy+py)*size+ox+px]=
            playable(g,x,y)?(water&&g.types[std::size_t(y)*g.w+x]==3?3:2):1;
    }
    const int radius=(std::max)(1,size/128);
    for(auto m:markers){
        if(!playable(g,m.x,m.y))continue;
        int px=ox+int((2LL*m.x+1)*cw/(2*g.w));
        int py=oy+int((2LL*(g.h-1-m.y)+1)*ch/(2*g.h));
        for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx){
            int x=px+dx,y=py+dy;
            if(dx*dx+dy*dy<=radius*radius&&x>=ox&&x<ox+cw&&y>=oy&&y<oy+ch)
                a.pixels[std::size_t(y)*size+x]=4;
        }
    }
    return a;
}
inline void put16(std::ostream& out,std::uint16_t v){
    out.put(char(v&255));out.put(char((v>>8)&255));
}
inline void put32(std::ostream& out,std::uint32_t v){
    for(int i=0;i<4;++i)out.put(char((v>>(i*8))&255));
}
// Explicit indexed Windows BMP (BITMAPINFOHEADER, BI_RGB, 256 BGRA entries).
// Image pixels are top-down; BMP stores positive-height rows bottom-up.
inline bool writeBmp(std::ostream& out,const Image& a){
    if(a.w<=0||a.h<=0||a.w>4096||a.h>4096||a.pixels.size()!=std::size_t(a.w)*a.h)return false;
    const std::uint32_t stride=(std::uint32_t(a.w)+3)&~3u,bytes=stride*std::uint32_t(a.h),offset=1078;
    out.write("BM",2);put32(out,offset+bytes);put32(out,0);put32(out,offset);
    put32(out,40);put32(out,a.w);put32(out,a.h);put16(out,1);put16(out,8);
    put32(out,0);put32(out,bytes);put32(out,3780);put32(out,3780);put32(out,256);put32(out,256);
    for(auto c:a.palette){out.put(char(c[2]));out.put(char(c[1]));out.put(char(c[0]));out.put(0);}
    for(int y=a.h-1;y>=0;--y){
        out.write(reinterpret_cast<const char*>(a.pixels.data()+std::size_t(y)*a.w),a.w);
        for(std::uint32_t p=a.w;p<stride;++p)out.put(0);
    }
    return bool(out);
}
}
