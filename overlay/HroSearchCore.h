#pragma once
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <vector>
#include <utility>
namespace hro_search {
struct Link {int a,b,score; bool fixed;};
struct Partition {
    std::vector<std::vector<int>> groups;
    int maxNovelty=0;
};
inline Partition partition(const std::vector<int>& weights,std::vector<Link> links,int target=6) {
    const int n=int(weights.size());
    std::vector<int> root(n);std::iota(root.begin(),root.end(),0);
    std::vector<long long> mass(weights.begin(),weights.end());
    long long total=0;int count=0;
    for(int w:weights)if(w>0){total+=w;++count;}
    auto find=[&](int a){while(root[a]!=a){root[a]=root[root[a]];a=root[a];}return a;};
    auto join=[&](int a,int b){a=find(a);b=find(b);if(a==b)return;
        if(mass[a]<mass[b])std::swap(a,b);
        root[b]=a;mass[a]+=mass[b];--count;};
    auto valid=[&](const Link& e){return e.a>=0&&e.b>=0&&e.a<n&&e.b<n&&weights[e.a]>0&&weights[e.b]>0;};
    for(const auto& e:links)if(e.fixed&&valid(e))join(e.a,e.b);
    std::stable_sort(links.begin(),links.end(),[](const Link& a,const Link& b){return a.score>b.score;});
    const long long cap=(std::max)(1LL,total*45/100);
    const long long tiny=(std::max)(1LL,total/45);
    for(const auto& e:links) {
        if(!valid(e)||e.score<=0)continue;
        int a=find(e.a),b=find(e.b);if(a==b)continue;
        if(mass[a]+mass[b]>cap)continue;
        if(count>target || (std::min)(mass[a],mass[b])<tiny)join(a,b);
    }
    Partition p;std::vector<int> index(n,-1);long long largest=0;
    for(int i=0;i<n;++i)if(weights[i]>0) {
        int a=find(i);
        if(index[a]<0){index[a]=int(p.groups.size());p.groups.emplace_back();largest=(std::max)(largest,mass[a]);}
        p.groups[index[a]].push_back(i);
    }
    std::stable_sort(p.groups.begin(),p.groups.end(),[&](const auto& a,const auto& b){return mass[find(a.front())]>mass[find(b.front())];});
    if(total)p.maxNovelty=int((total-largest)*100/total);
    return p;
}
struct Budget {
    long long remaining;
    bool take(long long amount=1){if(amount<0||amount>remaining){remaining=0;return false;}remaining-=amount;return true;}
};
struct Fit {int ground=0,open=0,nearbyMatches=0;long long score=0;};
inline Fit fit(const std::vector<unsigned char>& a,const std::vector<unsigned char>& b,
               const std::vector<unsigned char>& ga,const std::vector<unsigned char>& gb) {
    Fit f;
    for(std::size_t k=0;k<ga.size()&&k<gb.size();++k)if(ga[k]&&gb[k])++f.ground;
    for(std::size_t k=0;k<a.size()&&k<b.size();++k){
        if(a[k]&&b[k]){++f.open;f.score-=50000;}
        else if(a[k]!=b[k])f.score+=18000;
        if(a[k])for(int shift=-4;shift<=4;++shift){
            auto j=static_cast<long long>(k)+shift;
            if(j>=0&&j<static_cast<long long>(b.size())&&b[std::size_t(j)]){++f.nearbyMatches;break;}
        }
    }
    return f;
}
}
