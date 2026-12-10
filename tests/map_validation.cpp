#include "../overlay/HroMapValidationCore.h"
#include <cassert>
#include <limits>
using namespace hro_validation;
int main() {
    for(int i: {0,2,3,4,6}) assert(walkable(i));
    for(int i: {-1,1,5,7}) assert(!walkable(i));
    std::vector<Cell> c(25);
    auto set=[&](int x,int y,int type,bool ground,float h=0) {c[y*5+x]={type,ground,true,h};};
    set(0,0,0,true);set(1,0,3,true);set(2,0,6,true,25);
    set(3,3,0,true);set(2,2,0,false);set(4,4,0,true);
    set(1,3,7,true);
    auto s=scan(5,5,c);
    assert(s.walk==5 && s.visibleWalk==4 && s.noGround.total==1);
    assert(s.regions==2 && s.largest==3 && s.isolated.total==1);
    assert(s.invalidType.total==1 && s.steep.total==1);
    set(3,0,0,true);set(3,1,0,true);set(3,2,0,true);
    s=scan(5,5,c);assert(s.regions==1 && s.largest==7);
    c[0].height=std::numeric_limits<float>::quiet_NaN();
    assert(scan(5,5,c).invalidHeight.total==1);
    assert(scan(5,5,{}).walk==0);
}
