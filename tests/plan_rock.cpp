#include "../overlay/HroPlanCore.h"
#include "../overlay/HroPlanRock.h"
#include "fixtures/ein_dun02_masks.h"
#include <cassert>
static bool bit(const char* hex,int i){
    char c=hex[i/4];int v=c<='9'?c-'0':c-'a'+10;
    return (v>>(i%4))&1;
}
int main(){
    std::vector<unsigned char> mask(20*20,0);
    for(int y=7;y<12;++y)for(int x=7;x<12;++x)mask[y*20+x]=1;
    auto b=hro_rock::build(mask,20,20,4);
    assert(b.visible(6,7)&&!b.visible(0,0));
    assert(b.at(7,7)==0&&b.at(3,7)==4);
    for(int y=0;y<20;++y)for(int x=0;x<20;++x){
        auto a=b.cell(x,y,42,24,65);
        if(mask[y*20+x])assert(a==hro_relief::cell(x,y,42,24));
        if(x+1<20){auto n=b.cell(x+1,y,42,24,65);assert(a[1]==n[0]&&a[3]==n[2]);}
        if(y+1<20){auto n=b.cell(x,y+1,42,24,65);assert(a[2]==n[0]&&a[3]==n[1]);}
    }
    assert(b.cell(3,7,42,0,65)[0]==-65);
    hro_minimap::Grid ref{300,300,std::vector<hro_minimap::Byte>(90000,1)};
    for(int y=0;y<299;++y)for(int x=0;x<299;++x)
        if(bit(walkMask,y*300+x))ref.types[y*300+x]=0;
    assert(hro_plan::scan(ref).cells==24971);
    for(unsigned seed=0;seed<8;++seed){
        auto p=hro_plan::fromReference(ref,150,150,seed,4,4,65,true);
        assert(hro_plan::scan(p.gat).regions==1);
        // Real source fixture; no copying of source coordinates.
        assert(hro_plan::layoutDifference(ref,p.gat)>=65);
        assert(std::abs(hro_plan::densityPercent(ref)-hro_plan::densityPercent(p.gat))<=6);
        std::vector<unsigned char> f(150*150);
        for(int y=0;y<150;++y)for(int x=0;x<150;++x)f[y*150+x]=hro_plan::floor(p.gat,x,y);
        auto r=hro_rock::build(f,150,150,4);
        int extra=0;
        for(int y=0;y<150;++y)for(int x=0;x<150;++x)extra+=!f[y*150+x]&&r.visible(x,y);
        assert(extra>1000);
    }
}
