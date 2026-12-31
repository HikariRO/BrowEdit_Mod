#include "../overlay/HroPlanContext.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace hro_context;
    hro_minimap::Grid g{64,64,std::vector<hro_minimap::Byte>(4096,1)};
    for(int y=3;y<60;++y)for(int x=3;x<60;++x)g.types[y*64+x]=0;
    auto wide=g;
    for(int y=3;y<60;++y)for(int x=3;x<60;++x)if(x<30||x>33)g.types[y*64+x]=1;
    Field open(wide), corridor(g);
    auto a=open.sample({31,31,32,32}), b=corridor.sample({31,31,32,32});
    assert(a.valid&&b.valid&&a.openness>b.openness);
    assert(mismatch(a,a)==0&&mismatch(a,b)>0);
    assert(!open.sample({-1,2,3,3}).valid);
    auto blocked=wide;blocked.types[31*64+31]=1;
    assert(mismatch(a,Field(blocked).sample({31,31,32,32}))==0);
    assert(propCost(a,a,true,false)>propCost(a,a,true,true));
    assert(groupAffinity(5,5,0,0,10,10)&&!groupAffinity(100,100,0,0,10,10));
    assert(remainingProps(30,20)==10&&remainingProps(20,30)==0);
    auto ws=hro_plan::spatialSignature(wide), cs=hro_plan::spatialSignature(g);
    assert(ws.open>cs.open&&ws.narrow<cs.narrow);
    assert(hro_plan::spatialDifference(ws,ws)==0);
    for(unsigned seed:{1u,42u,999u}){
        auto p=hro_plan::openTerrain(64,64,seed,65);
        assert(hro_plan::scan(p.gat).regions==1);
        assert(p.gat.types==hro_plan::openTerrain(64,64,seed,65).gat.types);
        auto q=hro_plan::fromReference(wide,64,64,seed,3,2,20);
        assert(hro_plan::scan(q.gat).regions==1);
    }
    std::cout<<"Context and open terrain OK\n";
}
