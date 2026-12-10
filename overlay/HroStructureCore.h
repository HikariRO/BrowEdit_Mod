#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace hro_structure {
struct Surface {
    std::size_t total=0, largest=0, major=0, regions=0;
};
inline Surface surface(int w,int h,const std::vector<unsigned char>& floor) {
    Surface result;
    if(w<=0 || h<=0 || floor.size()!=std::size_t(w)*h) return result;
    std::vector<unsigned char> seen(floor.size(),0);
    std::vector<std::size_t> q;
    for(std::size_t i=0;i<floor.size();++i) {
        if(!floor[i] || seen[i]) continue;
        q.clear();q.push_back(i);seen[i]=1;
        for(std::size_t head=0;head<q.size();++head) {
            auto k=q[head];int x=int(k%w),y=int(k/w);
            auto add=[&](std::size_t n) {
                if(floor[n] && !seen[n]) {seen[n]=1;q.push_back(n);}
            };
            if(x>0)add(k-1);
            if(x+1<w)add(k+1);
            if(y>0)add(k-w);
            if(y+1<h)add(k+w);
        }
        result.total+=q.size();++result.regions;
        result.largest=(std::max)(result.largest,q.size());
        if(q.size()>=16)++result.major;
    }
    return result;
}
inline bool preservesSurface(const Surface& before,const Surface& after) {
    if(!before.total || !after.total) return false;
    if(after.total*100ULL<before.total*97ULL || after.major>before.major) return false;
    // Allow a 2 percentage point drop in coverage of the principal surface.
    return after.largest*100.0/after.total+2.0>=before.largest*100.0/before.total;
}
// The standard surface gate ignores small components. For the visual
// remake, preserve even small original islands, but reject additional
// detached material (including single-cell scraps).
inline bool noNewDetached(const Surface& before,const Surface& after) {
    return before.total>0&&after.total>0&&after.regions<=before.regions&&
        after.total-after.largest<=before.total-before.largest;
}
inline bool shortConnection(int dx,int dy,float dh) {
    const int d=std::abs(dx)+std::abs(dy);
    return d>0 && d<=12 && std::isfinite(dh) && std::abs(dh)<=4.0f*d;
}
inline int longestRun(const std::vector<unsigned char>& v) {
    int best=0,run=0;
    for(auto b:v) {run=b?run+1:0;best=(std::max)(best,run);}
    return best;
}
inline bool compatibleCut(float a,float b,float c,float d,bool wall) {
    return !wall && std::isfinite(a) && std::isfinite(b) && std::isfinite(c) &&
        std::isfinite(d) && std::abs(a-c)<=5.0f && std::abs(b-d)<=5.0f;
}
inline bool retainsNavigation(std::size_t oldCount,std::size_t newCount,
        std::size_t oldRegions,std::size_t newRegions,
        std::size_t oldVoid,std::size_t newVoid) {
    return oldCount>0 && newCount*100ULL>=oldCount*95ULL &&
        newRegions>0 && newRegions<=(std::max)(std::size_t(1),oldRegions) &&
        newVoid<=oldVoid;
}
}
