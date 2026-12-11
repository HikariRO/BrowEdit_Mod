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
}
