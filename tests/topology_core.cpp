#include "../overlay/HroTopologyCore.h"
#include <cassert>
using namespace hro_topology;
int main() {
    std::vector<unsigned char> a(100,0);
    for(int y=1;y<4;++y)for(int x=1;x<4;++x)a[y*10+x]=1;
    for(int y=6;y<8;++y)for(int x=6;x<8;++x)a[y*10+x]=1;
    auto s=scan(10,10,a);assert(s.major==2&&s.largest==9&&s.total==13);
    assert(acceptable(s,s)); // legitimate disconnected original
    auto b=a;b[2*10+2]=0;b[1*10+2]=0;b[3*10+2]=0;
    assert(!acceptable(s,scan(10,10,b)));
    a[9*10+9]=1;assert(scan(10,10,a).total==13);
    assert(!closeBoth(true,false)&&!closeBoth(false,true)&&closeBoth(true,true));
    // GAT bridge cells count even where GND is absent: the caller passes GAT.
    std::vector<unsigned char> bridge(100,0);
    for(int x=1;x<8;++x)bridge[2*10+x]=1;
    auto joined=scan(10,10,bridge);assert(joined.regions==1&&joined.largest==7);
    bridge[2*10+4]=0;assert(!acceptable(joined,scan(10,10,bridge)));
}
