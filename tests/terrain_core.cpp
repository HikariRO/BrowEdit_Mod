#include "../overlay/HroTerrainCore.h"
#include "../overlay/HroTopologyCore.h"
#include "fixtures/ein_dun02_masks.h"
#include <cassert>
using namespace hro_terrain;
static bool bit(const char* hex,int i) {
    char c=hex[i/4];int v=c<='9'?c-'0':c-'a'+10;
    return (v>>(i%4))&1;
}
int main() {
    assert(blackTexture("BLACK.BMP")&&blackTexture("data\\texture\\black.bmp"));
    assert(!blackTexture("blackrock.bmp")&&!blackTexture("i_dun05.bmp"));
    assert(!meaningful(false,false)&&meaningful(false,true));
    assert(!seamWall(false,false,0,0,30,30));
    assert(!seamWall(true,true,0,0,0,0));
    assert(!seamWall(false,true,1,1,1.05f,1.05f));
    assert(seamWall(true,false,0,0,30,30));
    assert(seamWall(false,true,0,0,0,2));
    std::vector<unsigned char> walk(90000);
    int dark=0,darkWalk=0,visual=0,meaning=0,excluded=0;
    for(int y=0;y<300;++y)for(int x=0;x<300;++x) {
        walk[y*300+x]=bit(walkMask,y*300+x);
        if((x==299||y==299)&&walk[y*300+x])++excluded;
        if(x<299&&y<299&&walk[y*300+x]&&bit(blackMask,(y/2)*150+x/2))++darkWalk;
    }
    for(int y=0;y<150;++y)for(int x=0;x<150;++x) {
        bool b=bit(blackMask,y*150+x),p=false;
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx) {
            int gx=x*2+dx,gy=y*2+dy;
            if(gx<299&&gy<299&&walk[gy*300+gx])p=true;
        }
        dark+=b;visual+=!b;meaning+=meaningful(!b,p);
    }
    auto actual=hro_topology::scan(300,300,walk);
    assert(dark==9236&&visual==13264&&meaning==13354);
    assert(darkWalk==200&&excluded==599&&actual.total==24971&&actual.largest==24971&&actual.regions==1);
    assert(rankConnectivity(20000,24971)==80&&rankConnectivity(24971,24971)==100);
    // Two regions separated by a blocked cell on a safe seam.
    std::vector<int> owner(6*5,-1);owner[7]=0;owner[9]=1;
    auto path=connection(6,5,owner,{7},[](int i){return i==8;},[](int,int){return true;});
    assert((path==std::vector<int>{7,8,9}));
    // Do not open a void or cross a wall, and do not exceed the path budget.
    assert(connection(6,5,owner,{7},[](int){return false;},[](int,int){return true;}).empty());
    assert(connection(6,5,owner,{7},[](int i){return i==8;},[](int a,int b){return !(a==8&&b==9);}).empty());
    owner[9]=-1;owner[10]=1;
    assert(connection(6,5,owner,{7},[](int){return true;},[](int,int){return true;},1).empty());
}
