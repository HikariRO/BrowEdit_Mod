#include "../overlay/HroPlanStyle.h"
#include <cassert>
int main(){
    using namespace hro_style;
    const std::string raw="mine_\xb7\xb9\xc0\xcf""01.rsm";
    const std::string latin="mine_\xc2\xb7\xc2\xb9\xc3\x80\xc3\x8f""01.rsm";
    assert(trackName(raw)&&trackName(latin)&&straightTrackName(raw)&&straightTrackName(latin));
    assert(trackName("mine_레일03.rsm")&&!straightTrackName("mine_레일03.rsm"));
    assert(straightTrackName("rail01.rsm")&&!trackName("rail_cart.rsm"));
    assert(supportName("mine_\xb9\xf6\xc6\xc0\xb8\xf1.rsm"));
    std::vector<RepeatPoint> p;
    for(int i=0;i<8;++i)p.push_back({raw,22.0f*i,4,0,90,1.5f,1.5f,1.5f});
    for(int i=0;i<8;++i)p.push_back({raw,17.0f*i,10,0,90,1,1,1});
    auto pitch=repeatPitch(p,p[0],true,23);
    assert(pitch.evidence>=4&&std::abs(pitch.step-22)<0.1f);
    assert(repeatPitch(p,p[0],false,23).evidence==0);
    assert(repeatPitch({p[0],p[1]},p[0],true,23).evidence==0);
}
