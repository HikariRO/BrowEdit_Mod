#include "../overlay/HroPlanRelief.h"
#include "../overlay/HroPlanCore.h"
#include <cassert>
#include <cmath>
int main(){
    using namespace hro_relief;
    Pads pads(40,40,42,24);float level=0;
    assert(pads.add(8,10,19,12,level));
    for(int y=10;y<12;++y)for(int x=8;x<19;++x){
        auto z=pads.apply(x,y,cell(x,y,42,24));
        for(float h:z)assert(std::abs(h-level)<0.0001f);
        auto a=subcell(z,0,0);for(float h:a)assert(std::abs(h-level)<0.0001f);
    }
    float other=0;assert(!pads.add(18,11,22,14,other));
    assert(pads.add(22,20,25,24,other));
    for(int y=0;y<39;++y)for(int x=0;x<39;++x){
        auto a=pads.apply(x,y,cell(x,y,42,24)),b=pads.apply(x+1,y,cell(x+1,y,42,24)),
             c=pads.apply(x,y+1,cell(x,y+1,42,24));
        assert(a[1]==b[0]&&a[3]==b[2]&&a[2]==c[0]&&a[3]==c[1]);
    }
    for(unsigned seed:{0u,42u,999u})for(int y=0;y<40;++y)for(int x=0;x<40;++x){
        auto a=cell(x,y,seed,30),b=cell(x+1,y,seed,30),c=cell(x,y+1,seed,30);
        assert(a[1]==b[0]&&a[3]==b[2]&&a[2]==c[0]&&a[3]==c[1]);
        auto tl=subcell(a,0,0),tr=subcell(a,1,0),bl=subcell(a,0,1),br=subcell(a,1,1);
        assert(tl[1]==tr[0]&&tl[3]==tr[2]&&tl[2]==bl[0]&&tl[3]==bl[1]);
        assert(tr[3]==br[1]&&bl[3]==br[2]&&br[3]==a[3]);
        for(auto q:{tl,tr,bl,br})assert(*std::max_element(q.begin(),q.end())-*std::min_element(q.begin(),q.end())<4);
        assert((cell(x,y,seed,0)==Heights{0,0,0,0}));
    }
    for(unsigned seed=0;seed<32;++seed){
        for(int dim:{32,150}){
            auto p=hro_plan::irregularDungeon(dim,dim,seed,4,3,35,true);
            assert(hro_plan::scan(p.gat).regions==1);
            assert(p.gat.types==hro_plan::irregularDungeon(dim,dim,seed,4,3,35,true).gat.types);
            if(dim==150)assert(p.gat.types!=hro_plan::irregularDungeon(dim,dim,seed,4,3,35,false).gat.types);
        }
    }
}
