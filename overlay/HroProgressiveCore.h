#pragma once
#include "HroTopologyCore.h"
#include "HroRemakeCore.h"
#include "HroSearchCore.h"
#include <numeric>
#include <random>
#include <set>
namespace hro_progressive {
using Layout=std::vector<int>;
inline std::vector<Layout> fixedGroups(const std::vector<int>& weights,const std::vector<hro_search::Link>& links) {
    const int n=int(weights.size());
    Layout parent(n),index(n,-1);std::iota(parent.begin(),parent.end(),0);
    auto root=[&](int a){while(parent[a]!=a){parent[a]=parent[parent[a]];a=parent[a];}return a;};
    for(auto e:links)if(e.fixed&&e.a>=0&&e.b>=0&&e.a<n&&e.b<n&&weights[e.a]>0&&weights[e.b]>0)
        parent[root(e.b)]=root(e.a);
    std::vector<Layout> groups;
    for(int i=0;i<n;++i)if(weights[i]>0) {
        int r=root(i);
        if(index[r]<0){index[r]=int(groups.size());groups.emplace_back();}
        groups[index[r]].push_back(i);
    }
    return groups;
}
// Translate a complete rigid group into empty space, or exchange it with
// another complete group of identical shape. Never split protected seams.
inline Layout move(const Layout& layout,const std::vector<int>& weights,
    const std::vector<Layout>& groups,const Layout& groupOf,int cols,int rows,int group,int dx,int dy) {
    if(cols<=0||rows<=0||layout.size()!=weights.size()||layout.size()!=std::size_t(cols)*rows||
        group<0||std::size_t(group)>=groups.size()||(!dx&&!dy))return {};
    const int n=int(layout.size());
    Layout pos(n,-1);
    for(int i=0;i<n;++i){int s=layout[i];if(s<0||s>=n||pos[s]>=0)return {};pos[s]=i;}
    Layout from,to,displaced,holes;
    std::vector<unsigned char> old(n,0),dest(n,0);
    for(int s:groups[group]){
        int p=pos[s],x=p%cols+dx,y=p/cols+dy;
        if(x<0||x>=cols||y<0||y>=rows)return {};
        int q=y*cols+x;from.push_back(p);to.push_back(q);old[p]=1;dest[q]=1;
    }
    int other=-1;
    for(int q:to)if(!old[q]&&weights[layout[q]]>0) {
        int g=groupOf[layout[q]];
        if(g<0||g==group||(other>=0&&other!=g))return {};
        other=g;
    }
    Layout next=layout;
    if(other>=0){
        if(groups[other].size()!=from.size())return {};
        // An exchange is legal only for disjoint footprints of equal shape.
        for(int q:to)if(old[q]||groupOf[layout[q]]!=other)return {};
        for(std::size_t k=0;k<from.size();++k)next[from[k]]=layout[to[k]];
    }else{
        for(int q:to)if(!old[q])displaced.push_back(layout[q]);
        for(int p:from)if(!dest[p])holes.push_back(p);
        if(holes.size()!=displaced.size())return {};
        for(std::size_t k=0;k<holes.size();++k)next[holes[k]]=displaced[k];
    }
    for(std::size_t k=0;k<from.size();++k)next[to[k]]=layout[from[k]];
    return next;
}
// Model the collision mask after incompatible NEW seams are closed.
// Original adjacent blocks retain their original GAT, including bridges.
template<class Join>
hro_topology::Stats scanLayout(const Layout& layout,int cols,int rows,int bs,
    const std::vector<unsigned char>& source,Join join) {
    if(cols<=0||rows<=0||bs<=0||layout.size()!=std::size_t(cols)*rows)return {};
    const int w=cols*bs,h=rows*bs;
    if(source.size()!=std::size_t(w)*h)return {};
    std::vector<unsigned char> walk(source.size(),0);
    std::vector<unsigned char> seen(layout.size(),0);
    for(int d=0;d<int(layout.size());++d){
        int s=layout[d];if(s<0||s>=int(layout.size())||seen[s])return {};seen[s]=1;
        for(int y=0;y<bs;++y){
            auto a=source.begin()+std::size_t(s/cols*bs+y)*w+s%cols*bs;
            auto b=walk.begin()+std::size_t(d/cols*bs+y)*w+d%cols*bs;
            std::copy_n(a,bs,b);
        }
    }
    auto close=[&](std::size_t a,std::size_t b,int l,int r,bool horizontal,int k){
        if(walk[a]&&walk[b]&&!join(l,r,horizontal,k))walk[a]=walk[b]=0;
    };
    for(int x=1;x<cols;++x)for(int y=0;y<h;++y){
        int l=layout[y/bs*cols+x-1],r=layout[y/bs*cols+x];
        if(r==l+1&&l/cols==r/cols)continue;
        std::size_t a=std::size_t(y)*w+x*bs-1;
        close(a,a+1,l,r,true,y%bs);
    }
    for(int y=1;y<rows;++y)for(int x=0;x<w;++x){
        int l=layout[(y-1)*cols+x/bs],r=layout[y*cols+x/bs];
        if(r==l+cols)continue;
        std::size_t a=std::size_t(y*bs-1)*w+x;
        close(a,a+w,l,r,false,x%bs);
    }
    return hro_topology::scan(w,h,walk);
}
struct Result {std::vector<Layout> candidates;int trials=0,accepted=0,best=0;};
// Start at identity; accept only topology-preserving, genuinely different
// intermediate layouts. Restart with different seeded proposals. Keep the
// best snapshot per restart; never return the source as a successful remake.
template<class Check,class Stop>
Result search(const std::vector<int>& weights,const std::vector<Layout>& groups,
    int cols,int rows,int target,int floor,std::mt19937& rng,Check check,Stop stop,int budget=480) {
    Result out;
    if(cols<=0||rows<=0||weights.size()!=std::size_t(cols)*rows||groups.size()<2||budget<1)return out;
    Layout identity(weights.size()),groupOf(weights.size(),-1);
    std::iota(identity.begin(),identity.end(),0);
    for(int g=0;g<int(groups.size());++g)for(int s:groups[g])groupOf[s]=g;
    std::set<Layout> emitted;
    const int restarts=6,perRun=(std::max)(1,budget/restarts);
    for(int run=0;run<restarts&&out.trials<budget&&!stop();++run){
        Layout current=identity;int novelty=0;
        std::set<Layout> tried;
        for(int step=0;step<perRun&&out.trials<budget&&!stop();++step){
            int a=int(rng()%groups.size()),dx=0,dy=0;
            if(step%3==0){
                int b=int(rng()%groups.size());
                auto i=std::find(current.begin(),current.end(),groups[a].front());
                auto j=std::find(current.begin(),current.end(),groups[b].front());
                int p=int(i-current.begin()),q=int(j-current.begin());
                dx=q%cols-p%cols;dy=q/cols-p/cols;
            }else{
                dx=int(rng()%7)-3;dy=int(rng()%7)-3;
            }
            auto next=move(current,weights,groups,groupOf,cols,rows,a,dx,dy);
            if(next.empty())continue;
            int n=hro_remake::novelty(next,weights,cols);
            if(n<=novelty||!tried.insert(next).second)continue;
            ++out.trials;
            if(!check(next))continue;
            current=std::move(next);novelty=n;++out.accepted;out.best=(std::max)(out.best,n);
            if(n>=target)break;
        }
        if(novelty>=floor&&emitted.insert(hro_remake::terrainKey(current,weights)).second)
            out.candidates.push_back(std::move(current));
    }
    std::stable_sort(out.candidates.begin(),out.candidates.end(),[&](const Layout& a,const Layout& b){
        return hro_remake::novelty(a,weights,cols)>hro_remake::novelty(b,weights,cols);
    });
    return out;
}
}
