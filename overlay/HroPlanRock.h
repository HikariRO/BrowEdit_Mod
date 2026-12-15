#pragma once
#include "HroPlanRelief.h"
#include <vector>
#include <limits>
#include <stdexcept>
namespace hro_rock {
// Distances on shared GND vertices, seeded by every corner of every
// walkable tile. No terrain heights are ever copied from the reference.
struct Banks {
    int w=0,h=0,width=0;
    std::vector<int> distance;
    int at(int x,int y)const{return distance[std::size_t(y)*(w+1)+x];}
    bool visible(int x,int y)const{
        return (std::min)({at(x,y),at(x+1,y),at(x,y+1),at(x+1,y+1)})<width;
    }
    hro_relief::Heights cell(int x,int y,unsigned seed,float relief,float rise)const{
        auto z=hro_relief::cell(x,y,seed,relief);
        int d[]={at(x,y),at(x+1,y),at(x,y+1),at(x+1,y+1)};
        for(int k=0;k<4;++k){
            float t=float((std::min)(width,d[k]))/float(width);
            // Rock ramps rise outside the walkable floor; all vertices
            // incident to walkable cells have zero additional rise.
            const float xx=float(x+(k%2)),yy=float(y+(k/2));
            const float phase=float(seed%997)*0.006302f;
            // Continuous detail at the shared vertex. Fade it to zero
            // at both ends of the bank; never perturb the walkable edge.
            float detail=0.16f*rise*t*(1-t)*4*
                (0.50f*std::sin(xx*0.71f+yy*0.43f+phase)+0.30f*std::sin(xx*1.29f-yy*0.92f+phase)
                 +0.20f*std::sin(xx*2.13f+yy*1.73f-phase));
            z[k]-=rise*t*t*(3-2*t)+detail;
        }
        return z;
    }
};
inline Banks build(const std::vector<unsigned char>& floor,int w,int h,int width){
    if(w<1||h<1||floor.size()!=std::size_t(w)*h||width<1||width>12)
        throw std::invalid_argument("Invalid rock bank dimensions");
    Banks out{w,h,width,std::vector<int>(std::size_t(w+1)*(h+1),width)};
    std::vector<int> q;
    const int stride=w+1;
    auto visit=[&](int x,int y,int d){
        if(x<0||y<0||x>w||y>h)return;
        int i=y*stride+x;
        if(out.distance[i]<=d)return;
        out.distance[i]=d;q.push_back(i);
    };
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(floor[std::size_t(y)*w+x]){
        visit(x,y,0);visit(x+1,y,0);visit(x,y+1,0);visit(x+1,y+1,0);
    }
    for(std::size_t i=0;i<q.size();++i){
        int a=q[i],x=a%stride,y=a/stride,d=out.distance[a]+1;
        if(d>=width)continue;
        visit(x-1,y,d);visit(x+1,y,d);visit(x,y-1,d);visit(x,y+1,d);
    }
    return out;
}
}
