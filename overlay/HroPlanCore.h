#pragma once
#include "HroMinimapCore.h"
#include <cstddef>
namespace hro_plan {
enum class Mode { Classic, Light, Technical };
struct Raster {int w=0,h=0;std::vector<hro_minimap::RGB> pixels;};
inline bool valid(const Raster& r){
    return r.w>0&&r.h>0&&r.w<=4096&&r.h<=4096&&r.pixels.size()==std::size_t(r.w)*r.h;
}
inline int classify(hro_minimap::RGB c,Mode mode,int threshold){
    if(mode==Mode::Technical){
        auto p=hro_minimap::palette();
        for(int i=0;i<7;++i)if(c==p[16+i])return i;
        return -1;
    }
    const int r=c[0],g=c[1],b=c[2];
    if(r>200&&b>200&&g<80)return 1; // magenta padding
    if(mode==Mode::Classic&&r>160&&g<90&&b<90)return 0; // red portal
    const int l=(299*r+587*g+114*b)/1000;
    return (mode==Mode::Classic?l<threshold:l>=threshold)?0:1;
}
struct Plan {hro_minimap::Grid gat;int unknown=0;};
inline Plan convert(const Raster& r,int w,int h,Mode mode,int threshold){
    if(!valid(r)||w<4||h<4||w>512||h>512)throw std::invalid_argument("invalid plan dimensions");
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0};
    // Native technical export can preserve every original GAT type (except
    // reserved server border); other images are sampled at GAT cell centers.
    for(int y=0;y<p.gat.h;++y)for(int x=0;x<p.gat.w;++x){
        const int px=int((2LL*x+1)*r.w/(2*p.gat.w));
        const int py=int((2LL*(p.gat.h-1-y)+1)*r.h/(2*p.gat.h));
        int t=classify(r.pixels[std::size_t(py)*r.w+px],mode,threshold);
        if(t<0){++p.unknown;t=1;}
        if(x==p.gat.w-1||y==p.gat.h-1)t=1;
        p.gat.types[std::size_t(y)*p.gat.w+x]=hro_minimap::Byte(t);
    }
    return p;
}
// GND cells with any traversable GAT subcell must have a floor. A
// half-cell blocked passage remains blocked at GAT resolution.
inline bool floor(const hro_minimap::Grid& g,int x,int y){
    for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)
        if(hro_minimap::playable(g,x*2+dx,y*2+dy))return true;
    return false;
}
struct Stats {int cells=0,regions=0,largest=0;};
inline Stats scan(const hro_minimap::Grid& g){
    Stats s;std::vector<unsigned char> seen(g.types.size(),0);
    std::vector<int> q;
    for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x){
        int i=y*g.w+x;if(seen[i]||!hro_minimap::playable(g,x,y))continue;
        ++s.regions;q.clear();q.push_back(i);seen[i]=1;
        for(std::size_t k=0;k<q.size();++k){
            int a=q[k],xx=a%g.w,yy=a/g.w;
            const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
            for(int j=0;j<4;++j){
                int nx=xx+dx[j],ny=yy+dy[j];
                if(!hro_minimap::playable(g,nx,ny))continue;
                int b=ny*g.w+nx;if(!seen[b]){seen[b]=1;q.push_back(b);}
            }
        }
        s.cells+=int(q.size());s.largest=(std::max)(s.largest,int(q.size()));
    }
    return s;
}
}
