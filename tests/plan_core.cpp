#include "../overlay/HroPlanCore.h"
#include <cassert>
int main(){
    using namespace hro_plan;
    using hro_minimap::RGB;
    Raster r{8,8,std::vector<RGB>(64,{153,153,153})};
    for(int y=2;y<6;++y)for(int x=2;x<6;++x)r.pixels[y*8+x]={25,25,25};
    auto p=convert(r,4,4,Mode::Classic,90);
    auto st=scan(p.gat);assert(st.cells==16&&st.regions==1);
    assert(floor(p.gat,1,1)&&!floor(p.gat,0,0));
    r.pixels[2*8+2]={255,0,0};assert(scan(convert(r,4,4,Mode::Classic,90).gat).cells==16);
    r.pixels[0]={25,25,25}; // isolated top-left is reserved, not walkable
    assert(scan(convert(r,4,4,Mode::Classic,90).gat).regions==1);
    assert(classify({255,0,255},Mode::Classic,90)==1);
    assert(classify({255,255,255},Mode::Light,128)==0);
    hro_minimap::Grid g{8,8,std::vector<hro_minimap::Byte>(64,1)};
    for(int i=0;i<7;++i)g.types[2*8+i]=i;
    auto a=hro_minimap::technical(g);Raster exact{8,8,{}};
    for(auto i:a.pixels)exact.pixels.push_back(a.palette[i]);
    auto decoded=convert(exact,4,4,Mode::Technical,90);
    assert(decoded.unknown==0&&decoded.gat.types==g.types);
    exact.pixels[10]={2,3,4};assert(convert(exact,4,4,Mode::Technical,90).unknown==1);
    auto samples=snowSamples();
    assert(roleOf({229,233,236},samples)==Ground);
    assert(roleOf({201,225,233},samples)==Water);
    assert(roleOf({125,121,120},samples)==Cliff);
    assert(roleOf({95,125,97},samples)==Tree);
    assert(roleOf({148,153,153},samples)==Building);
    assert(roleOf({209,195,154},samples)==Stairs);
    Raster snow{16,16,std::vector<RGB>(256,{229,233,236})};
    for(int y=0;y<16;++y)snow.pixels[y*16+8]={125,121,120};
    assert(brightRaster(snow));
    // A three-cell wall survives footprint voting.
    for(int y=0;y<16;++y)for(int x=7;x<=9;++x)snow.pixels[y*16+x]={125,121,120};
    auto map=illustrated(snow,8,8,samples);assert(scan(map.gat).regions==2);
    paint(map,8,8,2,Stairs);assert(scan(map.gat).regions==1);
    paint(map,15,15,3,Ground);assert(!hro_minimap::playable(map.gat,15,15));
    auto isolated=convert(r,4,4,Mode::Classic,90);
    paint(isolated,0,0,0,Ground);assert(removeSmallRegions(isolated,1)==1);
    assert(scan(isolated.gat).cells==16);
    for(unsigned seed=0;seed<32;++seed){
        auto d=dungeon(150,150,seed,3,3);
        assert(scan(d.gat).regions==1&&scan(d.gat).cells>1000);
        assert(d.gat.types==dungeon(150,150,seed,3,3).gat.types);
        assert(layoutDifference(d.gat,d.gat)==0);
    }
    auto a1=dungeon(150,150,1,3,3),a2=dungeon(150,150,2,3,3);
    assert(layoutDifference(a1.gat,a2.gat)>10);
    for(int c=2;c<=5;++c)assert(scan(dungeon(32,32,55,c,4).gat).regions==1);
    for(unsigned seed=0;seed<16;++seed){
        for(int d=2;d<=5;++d)assert(scan(irregularDungeon(32,64,seed,d,4,35).gat).regions==1);
        auto p=fromReference(a1.gat,150,150,seed,4,3,65);
        assert(scan(p.gat).regions==1&&layoutDifference(a1.gat,p.gat)>=55);
        assert(p.gat.types==fromReference(a1.gat,150,150,seed,4,3,65).gat.types);
    }
    Raster art{32,32,std::vector<RGB>(1024,{229,233,236})};
    for(int y=0;y<32;++y)for(int x=0;x<10;++x)art.pixels[y*32+x]={201,225,233};
    assert(suggestedMode(art)==Mode::Illustrated);
    Plan repair{{12,8,std::vector<hro_minimap::Byte>(96,1)},0,std::vector<hro_minimap::Byte>(96,Cliff)};
    for(int y=1;y<7;++y)for(int x=1;x<10;++x)if(x<4||x>6)paint(repair,x,y,0,Ground);
    assert(scan(repair.gat).regions==2);
    auto protectedWater=repair;
    for(int y=0;y<7;++y)paint(protectedWater,5,y,0,Water);
    assert(bridgeShortGaps(protectedWater)==0);
    assert(bridgeShortGaps(repair)==3&&scan(repair.gat).regions==1);
}
