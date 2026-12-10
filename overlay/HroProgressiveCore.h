#pragma once
#include "HroTopologyCore.h"
#include "HroStructureCore.h"
#include "HroRemakeCore.h"
#include "HroSearchCore.h"
#include <numeric>
#include <map>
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
// Permute a GND mask using the same rigid block mapping as the final map.
// Unlike GAT, all GND rows and columns are meaningful, including the border.
inline hro_structure::Surface scanSurface(const Layout& layout,int cols,int rows,int bs,
    const std::vector<unsigned char>& source) {
    if(cols<=0||rows<=0||bs<=0||layout.size()!=std::size_t(cols)*rows)return {};
    const int w=cols*bs,h=rows*bs;
    if(source.size()!=std::size_t(w)*h)return {};
    std::vector<unsigned char> mask(source.size(),0),seen(layout.size(),0);
    for(int d=0;d<int(layout.size());++d){
        int s=layout[d];if(s<0||s>=int(layout.size())||seen[s])return {};seen[s]=1;
        for(int y=0;y<bs;++y){
            auto a=source.begin()+std::size_t(s/cols*bs+y)*w+s%cols*bs;
            auto b=mask.begin()+std::size_t(d/cols*bs+y)*w+d%cols*bs;
            std::copy_n(a,bs,b);
        }
    }
    return hro_structure::surface(w,h,mask);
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
// Exact mass outside the dominant translation, not a rounded percentage.
// Small safe improvements must not be discarded just because the integer
// percentage remains unchanged.
inline long long changedMass(const Layout& layout,const std::vector<int>& weights,int cols) {
    std::map<std::pair<int,int>,long long> offsets;
    long long total=0,largest=0;
    for(int d=0;d<int(layout.size());++d){
        const int s=layout[d];
        if(weights[s]<=0)continue;
        total+=weights[s];
        auto& m=offsets[{d%cols-s%cols,d/cols-s/cols}];
        m+=weights[s];largest=(std::max)(largest,m);
    }
    return total-largest;
}
struct Result {std::vector<Layout> candidates;int trials=0,accepted=0,best=0;};
// Start at identity; accept only topology-preserving, genuinely different
// intermediate layouts. Accumulate safe improvements across rounds, with
// periodic restarts; never return the source as a successful remake.
template<class Check,class Stop>
Result search(const std::vector<int>& weights,const std::vector<Layout>& groups,
    int cols,int rows,int target,int floor,std::mt19937& rng,Check check,Stop stop,int budget=2400) {
    Result out;
    if(cols<=0||rows<=0||weights.size()!=std::size_t(cols)*rows||groups.size()<2||budget<1)return out;
    Layout identity(weights.size()),groupOf(weights.size(),-1);
    std::iota(identity.begin(),identity.end(),0);
    for(int g=0;g<int(groups.size());++g)for(int s:groups[g])groupOf[s]=g;
    std::set<Layout> seen,emitted;
    std::map<int,Layout> milestones;
    Layout elite=identity;
    long long eliteMass=0;
    const int restarts=8,perRun=(std::max)(1,budget/restarts);
    auto remember=[&](const Layout& l){
        if(hro_remake::novelty(l,weights,cols)<floor)return;
        if(!emitted.insert(hro_remake::terrainKey(l,weights)).second)return;
        out.candidates.push_back(l);
    };
    for(int run=0;run<restarts&&out.trials<budget&&!stop();++run){
        // Keep cumulative improvements in most rounds; periodically restart
        // from the original to escape an unproductive branch.
        Layout current=run%4==3?identity:elite;
        long long mass=changedMass(current,weights,cols);
        Layout localBest=current;long long localMass=mass;
        for(int step=0;step<perRun&&out.trials<budget&&!stop();++step){
            int a=int(rng()%groups.size()),dx=0,dy=0;
            if(step%5<3){
                int b=int(rng()%groups.size());
                auto i=std::find(current.begin(),current.end(),groups[a].front());
                auto j=std::find(current.begin(),current.end(),groups[b].front());
                int p=int(i-current.begin()),q=int(j-current.begin());
                dx=q%cols-p%cols;dy=q/cols-p/cols;
            }else{
                dx=int(rng()%9)-4;dy=int(rng()%9)-4;
            }
            auto next=move(current,weights,groups,groupOf,cols,rows,a,dx,dy);
            if(next.empty())continue;
            const long long n=changedMass(next,weights,cols);
            // Equal-mass rearrangements may unlock a later improvement.
            // Never undo the best snapshot or revisit an examined layout.
            if(n<mass||n==0||!seen.insert(next).second)continue;
            ++out.trials;
            if(!check(next))continue;
            current=std::move(next);mass=n;++out.accepted;
            const int novelty=hro_remake::novelty(current,weights,cols);
            out.best=(std::max)(out.best,novelty);
            if(mass>localMass){localBest=current;localMass=mass;}
            if(mass>eliteMass){elite=current;eliteMass=mass;}
            // Keep intermediate safe candidates, including the conservative
            // ones, rather than only the highest-novelty endpoint.
            if(novelty>=floor && !milestones.count(novelty))
                milestones.emplace(novelty,current);
            if(novelty>=target){remember(current);break;}
        }
        remember(localBest);
    }
    remember(elite);
    for(const auto& item:milestones)remember(item.second);
    std::stable_sort(out.candidates.begin(),out.candidates.end(),[&](const Layout& a,const Layout& b){
        return changedMass(a,weights,cols)>changedMass(b,weights,cols);
    });
    // Sample the full novelty range, preserving both ambitious and
    // conservative alternatives for the real terrain validation.
    if(out.candidates.size()>8){
        std::vector<Layout> selected;
        const std::size_t last=out.candidates.size()-1;
        for(std::size_t k=0;k<8;++k)
            selected.push_back(std::move(out.candidates[k*last/7]));
        out.candidates=std::move(selected);
    }
    return out;
}
}
