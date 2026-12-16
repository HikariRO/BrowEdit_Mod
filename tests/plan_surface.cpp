#include "../overlay/HroPlanSurface.h"
#include <cassert>
#include <limits>
int main(){
    using namespace hro_surface;
    assert(validUV(full()));
    assert(!validUV({0,0,0,0,0,0,0,0}));
    auto broken=full();broken[0]=std::numeric_limits<float>::quiet_NaN();
    assert(!validUV(broken));
    assert(wallRole(true,-20,-20,0,0)==SideHigh);
    assert(wallRole(false,0,0,-20,-20)==FrontLow);
    Library l;
    UV strip{0,0,0.5f,0,0,1,0.5f,1};
    l.add("wall",SideHigh,strip,{200,210,220});
    l.add("wall",SideHigh,broken,{255,255,255});
    l.add("floor",Floor,full(),{255,255,255});
    for(int y=0;y<2;++y)for(int x=0;x<2;++x){
        float u=x*.5f,v=y*.5f;
        l.add("atlas",RockSlope,{u,v,u+.5f,v,u,v+.5f,u+.5f,v+.5f},{220,220,220});
    }
    l.add("border",FloorEdge,full(),{170,180,190});
    l.finalize();
    assert(l.observations==7&&l.atlases==1);
    auto high=l.finish("wall",SideHigh,0,0),low=l.finish("wall",SideLow,0,0);
    assert(high.uv==strip&&low.uv==flipVertical(strip)&&high.learned);
    assert(high.color[0]==200&&high.color[1]==210&&high.color[2]==220);
    assert(l.finish("missing",FrontLow,0,0).uv==flipVertical(full()));
    assert(l.choose({"floor","border"},FloorEdge,7,9,777)==1);
    auto a=l.finish("atlas",RockSlope,0,0),b=l.finish("atlas",RockSlope,1,0);
    auto c=l.finish("atlas",RockSlope,0,1);
    assert(a.atlas&&b.atlas&&c.atlas);
    assert(a.uv[2]==b.uv[0]&&a.uv[5]==c.uv[1]);
    assert(a.uv==l.finish("atlas",RockSlope,2,2).uv);
    assert(l.finish("atlas",RockFoot,1,0).uv==b.uv);

    const int w=30,h=30;
    std::vector<unsigned char> mask(w*h);
    for(int y=10;y<20;++y)for(int x=10;x<20;++x)mask[y*w+x]=1;
    assert(edge(mask,w,h,10,12)&&!edge(mask,w,h,15,15));
    for(int width=2;width<=8;++width){
        auto bank=hro_rock::build(mask,w,h,width);
        hro_relief::Pads pads(w,h,12,24);
        float level=0;assert(pads.add(12,12,18,18,level));
        int walls=0;
        auto at=[&](int x,int y){return pads.apply(x,y,cliff(bank,x,y,12,24,65,40));};
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            auto a=at(x,y);
            if(mask[y*w+x])assert(a==pads.apply(x,y,hro_relief::cell(x,y,12,24)));
            for(float q:a)assert(std::isfinite(q)&&q>=-100&&q<=30);
            if(x+1<w){
                auto b=at(x+1,y);bool face=seam(a[1],a[3],b[0],b[2]);walls+=face;
                if(mask[y*w+x]||mask[y*w+x+1])assert(!face);
                if(face)assert(bank.visible(x,y)||bank.visible(x+1,y));
            }
            if(y+1<h){
                auto b=at(x,y+1);bool face=seam(a[2],a[3],b[0],b[1]);walls+=face;
                if(mask[y*w+x]||mask[(y+1)*w+x])assert(!face);
                if(face)assert(bank.visible(x,y)||bank.visible(x,y+1));
            }
        }
        assert(walls>0);
        auto p=at(14,14);for(float q:p)assert(std::abs(q-level)<0.001f);
    }
}
