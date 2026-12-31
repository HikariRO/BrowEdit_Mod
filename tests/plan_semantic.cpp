#include "../overlay/HroPlanKnowledge.h"
#include <cassert>
#include <chrono>
#include <iostream>
using namespace hro_semantic;
int main(){
    using hro_plan::Family;
    for(int w:{32,96,200})for(auto p:{Purpose::Natural,Purpose::Urban})for(int density:{30,56,80}){
        auto a=outdoor(w,w,123,density,p,Biome::Temperate,true);
        auto b=outdoor(w,w,123,density,p,Biome::Temperate,true);
        assert(a.gat.types==b.gat.types&&a.roles==b.roles);
        assert(hro_plan::scan(a.gat).regions==1);
        assert(std::abs(hro_plan::densityPercent(a.gat)-density)<=3);
        for(std::size_t i=0;i<a.roles.size();++i){
            if(a.roles[i]==hro_plan::Ground)assert(a.gat.types[i]==0);
            else assert(a.gat.types[i]==1);
        }
        if(p==Purpose::Urban)assert(std::count(a.roles.begin(),a.roles.end(),hro_plan::Building)>0);
        else assert(std::count(a.roles.begin(),a.roles.end(),hro_plan::Building)==0);
    }
    auto castle=interior(96,96,44,40,3);
    assert(hro_plan::scan(castle.gat).regions==1&&hro_plan::densityPercent(castle.gat)>=30);
    assert(castle.gat.types==interior(96,96,44,40,3).gat.types);
    auto natural=outdoor(200,200,42,56,Purpose::Natural,Biome::Temperate,true);
    auto urban=outdoor(200,200,42,56,Purpose::Urban,Biome::Temperate,false);
    assert(natural.gat.types!=urban.gat.types);
    assert(std::count(natural.roles.begin(),natural.roles.end(),hro_plan::Water)>0);
    assert(std::count(natural.roles.begin(),natural.roles.end(),hro_plan::Tree)>0);
    auto frozen=outdoor(200,200,42,56,Purpose::Natural,Biome::Frozen,false);
    assert(std::count(frozen.roles.begin(),frozen.roles.end(),hro_plan::Tree)==0);
    auto c=hro_plan::irregularDungeon(96,96,42,4,3,40,true);
    auto original=c.gat;caveLiquid(c,42);
    assert(c.gat.types==original.types);
    assert(std::count(c.roles.begin(),c.roles.end(),hro_plan::Water)>0);
    bool found=false;std::vector<unsigned char> used(urban.gat.types.size(),0);
    for(int y=2;y<urban.gat.h-4&&!found;++y)for(int x=2;x<urban.gat.w-4&&!found;++x){
        if(!parcel(urban,x,y,x+2,y+2,hro_plan::Building,used))continue;
        found=true;used[y*urban.gat.w+x]=1;
        assert(!parcel(urban,x,y,x+2,y+2,hro_plan::Building,used));
        assert(!parcel(urban,x,y,x+2,y+2,hro_plan::Tree,{}));
    }
    assert(found);
    assert(!parcel(urban,-1,0,10,10,hro_plan::Building,{}));
    assert(treeName("models/Palm01.rsm")&&buildingName("house.rsm")&&lavaName("lava01.bmp"));
    using namespace hro_knowledge;
    Record r;r.name="city";r.purpose=Purpose::Urban;r.biome=Biome::Arid;r.liquid="water.bmp";
    Model m;m.file="house.rsm";m.fingerprint=1;m.halfX=40;m.halfY=30;m.siteRole=hro_plan::Building;
    r.models.push_back(m);std::stringstream out;write(out,r);auto saved=read(out);
    assert(saved.purpose==r.purpose&&saved.biome==r.biome&&saved.liquid==r.liquid&&saved.models[0].siteRole==m.siteRole);
    m.walkable=true;assert(!validModel(m));
    std::istringstream old("HROKN1 \"old\" 2 10 5\n0\n0\n0\n0\n0\n");
    auto prior=read(old);assert(prior.name=="old"&&prior.purpose==Purpose::Auto);
    auto ref=hro_plan::openTerrain(200,200,42,56);
    auto start=std::chrono::steady_clock::now();
    auto result=plan(ref.gat,200,200,42,4,3,55,true,Family::Outdoor,56,Purpose::Natural,Biome::Temperate,false);
    auto millis=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
    assert(hro_plan::scan(result.gat).regions==1);
    assert(std::abs(hro_plan::densityPercent(result.gat)-hro_plan::densityPercent(ref.gat))<=6);
    assert(hro_plan::layoutDifference(ref.gat,result.gat)>=55);
    std::cout<<"Semantic guided search: "<<millis<<" ms; coverage "<<hro_plan::densityPercent(result.gat)<<"%; difference "<<hro_plan::layoutDifference(ref.gat,result.gat)<<"%\n";
}
