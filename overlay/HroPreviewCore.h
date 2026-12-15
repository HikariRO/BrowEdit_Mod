#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <istream>
#include <vector>
namespace hro_preview {
struct Image {int w=0,h=0,gw=0,gh=0;std::vector<unsigned char> rgba;};
inline std::uint32_t le(const unsigned char* b){
    return std::uint32_t(b[0])|(std::uint32_t(b[1])<<8)|(std::uint32_t(b[2])<<16)|(std::uint32_t(b[3])<<24);
}
inline Image gat(std::istream& in){
    unsigned char head[14]{};
    if(!in.read(reinterpret_cast<char*>(head),14)||std::memcmp(head,"GRAT",4)!=0)return {};
    auto w=le(head+6),h=le(head+10);
    if(!w||!h||w>2048||h>2048)return {};
    Image out;out.gw=int(w);out.gh=int(h);
    auto longest=(std::max)(w,h);
    out.w=(std::max)(1,int(w*256/longest));out.h=(std::max)(1,int(h*256/longest));
    std::vector<unsigned char> cells(std::size_t(w)*h);
    unsigned char b[20];
    for(auto& c:cells){
        if(!in.read(reinterpret_cast<char*>(b),20))return {};
        auto t=le(b+16);c=t<=6?static_cast<unsigned char>(t):1;
    }
    out.rgba.resize(std::size_t(out.w)*out.h*4);
    for(int y=0;y<out.h;++y)for(int x=0;x<out.w;++x){
        auto t=cells[std::size_t(y*h/out.h)*w+x*w/out.w];
        std::array<unsigned char,4> color=t==0?std::array<unsigned char,4>{170,187,154,255}:
            t==3?std::array<unsigned char,4>{65,132,174,255}:std::array<unsigned char,4>{39,43,48,255};
        std::copy(color.begin(),color.end(),out.rgba.begin()+4*(std::size_t(y)*out.w+x));
    }
    return out;
}
}
