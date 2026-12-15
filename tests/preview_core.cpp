#include "../overlay/HroPreviewCore.h"
#include <cassert>
#include <sstream>
int main(){
    std::string b="GRAT";b.resize(14,0);b[6]=4;b[10]=2;
    for(int i=0;i<8;++i){std::string c(20,0);c[16]=char(i%2);b+=c;}
    std::istringstream in(b);auto p=hro_preview::gat(in);
    assert(p.gw==4&&p.gh==2&&p.w==256&&p.h==128);
    assert(p.rgba[0]==170&&p.rgba[4*64]==39);
    std::istringstream truncated(b.substr(0,30));assert(hro_preview::gat(truncated).rgba.empty());
    b[9]=1;std::istringstream huge(b);assert(hro_preview::gat(huge).rgba.empty());
}
