#pragma once
#include <algorithm>
#include <cstddef>
#include <vector>
namespace hro_topology {
struct Stats {std::size_t total=0,largest=0,major=0,regions=0;};
inline Stats scan(int w,int h,const std::vector<unsigned char>& walk) {
    Stats s;
    if(w<=1||h<=1||walk.size()!=std::size_t(w)*h)return s;
    std::vector<unsigned char> seen(walk.size(),0);
    std::vector<std::size_t> q;
    for(int y=0;y<h-1;++y)for(int x=0;x<w-1;++x) {
        auto i=std::size_t(y)*w+x;
        if(!walk[i]||seen[i])continue;
        q.clear();q.push_back(i);seen[i]=1;
        for(std::size_t k=0;k<q.size();++k) {
            auto a=q[k];int cx=int(a%w),cy=int(a/w);
            auto add=[&](std::size_t b){if(walk[b]&&!seen[b]){seen[b]=1;q.push_back(b);}};
            if(cx>0)add(a-1);
            if(cx+1<w-1)add(a+1);
            if(cy>0)add(a-w);
            if(cy+1<h-1)add(a+w);
        }
        s.total+=q.size();++s.regions;
        if(q.size()>=4)++s.major;
        s.largest=(std::max)(s.largest,q.size());
    }
    return s;
}
inline bool connectivity(const Stats& before,const Stats& after) {
    return before.total>0 && after.total>0 && after.major<=before.major &&
        after.largest*100ULL>=before.largest*95ULL;
}
inline bool acceptable(const Stats& before,const Stats& after) {
    return connectivity(before,after)&&after.total*100ULL>=before.total*95ULL;
}
inline bool closeBoth(bool a,bool b){return a&&b;}
}
