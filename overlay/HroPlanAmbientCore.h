#pragma once
#include "HroPlanCore.h"
#include <array>
#include <cmath>
namespace hro_ambient {
// Reserve a complete rectangular collision footprint only in a roomy
// area. A one-cell walkable ring guarantees a four-connected detour.
inline int reserveSquare(hro_minimap::Grid& g,int x,int y,int radius,int budget){
    if(!hro_minimap::valid(g)||radius<0||radius>4)return 0;
    int side=2*radius+1, cost=side*side;
    if(cost>budget||x-radius-1<0||y-radius-1<0||
        x+radius+1>=g.w-1||y+radius+1>=g.h-1)return 0;
    for(int yy=y-radius-1;yy<=y+radius+1;++yy)
        for(int xx=x-radius-1;xx<=x+radius+1;++xx)
            if(g.types[std::size_t(yy)*g.w+xx]!=0)return 0;
    for(int yy=y-radius;yy<=y+radius;++yy)
        for(int xx=x-radius;xx<=x+radius;++xx)
            g.types[std::size_t(yy)*g.w+xx]=1;
    return cost;
}
using Shade=std::array<float,4>; // shadow intensity, additive R/G/B
struct Lamp {int x,y;float range,height,strength;std::array<float,3> color;};
inline float clamp(float x,float a,float b){return (std::max)(a,(std::min)(b,x));}
// Contact and height shading are bounded approximations, not a mesh bake.
inline Shade contactShade(Shade s,int rocks){
    rocks=(std::max)(0,(std::min)(4,rocks));
    s[0]*=1.0f-0.045f*rocks;
    for(int k=1;k<4;++k)s[k]*=1.0f-0.055f*rocks;
    return s;
}
inline Shade wallShade(Shade s,float height,float other){
    float rise=clamp((other-height)/55.0f,0,1);
    s[0]*=0.90f-0.20f*rise;
    for(int k=1;k<4;++k)s[k]*=0.90f-0.52f*rise;
    return s;
}
inline int soundTarget(int samples,int floor,int sourceFloor,int density){
    if(samples<=0||floor<=0||sourceFloor<=0||density<=0)return 0;
    double desired=double(samples)*floor/sourceFloor*(std::min)(100,density)/100.0;
    return int((std::max)(1.0,(std::min)(48.0,std::round(desired))));
}
inline bool visible(const std::vector<unsigned char>& floor,int w,int h,int x,int y,int tx,int ty){
    if(x<0||y<0||tx<0||ty<0||x>=w||tx>=w||y>=h||ty>=h)return false;
    int dx=std::abs(tx-x),dy=-std::abs(ty-y),sx=x<tx?1:-1,sy=y<ty?1:-1,err=dx+dy;
    for(;;){
        if(!floor[std::size_t(y)*w+x])return false;
        if(x==tx&&y==ty)return true;
        int e=err*2,ox=x,oy=y;
        if(e>=dy){err+=dy;x+=sx;}if(e<=dx){err+=dx;y+=sy;}
        // No illumination through diagonally touching blocked corners.
        if(x!=ox&&y!=oy&&(!floor[std::size_t(oy)*w+x]||!floor[std::size_t(y)*w+ox]))return false;
    }
}
inline std::vector<Shade> lightField(const std::vector<unsigned char>& floor,int w,int h,
        const std::vector<Lamp>& lamps,float ambient,const std::vector<unsigned char>& occlusion={}){
    std::vector<Shade> field(std::size_t(w)*h,Shade{clamp(ambient,0.12f,0.8f),0,0,0});
    auto rayFloor=floor;
    if(occlusion.size()==floor.size())for(std::size_t i=0;i<floor.size();++i)
        if(occlusion[i])rayFloor[i]=0;
    for(auto l:lamps){
        if(!std::isfinite(l.range)||l.range<=0||l.range>150)continue;
        int r=int(std::ceil(l.range/10));
        for(int y=(std::max)(0,l.y-r);y<=(std::min)(h-1,l.y+r);++y)
            for(int x=(std::max)(0,l.x-r);x<=(std::min)(w-1,l.x+r);++x){
                if(!visible(floor,w,h,x,y,l.x,l.y))continue;
                float dx=float(x-l.x)*10,dy=float(y-l.y)*10;
                float a=1.0f-std::sqrt(dx*dx+dy*dy+l.height*l.height)/l.range;
                if(a<=0)continue;
                a=a*a*clamp(l.strength,0.0f,2.0f);
                // Keep ambient and some scattered light behind props.
                // A lamp inside a learned assembly still emits light.
                if(occlusion.size()==floor.size()&&
                   rayFloor[std::size_t(l.y)*w+l.x]&&
                   !visible(rayFloor,w,h,x,y,l.x,l.y))a*=0.30f;
                auto& s=field[std::size_t(y)*w+x];
                s[0]=clamp(s[0]+a*0.8f,0,1);
                for(int k=0;k<3;++k)s[k+1]=clamp(s[k+1]+a*clamp(l.color[k],0,1)*0.45f,0,1);
            }
    }
    return field;
}
}
