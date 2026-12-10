#include "../overlay/HroStructureCore.h"
#include <cassert>
#include <limits>
using namespace hro_structure;
int main() {
    std::vector<unsigned char> original(100,1), split=original;
    for(int y=0;y<10;++y)split[y*10+5]=0;
    auto a=surface(10,10,original),b=surface(10,10,split);
    assert(a.total==100 && a.major==1 && a.largest==100);
    assert(b.major==2 && !preservesSurface(a,b));
    split=original;split[0]=0;
    assert(preservesSurface(a,surface(10,10,split)));
    assert(shortConnection(4,4,20));
    assert(!shortConnection(13,0,0));
    assert(!shortConnection(1,1,20));
    assert(!shortConnection(1,1,std::numeric_limits<float>::quiet_NaN()));
    assert(longestRun({1,1,0,1,1,1,0})==3);
    assert(compatibleCut(1,2,2,3,false));
    assert(!compatibleCut(1,2,30,3,false));
    assert(!compatibleCut(1,2,2,3,true));
    assert(retainsNavigation(100,95,1,1,0,0));
    assert(!retainsNavigation(100,94,1,1,0,0));
    assert(!retainsNavigation(100,100,1,2,0,0));
    assert(!retainsNavigation(100,100,1,1,0,1));
}
