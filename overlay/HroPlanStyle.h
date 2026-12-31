#pragma once
#include "HroPlanCore.h"
#include <cmath>
#include <limits>
#include <string>
namespace hro_style {
struct Material {int flat=0,blocked=0,steep=0,continuous=0;};
inline bool rockSecondary(Material m,Material primary){
    // A flat blocked floor, wall cap or isolated painted patch is not
    // sufficient evidence for a rock slope material.
    return m.steep>=12&&m.continuous>=8&&m.steep*100LL>=m.blocked*45LL&&
        m.steep*8LL>=primary.steep;
}
inline int rockMaterial(const std::vector<Material>& m){
    int best=-1;long long score=-1;
    // A material must actually occur on sloped blocked top faces.
    // Prefer connected areas, not isolated decorative textures.
    for(int i=0;i<int(m.size());++i){
        auto a=m[i];if(a.steep<8)continue;
        long long s=100LL*a.steep+25LL*a.continuous+2LL*a.blocked;
        if(s>score){score=s;best=i;}
    }
    return best;
}
inline bool legacyRailName(const std::string& s){
    // GRF / RSW names can be CP949 bytes, Latin-1 expanded to UTF-8,
    // or correctly decoded Unicode. Never rename the asset path.
    return s.find("\xb7\xb9\xc0\xcf")!=std::string::npos||
        s.find("\xc2\xb7\xc2\xb9\xc3\x80\xc3\x8f")!=std::string::npos||
        s.find("레일")!=std::string::npos;
}
inline bool trackName(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);
    auto slash=s.find_last_of("/\\");s=s.substr(slash==std::string::npos?0:slash+1);
    // Names are merely a suggestion. The operator can choose a model.
    if(s.find("cart")!=std::string::npos||s.find("bridge")!=std::string::npos||
       s.find("curve")!=std::string::npos||s.find("cross")!=std::string::npos||
       s.find("switch")!=std::string::npos||s.find("corner")!=std::string::npos||
       s.find("railing")!=std::string::npos||s.find("guardrail")!=std::string::npos)return false;
    return s.find("rail")!=std::string::npos||s.find("track")!=std::string::npos||
        legacyRailName(s)||s.find("선로")!=std::string::npos||s.find("철로")!=std::string::npos;
}
inline bool straightTrackName(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);
    if(!trackName(s))return false;
    // The audited mine uses rail01 as the common repeatable piece.
    // Other numbered Korean variants may be junctions or curves.
    if(legacyRailName(s))return s.find("01.rsm")!=std::string::npos||s.find("01.rsm2")!=std::string::npos;
    return s.find("03.rsm")==std::string::npos&&s.find("02.rsm")==std::string::npos;
}
inline bool junctionName(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);
    auto slash=s.find_last_of("/\\");s=s.substr(slash==std::string::npos?0:slash+1);
    if(legacyRailName(s))return s.find("02.rsm")!=std::string::npos||s.find("03.rsm")!=std::string::npos;
    bool rail=s.find("rail")!=std::string::npos||s.find("track")!=std::string::npos;
    return rail&&(s.find("curve")!=std::string::npos||s.find("cross")!=std::string::npos||
        s.find("switch")!=std::string::npos||s.find("corner")!=std::string::npos||
        s.find("02.rsm")!=std::string::npos||s.find("03.rsm")!=std::string::npos);
}
// Original ground-plane bounds, with the original instance index.
// Junction names are only candidates: require nearby perpendicular
// straight arms at the same elevation. This is footprint evidence,
// not a mesh-level proof of connected rails.
struct JunctionPiece {float x0,y0,x1,y1,base;bool junction,alongX;};
struct Junction {std::vector<int> members;float x0,y0,x1,y1,base;};
inline std::vector<Junction> learnJunctions(const std::vector<JunctionPiece>& pieces){
    std::vector<Junction> result;
    for(int i=0;i<int(pieces.size())&&result.size()<48;++i){
        auto a=pieces[i];if(!a.junction)continue;
        Junction j{{i},a.x0,a.y0,a.x1,a.y1,a.base};
        // Choose at most one nearest arm in each cardinal direction.
        std::array<int,4> best{-1,-1,-1,-1};
        std::array<float,4> score{1e9f,1e9f,1e9f,1e9f};
        for(int k=0;k<int(pieces.size());++k){
            auto b=pieces[k];if(b.junction||std::abs(a.base-b.base)>2)continue;
            float dx=(b.x0+b.x1-a.x0-a.x1)*0.5f,dy=(b.y0+b.y1-a.y0-a.y1)*0.5f;
            float gap=b.alongX?(std::max)({0.0f,a.x0-b.x1,b.x0-a.x1}):
                (std::max)({0.0f,a.y0-b.y1,b.y0-a.y1});
            float cross=b.alongX?(std::max)({0.0f,a.y0-b.y1,b.y0-a.y1}):
                (std::max)({0.0f,a.x0-b.x1,b.x0-a.x1});
            float along=b.alongX?std::abs(dx):std::abs(dy);
            if(gap>3||cross>1||along<3||along>45)continue;
            // Do not mistake a parallel piece overlapping the middle
            // of the junction for an outward arm.
            if(along<(b.alongX?a.x1-a.x0:a.y1-a.y0)*0.35f)continue;
            int d=b.alongX?(dx<0?0:1):(dy<0?2:3);
            float value=gap*10+cross*10+along;
            if(value<score[d]){score[d]=value;best[d]=k;}
        }
        if((best[0]<0&&best[1]<0)||(best[2]<0&&best[3]<0))continue;
        for(int k:best)if(k>=0){
            auto b=pieces[k];j.members.push_back(k);
            j.x0=(std::min)(j.x0,b.x0);j.y0=(std::min)(j.y0,b.y0);
            j.x1=(std::max)(j.x1,b.x1);j.y1=(std::max)(j.y1,b.y1);
        }
        if(j.x1-j.x0<=100&&j.y1-j.y0<=100)result.push_back(std::move(j));
    }
    return result;
}
inline bool supportName(const std::string& s){
    return s.find("버팀목")!=std::string::npos||
        s.find("\xb9\xf6\xc6\xc0\xb8\xf1")!=std::string::npos||
        s.find("\xc2\xb9\xc3\xb6\xc3\x86\xc3\x80\xc2\xb8\xc3\xb1")!=std::string::npos;
}
// Roles are suggestions only. Actual association is learned from
// source positions; names alone never authorize overlapping a track.
inline int railRole(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);
    auto slash=s.find_last_of("/\\");s=s.substr(slash==std::string::npos?0:slash+1);
    if(supportName(s)||s.find("rail_support")!=std::string::npos||
       s.find("track_support")!=std::string::npos)return 2;
    if(s.find("cart")!=std::string::npos||s.find("trolley")!=std::string::npos||
       s.find("광차")!=std::string::npos||s.find("\xb1\xa4\xc2\xf7")!=std::string::npos||
       s.find("\xc2\xb1\xc2\xa4\xc3\x82\xc3\xb7")!=std::string::npos||
       s.find("수레")!=std::string::npos||s.find("\xbc\xf6\xb7\xb9")!=std::string::npos||
       s.find("\xc2\xbc\xc3\xb6\xc2\xb7\xc2\xb9")!=std::string::npos||
       s.find("카트")!=std::string::npos||s.find("\xc4\xab\xc6\xae")!=std::string::npos||
       s.find("\xc3\x84\xc2\xab\xc3\x86\xc2\xae")!=std::string::npos)return 1;
    return 0;
}
struct RepeatPoint{
    std::string asset;
    float x,y,z,rotation,sx,sy,sz;
};
struct Pitch {float step=0;int evidence=0;};
// Learn pitch from measured source object positions. Nearest aligned
// neighbors of the same model and scale, within its measured length.
inline Pitch repeatPitch(const std::vector<RepeatPoint>& points,const RepeatPoint& sample,bool alongX,float length){
    std::vector<const RepeatPoint*> matching;
    auto eq=[](float a,float b){return std::abs(std::abs(a)-std::abs(b))<0.035f;};
    for(auto& p:points)if(p.asset==sample.asset&&eq(p.sx,sample.sx)&&eq(p.sy,sample.sy)&&eq(p.sz,sample.sz)&&
        std::abs(std::remainder(p.rotation-sample.rotation,180.0f))<1.0f)matching.push_back(&p);
    if(!std::isfinite(length)||length<4||length>120)return {};
    std::array<int,241> bins{};std::array<float,241> totals{};
    for(auto p:matching){
        float nearest=1e9f;
        for(auto q:matching)if(q!=p&&std::abs(q->z-p->z)<=1.0f){
            float along=std::abs(alongX?q->x-p->x:q->y-p->y);
            float across=std::abs(alongX?q->y-p->y:q->x-p->x);
            if(across<=1.5f&&along>=length*0.70f&&along<=length*1.25f)
                nearest=(std::min)(nearest,along);
        }
        if(nearest<1e8f){
            int bin=int(std::round(nearest*2));
            if(bin>0&&bin<int(bins.size())){++bins[bin];totals[bin]+=nearest;}
        }
    }
    Pitch best;
    for(int i=1;i<int(bins.size())-1;++i){
        int n=bins[i-1]+bins[i]+bins[i+1];
        if(n>best.evidence){best.evidence=n;best.step=(totals[i-1]+totals[i]+totals[i+1])/n;}
    }
    if(best.evidence<4)return {};
    return best;
}
// Match an observed instance to the exact orientation and scale of the
// template. No synthetic rotations of mirrored or asymmetric meshes.
inline bool sameVariant(const RepeatPoint& a,const RepeatPoint& b){
    return a.asset==b.asset&&std::abs(std::remainder(a.rotation-b.rotation,360.0f))<1.0f&&
        std::abs(a.sx-b.sx)<0.035f&&std::abs(a.sy-b.sy)<0.035f&&std::abs(a.sz-b.sz)<0.035f;
}
// End profiles are sampled from transformed mesh vertices, not from
// the bounding box alone. A straight repeating piece needs matching
// geometry at both ends; a small amount of numerical/model tolerance
// is allowed. No scaling, arbitrary rotations or synthetic curves.
struct MeshPoint {float x,y,z;};
struct RailEnds {float length=0;bool compatible=false;};
inline RailEnds railEnds(const std::vector<MeshPoint>& points,bool alongX){
    if(points.size()<4)return {};
    float lo=1e9f,hi=-1e9f;
    auto u=[&](MeshPoint p){return alongX?p.x:p.z;};
    auto v=[&](MeshPoint p){return alongX?p.z:p.x;};
    for(auto p:points){
        if(!std::isfinite(p.x)||!std::isfinite(p.y)||!std::isfinite(p.z))return {};
        lo=(std::min)(lo,u(p));hi=(std::max)(hi,u(p));
    }
    float span=hi-lo;if(span<4||span>120)return {};
    float band=(std::min)(2.0f,span*0.12f);
    std::vector<MeshPoint> first,last;
    for(auto p:points){
        if(u(p)-lo<=band&&first.size()<512)first.push_back(p);
        if(hi-u(p)<=band&&last.size()<512)last.push_back(p);
    }
    if(first.size()<2||last.size()<2)return {span,false};
    // Compare the cross-section, with depth measured inward from each
    // end. Opposite endpoints of the longitudinal rails should coincide.
    auto count=[&](const std::vector<MeshPoint>& a,const std::vector<MeshPoint>& b){
        int hits=0;
        for(auto p:a)for(auto q:b){
            float d=v(p)-v(q),h=p.y-q.y;
            if(d*d+h*h<=1.0f){++hits;break;}
        }
        return hits;
    };
    return {span,count(first,last)*100>=int(first.size())*65&&
                 count(last,first)*100>=int(last.size())*65};
}
inline float connectedPitch(float observed,RailEnds ends){
    if(!ends.compatible||!std::isfinite(observed)||observed<=0||ends.length<=0)return 0;
    // Keep source spacing when it already joins. Otherwise correct a
    // small measured mismatch, not a completely different repeat pattern.
    float gap=observed-ends.length;
    if(std::abs(gap)<=0.25f)return observed;
    if(std::abs(gap)<=(std::min)(3.0f,ends.length*0.12f))return ends.length;
    return 0;
}
// Evidence from neighbouring instances is independent of the experimental
// endpoint profile. An invalid profile must not erase a known repeat.
struct RailSpacing {float step=0;int evidence=0;bool verified=false;};
inline RailSpacing chooseRailSpacing(Pitch observed,RailEnds ends){
    if(observed.evidence<4||!std::isfinite(observed.step)||observed.step<=0)return {};
    float step=connectedPitch(observed.step,ends);
    return {step>0?step:observed.step,observed.evidence,step>0};
}
// Find the repeated spacing of rendered centres, using the observed
// instance orientation/scale. Ignore elevated and side-by-side pieces.
struct RailObservation {RepeatPoint pivot;float cx,cy,bottom;};
inline Pitch neighbourPitch(const std::vector<RailObservation>& p,const RepeatPoint& sample,bool alongX,float span){
    if(!std::isfinite(span)||span<4||span>120)return {};
    std::vector<const RailObservation*> matching;
    for(const auto& a:p)if(sameVariant(a.pivot,sample))matching.push_back(&a);
    std::array<int,481> bins{};std::array<float,481> totals{};
    for(auto a:matching){
        float best=1e9f;
        for(auto b:matching)if(a!=b&&std::abs(a->bottom-b->bottom)<=2){
            float along=std::abs(alongX?a->cx-b->cx:a->cy-b->cy);
            float across=std::abs(alongX?a->cy-b->cy:a->cx-b->cx);
            if(across<=1.5f&&along>=span*0.70f&&along<=span*1.25f)best=(std::min)(best,along);
        }
        if(best<1e8f){
            int i=int(std::round(best*4));
            if(i>0&&i<int(bins.size())){++bins[i];totals[i]+=best;}
        }
    }
    Pitch result;
    for(int i=1;i<int(bins.size())-1;++i){
        int n=bins[i-1]+bins[i]+bins[i+1];
        if(n>result.evidence){result.evidence=n;result.step=(totals[i-1]+totals[i]+totals[i+1])/n;}
    }
    return result.evidence>=4?result:Pitch{};
}
// The source repeat can skip an intermediate piece. Close a measured
// positive gap on straight pieces without scaling the geometry. Keep
// extreme discrepancies as diagnostic evidence, not a guessed pitch.
inline float compactRailPitch(float observed,float meshSpan){
    if(!std::isfinite(observed)||!std::isfinite(meshSpan)||observed<=0||meshSpan<4)return observed;
    if(meshSpan>=observed*0.40f&&meshSpan<observed-0.25f)return meshSpan;
    return observed;
}
inline bool adjacentRailHeight(float a,float b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=1.0f;}
struct Rect {int x0,y0,x1,y1;};
inline Rect footprint(float x,float y,float halfX,float halfY,float margin=0){
    return {int(std::floor((x-halfX-margin)/5)),int(std::floor((y-halfY-margin)/5)),
        int(std::ceil((x+halfX+margin)/5))-1,int(std::ceil((y+halfY+margin)/5))-1};
}
inline bool clear(const hro_minimap::Grid& g,Rect r,const std::vector<unsigned char>& used){
    if(r.x0<1||r.y0<1||r.x1>=g.w-2||r.y1>=g.h-2||r.x0>r.x1||r.y0>r.y1)return false;
    for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x){
        auto i=std::size_t(y)*g.w+x;
        if(!hro_minimap::playable(g,x,y)||(!used.empty()&&used[i]))return false;
    }
    return true;
}
// Immutable summed-area table for the candidate-search phase only.
// Rebuild or use clear() once reservations change.
struct ClearIndex {
    int w,h;
    std::vector<int> sums;
    ClearIndex(const hro_minimap::Grid& g,const std::vector<unsigned char>& used):
        w(g.w),h(g.h),sums(std::size_t(w+1)*(h+1),0){
        for(int y=0;y<h;++y){
            int row=0;
            for(int x=0;x<w;++x){
                auto i=std::size_t(y)*w+x;
                row+=!hro_minimap::playable(g,x,y)||(!used.empty()&&used[i]);
                sums[std::size_t(y+1)*(w+1)+x+1]=sums[std::size_t(y)*(w+1)+x+1]+row;
            }
        }
    }
    bool clear(Rect r)const{
        if(r.x0<1||r.y0<1||r.x1>=w-2||r.y1>=h-2||r.x0>r.x1||r.y0>r.y1)return false;
        auto at=[&](int x,int y){return sums[std::size_t(y)*(w+1)+x];};
        return at(r.x1+1,r.y1+1)-at(r.x0,r.y1+1)-at(r.x1+1,r.y0)+at(r.x0,r.y0)==0;
    }
};
inline void mark(const hro_minimap::Grid& g,Rect r,std::vector<unsigned char>& used){
    for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x)used[std::size_t(y)*g.w+x]=1;
}
// A single piece can follow a local plateau. Neighboring pieces must
// have almost the same elevation, rather than forcing the whole run to
// share the extrema of one large bounding rectangle.
struct TrackCell {float x,y,height;Rect rect;};
template<class Sample>
inline std::vector<TrackCell> trackRun(float x,float y,float pitch,bool alongX,int cap,Sample sample){
    std::vector<TrackCell> run;
    if(!std::isfinite(pitch)||pitch<=0||cap<=0)return run;
    for(int k=0;k<cap;++k){
        TrackCell p{};
        if(!sample(x+(alongX?k*pitch:0),y+(alongX?0:k*pitch),p)||
           !std::isfinite(p.height)||(!run.empty()&&!adjacentRailHeight(run.back().height,p.height)))break;
        run.push_back(p);
    }
    return run;
}
// Conservative budget for coherent mining sidings. The reference is an
// upper bound, not a target to fill every available corridor.
struct RailwayBudget {
    int pieces=0, area=0, routes=0;
    bool permits(int count,int footprintArea)const {
        return routes>0&&count<=pieces&&footprintArea<=area;
    }
    void consume(int count,int footprintArea){pieces-=count;area-=footprintArea;--routes;}
};
inline RailwayBudget railwayBudget(int sourceRails,int sourceFloor,int destinationFloor,int density){
    if(sourceRails<=0||sourceFloor<=0||destinationFloor<=0||density<=0)return {};
    int d=(std::min)(density,100);
    int pieces=int((std::min)(1000LL,60LL*sourceRails*destinationFloor*d/(10000LL*sourceFloor)));
    int area=int(8LL*destinationFloor*d/10000);
    int routes=(std::min)(10,(std::max)(1,destinationFloor/3500));
    return {pieces,area,routes};
}
inline int railArea(Rect r){return (r.x1-r.x0+1)*(r.y1-r.y0+1);}
inline Rect railBounds(const std::vector<TrackCell>& run){
    auto rect=run.front().rect;
    for(const auto& p:run){
        rect.x0=(std::min)(rect.x0,p.rect.x0);rect.y0=(std::min)(rect.y0,p.rect.y0);
        rect.x1=(std::max)(rect.x1,p.rect.x1);rect.y1=(std::max)(rect.y1,p.rect.y1);
    }
    return rect;
}
inline bool separatedRail(Rect a,Rect b,int gap=4){
    return a.x1+gap<b.x0||b.x1+gap<a.x0||a.y1+gap<b.y0||b.y1+gap<a.y0;
}
inline bool usefulRailLength(int count,float pitch){
    return count>=4&&std::isfinite(pitch)&&pitch>0&&(count-1)*pitch>=50.0f;
}
// A siding must end near a real boundary or have space for a loading
// area beyond its end. Never assume a turn/switch where none was learned.
inline bool railTerminal(const hro_minimap::Grid& g,const ClearIndex& index,Rect r,bool alongX,bool positive){
    int cross=alongX?(r.y0+r.y1)/2:(r.x0+r.x1)/2;
    int edge=alongX?(positive?r.x1:r.x0):(positive?r.y1:r.y0);
    int sign=positive?1:-1;
    auto playable=[&](int along,int lateral){
        return alongX?hro_minimap::playable(g,along,lateral):hro_minimap::playable(g,lateral,along);
    };
    for(int k=1;k<=2;++k)if(!playable(edge+sign*k,cross))return true;
    int half=(alongX?r.y1-r.y0:r.x1-r.x0)/2+2;
    int a=edge+sign,b=edge+sign*3;
    if(a>b)std::swap(a,b);
    Rect loading=alongX?Rect{a,cross-half,b,cross+half}:Rect{cross-half,a,cross+half,b};
    return index.clear(loading);
}
inline bool fits(const hro_minimap::Grid& g,int x,int y,int radius,const std::vector<unsigned char>& used){
    if(x-radius<0||y-radius<0||x+radius>=g.w||y+radius>=g.h)return false;
    for(int yy=y-radius;yy<=y+radius;++yy)for(int xx=x-radius;xx<=x+radius;++xx)
        if(used[std::size_t(yy)*g.w+xx])return false;
    return true;
}
}
