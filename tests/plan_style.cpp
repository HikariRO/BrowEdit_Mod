#include "../overlay/HroPlanStyle.h"
#include "../overlay/HroPlanRock.h"
#include <cassert>
int main(){
    using namespace hro_style;
    std::vector<Material> stats={{0,500,0,0},{0,300,120,100},{0,20,7,5},{0,50,12,8}};
    assert(rockMaterial(stats)==1);
    assert(!rockSecondary({0,500,15,12},stats[1]));
    assert(!rockSecondary({0,40,20,2},stats[1]));
    assert(rockSecondary({0,40,24,18},stats[1]));
    assert(rockMaterial({{0,500,0,0},{0,12,4,0}})==-1);
    assert(trackName("mine/rail01.rsm")&&!trackName("mine/rail_curve.rsm")&&!trackName("mine/rail_cart.rsm"));
    hro_minimap::Grid g{40,40,std::vector<hro_minimap::Byte>(1600,1)};
    for(int y=5;y<35;++y)for(int x=5;x<35;++x)g.types[y*40+x]=0;
    std::vector<unsigned char> used(g.types.size(),0);
    auto r=footprint(100,100,30,5,5);
    assert(r.x0==13&&r.x1==26&&r.y0==18&&r.y1==21);
    assert(clear(g,r,used));auto original=g.types;mark(g,r,used);
    assert(!clear(g,r,used)&&!fits(g,20,20,1,used)&&fits(g,10,10,1,used));
    assert(g.types==original);
    assert(!clear(g,footprint(25,25,30,5,5),used));
    std::vector<unsigned char> floor(30*30,0);
    for(int y=10;y<20;++y)for(int x=10;x<20;++x)floor[y*30+x]=1;
    auto b=hro_rock::build(floor,30,30,4);
    for(int y=0;y<30;++y)for(int x=0;x<30;++x){
        auto a=b.cell(x,y,42,24,65);
        if(floor[y*30+x])assert(a==hro_relief::cell(x,y,42,24));
        if(x+1<30){auto n=b.cell(x+1,y,42,24,65);assert(a[1]==n[0]&&a[3]==n[2]);}
        if(y+1<30){auto n=b.cell(x,y+1,42,24,65);assert(a[2]==n[0]&&a[3]==n[1]);}
    }
}
