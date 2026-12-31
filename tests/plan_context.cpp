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
    using hro_plan::Family;
    assert(hro_plan::inferFamily(98,true,56)==Family::Outdoor);
    assert(hro_plan::inferFamily(42,false,32)==Family::Architecture);
    assert(hro_plan::inferFamily(42,true,32)==Family::Cavern);
    assert(hro_plan::coverageTolerance(Family::Outdoor,false)==6);
    assert(hro_plan::maximumDifference(98,92)==10);
    // Synthetic field, not a reconstruction of any game's geography.
    auto field=hro_plan::openTerrain(200,200,76,56);
    assert(hro_plan::densityPercent(field.gat)>=55&&hro_plan::densityPercent(field.gat)<=57);
    for(unsigned seed:{1u,42u,999u}){
        auto outdoor=hro_plan::fromReference(field.gat,200,200,seed,4,3,65,true,Family::Outdoor);
        int density=hro_plan::densityPercent(outdoor.gat),delta=hro_plan::layoutDifference(field.gat,outdoor.gat);
        std::cout<<"field: "<<seed<<" coverage="<<density<<" difference="<<delta<<"\n";
        assert(std::abs(density-hro_plan::densityPercent(field.gat))<=6);
        assert(delta>=65);
        assert(hro_plan::scan(outdoor.gat).regions==1);
        assert(outdoor.gat.types==hro_plan::fromReference(field.gat,200,200,seed,4,3,65,true,Family::Outdoor).gat.types);
    }
    for(int w:{32,64,200})for(int target:{50,56,70,90}){
        auto p=hro_plan::openTerrain(w,w,123,target);
        assert(hro_plan::scan(p.gat).regions==1);
        assert(std::abs(target-hro_plan::densityPercent(p.gat))<=3);
    }
    auto architecture=hro_plan::fromReference(wide,64,64,123,3,3,35,true,Family::Architecture);
    assert(hro_plan::scan(architecture.gat).regions==1);
    std::cout<<"Context and open terrain OK\n";
}
