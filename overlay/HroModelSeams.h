#pragma once
#include <algorithm>
#include <cmath>
#include <set>
#include <utility>
#include <vector>
namespace hro_model {
struct Point {float x,y;};
struct Cross {int a,b;};
inline std::vector<Cross> crossings(Point a,Point b,Point c,int columns,int rows,int size) {
    std::vector<Cross> out;
    if(columns<=0||rows<=0||size<=0)return out;
    const Point p[]={a,b,c};
    for(auto v:p)if(!std::isfinite(v.x)||!std::isfinite(v.y))return out;
    // A real crossing requires geometry strictly on BOTH sides of a seam.
    // Intersect the projected triangle with each seam, then enumerate only
    // the block edges hit by that intersection, not its bounding rectangle.
    for(int axis=0;axis<2;++axis) {
        auto u=[&](Point v){return axis?v.y:v.x;};
        auto v=[&](Point q){return axis?q.x:q.y;};
        const float lo=(std::min)({u(a),u(b),u(c)}),hi=(std::max)({u(a),u(b),u(c)});
        const int limit=axis?rows:columns,other=axis?columns:rows;
        if(hi-lo<0.0001f || hi<=0 || lo>=float(limit)*size)continue;
        int begin=(std::max)(1,int(std::floor((std::max)(0.0f,lo)/size)));
        int end=(std::min)(limit-1,int(std::floor((std::min)(float(limit)*size,hi)/size)));
        for(int line=begin;line<=end;++line) {
            float cut=float(line*size);
            if(!(lo<cut-0.0001f&&hi>cut+0.0001f))continue;
            float mn=0,mx=0;bool got=false;
            auto sample=[&](float value){if(!got){mn=mx=value;got=true;}else{mn=(std::min)(mn,value);mx=(std::max)(mx,value);}};
            for(int i=0;i<3;++i) {
                Point x=p[i],y=p[(i+1)%3];float ux=u(x),uy=u(y);
                if(std::abs(ux-cut)<0.0001f)sample(v(x));
                if((ux<cut&&uy>cut)||(ux>cut&&uy<cut))sample(v(x)+(v(y)-v(x))*(cut-ux)/(uy-ux));
            }
            if(!got||mx<0||mn>=float(other)*size)continue;
            int first=(std::max)(0,int(std::floor((std::max)(0.0f,mn)/size)));
            int last=(std::min)(other-1,int(std::floor((std::min)(float(other)*size,mx)/size)));
            for(int k=first;k<=last;++k) {
                int left=axis?(line-1)*columns+k:k*columns+line-1;
                out.push_back({left,left+(axis?columns:1)});
            }
        }
    }
    return out;
}
inline long long brokenPenalty(const std::vector<int>& layout,int columns,
    const std::set<std::pair<int,int>>& seams) {
    if(columns<=0)return 0;
    std::vector<int> dest(layout.size(),-1);
    for(std::size_t i=0;i<layout.size();++i)if(layout[i]>=0&&std::size_t(layout[i])<dest.size())dest[layout[i]]=int(i);
    long long cost=0;
    for(auto e:seams) {
        if(e.first<0||e.second<0||std::size_t(e.first)>=dest.size()||std::size_t(e.second)>=dest.size())continue;
        int a=dest[e.first],b=dest[e.second];if(a<0||b<0)continue;
        if(b%columns-a%columns!=e.second%columns-e.first%columns ||
           b/columns-a/columns!=e.second/columns-e.first/columns)cost+=250000;
    }
    return cost;
}
}
