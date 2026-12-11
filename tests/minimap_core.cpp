#include "../overlay/HroMinimapCore.h"
#include "fixtures/ein_dun02_masks.h"
#include <cassert>
#include <sstream>
using namespace hro_minimap;
static unsigned le(const std::string& s,int at,int n){
    unsigned v=0;for(int i=0;i<n;++i)v|=unsigned(static_cast<unsigned char>(s[at+i]))<<(i*8);return v;
}
int main(){
    Grid g{3,4,{0,1,2,3,4,5,6,0,1,2,3,4}};
    auto t=technical(g);
    assert(t.w==3&&t.h==4&&t.pixels[0]==18&&t.pixels[9]==16);
    std::ostringstream stream(std::ios::binary);
    assert(writeBmp(stream,t));auto s=stream.str();
    assert(s.substr(0,2)=="BM"&&le(s,2,4)==s.size()&&le(s,10,4)==1078);
    assert(le(s,14,4)==40&&le(s,18,4)==3&&le(s,22,4)==4&&le(s,26,2)==1&&le(s,28,2)==8);
    assert(le(s,30,4)==0&&le(s,34,4)==16&&le(s,46,4)==256);
    assert(s.size()==1094&&le(s,1078,1)==16&&le(s,1079,1)==17&&le(s,1080,1)==18&&le(s,1081,1)==0);
    assert(le(s,54+4*4,4)==0x00ff0000);
    assert(playable(g,0,0)&&!playable(g,1,0)&&!playable(g,2,0)&&!playable(g,0,3));
    auto a=classic(g,128,true,{{0,1},{2,2}});
    assert(a.pixels[0]==0); // rectangular map letterbox
    assert(a.pixels[64*128+30]==3); // original GAT water cell
    assert(std::count(a.pixels.begin(),a.pixels.end(),Byte(4))>0);
    auto b=classic(g,128,false);
    assert(std::count(b.pixels.begin(),b.pixels.end(),Byte(3))==0);
    Grid mine{300,300,std::vector<Byte>(90000)};
    for(int i=0;i<90000;++i){
        char c=walkMask[i/4];int v=c<='9'?c-'0':c-'a'+10;
        mine.types[i]=((v>>(i%4))&1)?0:1;
    }
    auto p=technical(mine);assert(p.w==300&&p.h==300);
    for(int y=0;y<300;++y)for(int x=0;x<300;++x)
        assert(p.pixels[y*300+x]==16+mine.types[(299-y)*300+x]);
    auto m=classic(mine,512,false);
    assert(m.w==512&&m.h==512);
    assert(std::count(m.pixels.begin(),m.pixels.end(),Byte(2))>65000);
    std::ostringstream bm(std::ios::binary);assert(writeBmp(bm,m));
    assert(bm.str().size()==263222);
}
