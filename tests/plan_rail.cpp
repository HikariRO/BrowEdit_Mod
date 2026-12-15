#include "../overlay/HroPlanStyle.h"
#include <cassert>
int main(){
    using namespace hro_style;
    const std::string raw="mine_\xb7\xb9\xc0\xcf""01.rsm";
    const std::string latin="mine_\xc2\xb7\xc2\xb9\xc3\x80\xc3\x8f""01.rsm";
    assert(trackName(raw)&&trackName(latin)&&straightTrackName(raw)&&straightTrackName(latin));
    assert(trackName("mine_레일03.rsm")&&!straightTrackName("mine_레일03.rsm"));
    assert(straightTrackName("rail01.rsm")&&!trackName("rail_cart.rsm"));
    assert(railRole("mine_\xb1\xa4\xc2\xf7.rsm")==1);
    assert(railRole("mine_\xb9\xf6\xc6\xc0\xb8\xf1.rsm")==2);
    assert(railRole("crate.rsm")==0);
    assert(supportName("mine_\xb9\xf6\xc6\xc0\xb8\xf1.rsm"));
    std::vector<RepeatPoint> p;
    for(int i=0;i<8;++i)p.push_back({raw,22.0f*i,4,0,90,1.5f,1.5f,1.5f});
    for(int i=0;i<8;++i)p.push_back({raw,17.0f*i,10,0,90,1,1,1});
    auto pitch=repeatPitch(p,p[0],true,23);
    assert(pitch.evidence>=4&&std::abs(pitch.step-22)<0.1f);
    assert(repeatPitch(p,p[0],false,23).evidence==0);
    assert(repeatPitch({p[0],p[1]},p[0],true,23).evidence==0);
    assert(sameVariant(p[0],p[1])&&!sameVariant(p[0],p[8]));
    auto mirrored=p[0];mirrored.sx=-mirrored.sx;assert(!sameVariant(p[0],mirrored));
    auto sample=[](float x,float y,TrackCell& out){
        if(x>60)return false;
        out={x,y,x/20,{0,0,1,1}};return true;
    };
    auto run=trackRun(0,0,10,true,18,sample);
    assert(run.size()==7&&run.back().height==3);
    assert(trackRun(0,0,30,true,18,sample).size()==1);
    assert(trackRun(0,0,0,true,18,sample).empty());
    auto blocked=[](float,float,TrackCell&){return false;};
    assert(trackRun(0,0,10,true,18,blocked).empty());
    std::vector<MeshPoint> rails={{0,0,-2},{0,1,-2},{0,0,2},{0,1,2},
        {20,0,-2},{20,1,-2},{20,0,2},{20,1,2}};
    auto ends=railEnds(rails,true);
    assert(ends.compatible&&ends.length==20);
    assert(connectedPitch(20.1f,ends)==20.1f);
    assert(connectedPitch(22,ends)==20);
    assert(connectedPitch(26,ends)==0);
    for(auto& p:rails)if(p.x==20)p.z+=8;
    assert(!railEnds(rails,true).compatible);
    assert(connectedPitch(20,railEnds(rails,true))==0);
    std::vector<MeshPoint> rotated={{-2,0,0},{2,0,0},{-2,1,0},{2,1,0},
        {-2,0,20},{2,0,20},{-2,1,20},{2,1,20}};
    assert(railEnds(rotated,false).compatible);
    auto fallback=chooseRailSpacing({22,8},{20,false});
    assert(fallback.step==22&&fallback.evidence==8&&!fallback.verified);
    auto verified=chooseRailSpacing({22,8},ends);
    assert(verified.step==20&&verified.verified);
    assert(chooseRailSpacing({22,2},ends).evidence==0);
    assert(compactRailPitch(40,20)==20);
    assert(compactRailPitch(40,5)==40);
    assert(compactRailPitch(20,21)==20);
    assert(compactRailPitch(40,0)==40);
    assert(junctionName("mine/rail_curve.rsm")&&!junctionName("mine/rail01.rsm"));
    std::vector<JunctionPiece> js={{40,40,60,60,0,true,false},
        {20,46,40,54,0,false,true},{46,60,54,80,0,false,false},
        {60,46,80,54,10,false,true}};
    auto learned=learnJunctions(js);
    assert(learned.size()==1&&learned[0].members.size()==3);
    js[2].base=8;assert(learnJunctions(js).empty());
    std::vector<RailObservation> obs;
    for(int i=0;i<8;++i)obs.push_back({p[i],float(i)*22+100,150,4});
    auto np=neighbourPitch(obs,p[0],true,23);
    assert(np.evidence>=4&&std::abs(np.step-22)<0.1f);
    assert(neighbourPitch(obs,p[0],false,23).evidence==0);
    assert(neighbourPitch(obs,p[8],true,23).evidence==0);
    for(auto& o:obs)o.bottom=o.cx;
    assert(neighbourPitch(obs,p[0],true,23).evidence==0);
}
