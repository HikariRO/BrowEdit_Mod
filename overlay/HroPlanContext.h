#pragma once
#include "HroPlanStyle.h"
#include <array>
#include <limits>
namespace hro_context {
// Dimensionless local surroundings, measured outside the object footprint.
// Orientation is retained because the source object transform is retained.
struct Profile {
    std::array<int,4> sides{}; // left, right, bottom, top, percent accessible
    int openness=0;
    bool valid=false;
};
class Field {
    int w=0,h=0;
    std::vector<int> sums;
    int count(hro_style::Rect r)const{
        r.x0=(std::max)(0,r.x0);r.y0=(std::max)(0,r.y0);
        r.x1=(std::min)(w-1,r.x1);r.y1=(std::min)(h-1,r.y1);
        if(r.x0>r.x1||r.y0>r.y1)return 0;
        auto at=[&](int x,int y){return sums[std::size_t(y)*(w+1)+x];};
        return at(r.x1+1,r.y1+1)-at(r.x0,r.y1+1)-at(r.x1+1,r.y0)+at(r.x0,r.y0);
    }
    static int area(hro_style::Rect r){return (r.x1-r.x0+1)*(r.y1-r.y0+1);}
public:
    explicit Field(const hro_minimap::Grid& g){
        if(!hro_minimap::valid(g))return;
        w=g.w;h=g.h;sums.resize(std::size_t(w+1)*(h+1));
        for(int y=0;y<h;++y){
            int row=0;
            for(int x=0;x<w;++x){
                row+=hro_minimap::playable(g,x,y);
                sums[std::size_t(y+1)*(w+1)+x+1]=sums[std::size_t(y)*(w+1)+x+1]+row;
            }
        }
    }
    Profile sample(hro_style::Rect r)const{
        if(!w||r.x0<0||r.y0<0||r.x1>=w-1||r.y1>=h-1||r.x0>r.x1||r.y0>r.y1)return {};
        constexpr int d=4;
        std::array<hro_style::Rect,4> bands={{{r.x0-d,r.y0,r.x0-1,r.y1},
            {r.x1+1,r.y0,r.x1+d,r.y1},{r.x0,r.y0-d,r.x1,r.y0-1},
            {r.x0,r.y1+1,r.x1,r.y1+d}}};
        Profile p{};p.valid=true;
        for(int i=0;i<4;++i)p.sides[i]=count(bands[i])*100/area(bands[i]);
        hro_style::Rect expanded{r.x0-d,r.y0-d,r.x1+d,r.y1+d};
        p.openness=(count(expanded)-count(r))*100/(area(expanded)-area(r));
        return p;
    }
};
inline int mismatch(const Profile& origin,const Profile& destination){
    if(!origin.valid)return 600; // prefer measured evidence
    if(!destination.valid)return 600;
    int cost=2*std::abs(origin.openness-destination.openness);
    for(int i=0;i<4;++i)cost+=std::abs(origin.sides[i]-destination.sides[i]);
    return cost;
}
// Contextual classification only; no GAT changes or artificial regions.
enum class Zone { Narrow, Edge, Open };
inline Zone zone(const Profile& p){
    if(p.openness>=75)return Zone::Open;
    if(p.openness<=38)return Zone::Narrow;
    return Zone::Edge;
}
inline int groupAffinity(float x,float y,float x0,float y0,float x1,float y1){
    const float dx=(std::max)({0.0f,x0-x,x-x1});
    const float dy=(std::max)({0.0f,y0-y,y-y1});
    return dx*dx+dy*dy<=25*25;
}
inline int propCost(const Profile& source,const Profile& destination,bool associated,bool destinationAssociated){
    return mismatch(source,destination)+(associated&&!destinationAssociated?120:0);
}
inline int remainingProps(int target,int structuralObjects){return (std::max)(0,target-structuralObjects);}
}
