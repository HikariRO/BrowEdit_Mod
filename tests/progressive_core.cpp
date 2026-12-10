#include "../overlay/HroProgressiveCore.h"
#include "fixtures/ein_dun02_masks.h"
#include <cassert>
using namespace hro_progressive;
static bool bit(const char* hex,int i){char c=hex[i/4];int v=c<='9'?c-'0':c-'a'+10;return (v>>(i%4))&1;}
int main(){
    std::vector<int> weight{1,1,0,1,0,0};
    auto groups=fixedGroups(weight,{{0,1,1,true}});
    assert(groups.size()==2&&groups[0].size()==2);
    Layout ids{0,1,2,3,4,5},owner{0,0,-1,1,-1,-1};
    assert(move(ids,weight,groups,owner,3,2,0,0,1).empty());
    auto moved=move(ids,weight,groups,owner,3,2,0,1,0);
    assert((moved==Layout{2,0,1,3,4,5}));
    std::vector<int> swapWeight{1,1,1,1};
    auto sw=fixedGroups(swapWeight,{{0,1,1,true},{2,3,1,true}});
    assert((move({0,1,2,3},swapWeight,sw,{0,0,1,1},2,2,0,0,1)==Layout{2,3,0,1}));
    // Adjacent original bridge cells survive; incompatible new seams close.
    std::vector<unsigned char> walk(8*4,1);
    auto no=[](int,int,bool,int){return false;};
    auto before=scanLayout({0,1},2,1,4,walk,no);
    auto after=scanLayout({1,0},2,1,4,walk,no);
    assert(before.major==1&&after.major==2);
    // GAT and GND are separate gates: a permutation can preserve the
    // collision mask while splitting the continuous visible terrain.
    std::vector<unsigned char> ground(12*4,0);
    for(int y=0;y<4;++y)for(int x=0;x<8;++x)ground[y*12+x]=1;
    auto groundOriginal=hro_structure::surface(12,4,ground);
    assert(hro_structure::preservesSurface(groundOriginal,scanSurface({0,1,2},3,1,4,ground)));
    auto splitGround=scanSurface({0,2,1},3,1,4,ground);
    assert(splitGround.total==groundOriginal.total&&splitGround.major==2);
    assert(!hro_structure::preservesSurface(groundOriginal,splitGround));
    assert(!hro_structure::noNewDetached(groundOriginal,splitGround));
    // A one-cell island is below the old "major region" threshold.
    std::vector<unsigned char> scrap(20*20,0);
    for(int y=0;y<10;++y)for(int x=0;x<10;++x)scrap[y*20+x]=1;
    auto intact=hro_structure::surface(20,20,scrap);
    scrap[0]=0;scrap[19*20+19]=1;
    auto detached=hro_structure::surface(20,20,scrap);
    assert(hro_structure::preservesSurface(intact,detached));
    assert(!hro_structure::noNewDetached(intact,detached));
    assert(hro_structure::noNewDetached(detached,detached));
    assert(scanSurface({0,0,2},3,1,4,ground).total==0);
    // Flat connected terrain: each accepted step must pass the same validator.
    std::vector<int> w(9,1);
    auto g=fixedGroups(w,{});
    std::vector<unsigned char> flat(12*12,1);
    auto src=hro_topology::scan(12,12,flat);
    auto join=[](int,int,bool,int){return true;};
    auto check=[&](const Layout& l){return hro_topology::acceptable(src,scanLayout(l,3,3,4,flat,join));};
    std::mt19937 rng(1336036464);
    auto result=search(w,g,3,3,30,14,rng,check,[]{return false;});
    assert(!result.candidates.empty()&&result.accepted>0);
    for(const auto& l:result.candidates)assert(check(l)&&hro_remake::novelty(l,w,3)>=14);
    std::mt19937 rng2(1336036464);
    auto again=search(w,g,3,3,30,14,rng2,check,[]{return false;});
    assert(result.candidates==again.candidates);
    auto rejected=search(w,g,3,3,30,14,rng,[](const Layout&){return false;},[]{return false;});
    assert(rejected.candidates.empty()&&rejected.accepted==0);
    // A conservative but safe reconstruction must reach final validation,
    // even when a requested 18% cannot be achieved. Strict mode rejects it.
    std::vector<int> small(25,1);
    auto sg=fixedGroups(small,{});
    auto restricted=[&](const Layout& l){return hro_remake::novelty(l,small,5)<=10;};
    std::mt19937 lowSeed(1922399208);
    auto low=search(small,sg,5,5,18,5,lowSeed,restricted,[]{return false;});
    assert(!low.candidates.empty()&&low.best>=5&&low.best<=10);
    for(const auto& l:low.candidates)assert(restricted(l)&&hro_remake::novelty(l,small,5)>=5);
    std::mt19937 strictSeed(1922399208);
    auto strict=search(small,sg,5,5,18,18,strictSeed,restricted,[]{return false;});
    assert(strict.candidates.empty()&&strict.best==low.best);
    // Exact progress: 2 cells in 1000 can be meaningful even when rounded to 0%.
    std::vector<int> tiny(10,1);tiny[0]=1000;
    Layout tinyIds(10);std::iota(tinyIds.begin(),tinyIds.end(),0);
    std::swap(tinyIds[1],tinyIds[2]);
    assert(changedMass(tinyIds,tiny,10)==2&&hro_remake::novelty(tinyIds,tiny,10)==0);
    // Real mine GAT, padded to fragment boundaries; no reserved border paths.
    constexpr int size=320,block=32,cols=10;
    std::vector<unsigned char> mine(size*size,0);
    std::vector<int> weights(cols*cols,0);
    for(int y=0;y<299;++y)for(int x=0;x<299;++x)if(bit(walkMask,y*300+x)){
        mine[y*size+x]=1;++weights[y/block*cols+x/block];
    }
    for(int y=0;y<150;++y)for(int x=0;x<150;++x)if(!bit(blackMask,y*150+x))
        ++weights[y/16*cols+x/16];
    Layout identity(cols*cols);std::iota(identity.begin(),identity.end(),0);
    std::vector<unsigned char> realFloor(160*160,0),unpaddedFloor(150*150,0);
    for(int y=0;y<150;++y)for(int x=0;x<150;++x){
        auto v=!bit(blackMask,y*150+x);
        realFloor[y*160+x]=v;unpaddedFloor[y*150+x]=v;
    }
    auto realSurface=hro_structure::surface(150,150,unpaddedFloor);
    auto paddedSurface=scanSurface(identity,cols,cols,16,realFloor);
    assert(realSurface.total==13264&&hro_structure::preservesSurface(realSurface,paddedSurface));
    auto original=hro_topology::scan(size,size,mine);
    assert(original.total==24971&&original.major==1);
    auto unchanged=scanLayout(identity,cols,cols,block,mine,no);
    assert(unchanged.total==original.total&&unchanged.largest==original.largest&&unchanged.major==1);
    auto mineCheck=[&](const Layout& l){return hro_topology::acceptable(original,scanLayout(l,cols,cols,block,mine,join));};
    auto mineResult=search(weights,fixedGroups(weights,{}),cols,cols,18,5,rng,mineCheck,[]{return false;},2400);
    assert(!mineResult.candidates.empty());
    for(const auto& l:mineResult.candidates)assert(mineCheck(l)&&hro_remake::novelty(l,weights,cols)>=5);
}
