#include "../overlay/HroPlanStyle.h"
#include "../overlay/HroPlanRock.h"
#include <cassert>
#include <chrono>
#include <fstream>
#include <iostream>
#include <random>
using namespace hro_style;
using Clock=std::chrono::steady_clock;
template<class T> void write(std::ostream& f,T v){f.write(reinterpret_cast<const char*>(&v),sizeof(v));}
int main(int argc,char** argv){
    std::mt19937 rng(7654);
    for(int w:{7,33,128,512})for(int h:{9,48,127}){
        hro_minimap::Grid g{w,h,std::vector<hro_minimap::Byte>(std::size_t(w)*h)};
        std::vector<unsigned char> used(g.types.size());
        for(std::size_t i=0;i<used.size();++i){g.types[i]=rng()%7;used[i]=rng()%9==0;}
        for(bool reserved:{false,true}){
            const auto occupied=reserved?used:std::vector<unsigned char>{};
            ClearIndex idx(g,occupied);
            for(int i=0;i<10000;++i){
                int x=int(rng()%(w+4))-2,y=int(rng()%(h+4))-2;
                Rect r{x,y,x+int(rng()%12)-1,y+int(rng()%12)-1};
                assert(clear(g,r,occupied)==idx.clear(r));
            }
        }
    }
    const int w=1024,h=1024;
    hro_minimap::Grid g{w,h,std::vector<hro_minimap::Byte>(w*h)};
    std::vector<unsigned char> used(w*h);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if((x/100+y/100)%5==0)g.types[y*w+x]=1;
    std::vector<Rect> queries;
    for(int i=0;i<450000;++i){int x=rng()%w,y=rng()%h;queries.push_back({x,y,x+int(rng()%25),y+int(rng()%14)});}
    auto start=Clock::now();
    ClearIndex idx(g,used);
    auto afterBuild=Clock::now();
    std::uint64_t old=0,newer=0;
    auto t0=Clock::now();
    for(auto r:queries)old+=clear(g,r,used);
    auto t1=Clock::now();
    for(auto r:queries)newer+=idx.clear(r);
    auto t2=Clock::now();
    auto ms=[](auto a,auto b){return std::chrono::duration<double,std::milli>(b-a).count();};
    assert(old==newer);
    std::cout<<"Consultas="<<queries.size()<<"; aceptadas="<<old<<"; C++ previo="<<ms(t0,t1)
             <<" ms; indice="<<ms(start,afterBuild)<<" ms; consultas indexadas="<<ms(t1,t2)<<" ms\n";
    if(argc==2){
        // Original synthetic terrain; no game-data fixture.
        const std::uint32_t gw=96,gh=80;
        std::ofstream f(argv[1],std::ios::binary);
        f.write("HROAUD01",8);write(f,gw);write(f,gh);
        std::vector<unsigned char> floor(gw*gh,1);
        auto banks=hro_rock::build(floor,gw,gh,4);
        for(unsigned y=0;y<gh;++y)for(unsigned x=0;x<gw;++x){
            for(float q:banks.cell(x,y,123,24,65))write(f,q);
            write(f,std::uint8_t(0));
        }
        hro_minimap::Grid grid{int(gw*2),int(gh*2),std::vector<hro_minimap::Byte>(gw*gh*4)};
        for(int y=0;y<grid.h;++y)for(int x=0;x<grid.w;++x){
            for(float q:hro_relief::subcell(banks.cell(x/2,y/2,123,24,65),x%2,y%2))write(f,q);
            auto t=std::uint8_t((x==10&&y!=20)?1:0);
            grid.types[y*grid.w+x]=t;write(f,t);
        }
        auto t3=Clock::now();
        auto stats=hro_plan::scan(grid);
        auto t4=Clock::now();
        std::cout<<"Snapshot C++: "<<stats.cells<<" / "<<stats.regions<<" / "<<stats.largest
                 <<"; scan="<<ms(t3,t4)<<" ms\n";
    }
}
