#include "../overlay/HroPlanAmbientCore.h"
#include <cassert>
int main(){
    using namespace hro_ambient;
    Shade base{0.6f,0.2f,0.1f,0.05f};
    auto upper=wallShade(base,-45,0),lower=wallShade(base,0,-45);
    assert(upper[0]<lower[0]&&upper[1]<lower[1]&&upper[1]>=0);
    assert(contactShade(base,0)==base&&contactShade(base,3)[0]<base[0]);
    assert(soundTarget(13,1000,1000,85)==11);
    assert(soundTarget(13,10000000,1000,100)==48);
    assert(soundTarget(13,1000,0,100)==0&&soundTarget(13,1000,1000,0)==0);
    hro_minimap::Grid g{20,20,std::vector<hro_minimap::Byte>(400,1)};
    for(int y=1;y<18;++y)for(int x=1;x<18;++x)g.types[y*20+x]=0;
    auto original=g;
    assert(reserveSquare(g,8,8,2,24)==0&&g.types==original.types);
    assert(reserveSquare(g,8,8,2,25)==25);
    assert(hro_plan::scan(g).regions==1);
    auto after=g;
    assert(reserveSquare(g,10,10,1,100)==0&&g.types==after.types);
    assert(reserveSquare(g,1,1,1,100)==0);
    for(int y=1;y<18;++y)for(int x=1;x<18;++x)
        assert(g.types[y*20+x]==((x>=6&&x<=10&&y>=6&&y<=10)?1:0));
    std::vector<unsigned char> floor(15*10,1);
    for(int y=0;y<10;++y)floor[y*15+7]=0;
    assert(visible(floor,15,10,2,2,5,5));
    assert(!visible(floor,15,10,2,2,10,2));
    auto f=lightField(floor,15,10,{{5,5,100,18,1,{1,.5f,.2f}}},.3f);
    assert(f[5*15+5][0]>f[5*15+2][0]);
    assert(f[5*15+5][1]>f[5*15+5][2]);
    assert(f[5*15+8][0]==.3f&&f[5*15+8][1]==0);
    assert(f==lightField(floor,15,10,{{5,5,100,18,1,{1,.5f,.2f}}},.3f));
    auto d=hro_plan::irregularDungeon(150,150,99,4,3,35);
    int count=0;
    for(int y=4;y<d.gat.h-4;y+=7)for(int x=4;x<d.gat.w-4;x+=7)
        count+=reserveSquare(d.gat,x,y,1,5000);
    assert(count>0&&hro_plan::scan(d.gat).regions==1);
}
