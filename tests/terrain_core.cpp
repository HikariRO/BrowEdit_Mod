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
    assert(paintedBackground(22500,22500,dark));
    assert(!paintedBackground(22500,22499,dark));
    assert(!paintedBackground(22500,22500,0));
    // A black-backed mine with an interior empty square and a bridge.
    // The bridge and exterior padding must not receive new top faces.
    std::vector<BackingCell> backing(8*7);
    for(int y=1;y<=5;++y)for(int x=1;x<=6;++x)backing[y*8+x].top=true;
    backing[3*8+3].top=false;
    backing[3*8+4].top=false;backing[3*8+4].walk=true;
    backing[1*8+2].top=false;backing[1*8+2].wall=true;
    auto restored=backingCells(8,7,backing);
    assert((restored==std::vector<int>{10,27}));
    for(int i:restored)backing[i].top=true;
    assert(backingCells(8,7,backing).empty());
    assert(!backing[28].top&&backing[28].walk&&!backing[0].top);
    assert(backingCells(8,7,std::vector<BackingCell>(56)).empty());
    // Depth samples from the original perimeter, not the default padding.
    assert(backgroundDepth({80,80,80,35,-85})==80);
    assert(backgroundDepth({},42)==42);
    // Two black blocked faces at different elevations require an opaque wall.
    assert(backingGap(true,true,false,false,true,false,-85,-85,80,80));
    assert(!backingGap(true,true,false,false,true,false,80,80,80,80));
    assert(!backingGap(true,true,true,false,true,false,-85,-85,80,80));
    assert(!backingGap(true,true,false,false,false,false,-85,-85,80,80));
    assert(!backingGap(true,false,false,false,true,false,-85,-85,80,80));
    assert(!backingGap(true,true,false,false,true,true,-85,-85,80,80));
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
