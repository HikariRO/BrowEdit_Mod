#pragma once
#include "HroPlanCore.h"
namespace hro_unified {
enum class Layout { Exact, Adaptive, Free };
inline bool imageRequired(Layout mode){return mode!=Layout::Free;}
inline bool preserveMask(Layout mode){return mode==Layout::Exact;}
// This is the interpreted plan, not an assertion that an arbitrary color
// raster can identify heights, assets or locations at sub-GAT resolution.
inline hro_plan::Plan interpret(const hro_plan::Raster& raster,int w,int h,hro_plan::Mode interpretation,int threshold,
                               const std::vector<hro_plan::Sample>& samples){
    return interpretation==hro_plan::Mode::Illustrated?hro_plan::illustrated(raster,w,h,samples):
        hro_plan::convert(raster,w,h,interpretation,threshold);
}
inline hro_plan::Plan freePlan(const hro_minimap::Grid& reference,int w,int h,unsigned seed,int depth,int passage,
                               int difference,bool organic,hro_plan::Family family,int coverage){
    if(hro_minimap::valid(reference))return hro_plan::fromReference(reference,w,h,seed,depth,passage,difference,organic,family);
    if(family==hro_plan::Family::Outdoor)return hro_plan::openTerrain(w,h,seed,coverage);
    hro_plan::Plan best;int bestError=101;
    for(unsigned i=0;i<12;++i){
        auto candidate=hro_plan::irregularDungeon(w,h,seed+0x9e3779b9u*i,depth,passage,
            coverage+int(i%6)*8-8,family==hro_plan::Family::Cavern&&organic);
        int error=std::abs(coverage-hro_plan::densityPercent(candidate.gat));
        if(error<bestError){bestError=error;best=std::move(candidate);}
    }
    return best;
}
// Keep semantic obstacles separate from cliff/void, even without physical
// water or building assets. Mixed GAT tiles retain their original GAT.
inline int protectedRole(const hro_plan::Plan& plan,int x,int y){
    const auto& g=plan.gat;
    if(x<0||y<0||2*x+1>=g.w||2*y+1>=g.h||plan.roles.size()!=g.types.size()||hro_plan::floor(g,x,y))return -1;
    int counts[6]{};
    for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
        int r=plan.roles[std::size_t(y*2+dy)*g.w+x*2+dx];
        if(r>=0&&r<6)++counts[r];
    }
    int best=-1;
    for(int r:{hro_plan::Water,hro_plan::Tree,hro_plan::Building})
        if(counts[r]&& (best<0||counts[r]>counts[best]))best=r;
    return best;
}
inline bool exactMatches(const hro_minimap::Grid& expected,const hro_minimap::Grid& actual){
    return expected.w==actual.w&&expected.h==actual.h&&expected.types==actual.types;
}
inline int collisionBudget(Layout mode,int available){return preserveMask(mode)?0:(std::max)(0,available);}
inline int changedCells(const hro_minimap::Grid& a,const hro_minimap::Grid& b){
    if(a.w!=b.w||a.h!=b.h||a.types.size()!=b.types.size())return -1;
    int total=0;for(std::size_t i=0;i<a.types.size();++i)total+=a.types[i]!=b.types[i];
    return total;
}
}
