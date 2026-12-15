#include "../overlay/HroPlanAssembly.h"
#include <cassert>
int main(){
    using namespace hro_assembly;
    assert(propTarget(10000,10000,1445,85)==1200);
    assert(propTarget(5000,10000,1000,80)==400);
    assert(propTarget(10000,10000,1000,0)==0);
    assert(lightTarget(10000,10000,156,85)==132);
    assert(lightTarget(10000,10000,156,0)==0);
    assert(lightTarget(100000,100,100,100)==180);
    std::vector<Piece> p={{0,0,10,10,0,"crate"},{12,0,20,10,1,"beam"},
        {22,0,32,12,0,"cart"},{100,100,110,110,0,"crate"},
        {12,12,20,20,15,"high"},{500,500,510,510,0,"other"}};
    auto groups=learn(p);
    assert(groups.size()==1&&groups[0].members.size()==3);
    assert(groups[0].x0==0&&groups[0].x1==32);
    hro_minimap::Grid g{40,40,std::vector<hro_minimap::Byte>(1600,1)};
    for(int y=2;y<38;++y)for(int x=2;x<38;++x)g.types[y*40+x]=0;
    auto old=g.types;
    std::vector<Piece> mixed={{0,0,10,10,0,"walkable",true},{10,0,20,10,0,"solid",false}};
    Group pair{{0,1},0,0,20,10,0};
    auto footprints=groupFootprint(pair,mixed,100,100);
    assert(footprints.size()==1);
    auto area=hro_style::footprint(100,100,10,5,2.5f);
    std::vector<unsigned char> empty(g.types.size(),0);
    assert(reservePieces(g,area,footprints,0,empty)==-1&&g.types==old);
    auto cost=reservePieces(g,area,footprints,100,empty);
    assert(cost>0&&hro_plan::scan(g).regions==1);
    assert(g.types[20*40+18]==0);
    g.types=old;
    std::vector<unsigned char> used(g.types.size(),0);
    hro_style::Rect r{10,10,16,15};
    assert(reserve(g,r,41,used)==0&&g.types==old);
    used[12*40+12]=1;assert(reserve(g,r,100,used)==0&&g.types==old);
    used[12*40+12]=0;assert(reserve(g,r,100,used)==42);
    assert(hro_plan::scan(g).regions==1);
    auto after=g.types;
    assert(reserve(g,{16,15,20,20},100,used)==0&&g.types==after);
    for(int y=2;y<38;++y)for(int x=2;x<38;++x)
        assert(g.types[y*40+x]==((x>=10&&x<=16&&y>=10&&y<=15)?1:0));
}
