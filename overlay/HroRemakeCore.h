#pragma once
#include <algorithm>
#include <map>
#include <vector>
#include <cstddef>
#include <utility>
namespace hro_remake {
// A global translation (including added padding) is not a new layout.
// Measure the percentage of visible terrain outside the dominant translation.
inline int novelty(const std::vector<int>& layout,const std::vector<int>& weight,int columns) {
    if(columns<=0 || layout.size()!=weight.size()) return 0;
    std::map<std::pair<int,int>,long long> offsets;
    long long total=0,largest=0;
    std::vector<unsigned char> seen(weight.size(),0);
    for(std::size_t d=0;d<layout.size();++d) {
        const int s=layout[d];
        if(s<0 || std::size_t(s)>=weight.size() || seen[s]) return 0;
        seen[s]=1;
        if(weight[s]<=0) continue;
        const int dest=int(d);
        auto& n=offsets[{dest%columns-s%columns,dest/columns-s/columns}];
        n+=weight[s];total+=weight[s];largest=(std::max)(largest,n);
    }
    return total?int((total-largest)*100/total):0;
}
inline int minimumNovelty(int strength) {
    strength=(std::max)(10,(std::min)(100,strength));
    return 12+strength*23/100; // 14..35 percent, independent of global shift
}
inline int minimumPreRepairConnectivity(int strength) {
    strength=(std::max)(10,(std::min)(100,strength));
    return 88-strength*18/100; // final validation remains separate
}
inline std::vector<int> terrainKey(const std::vector<int>& layout,const std::vector<int>& weight) {
    std::vector<int> key;key.reserve(layout.size());
    for(int s:layout) key.push_back(s>=0 && std::size_t(s)<weight.size() && weight[s]>0?s:-1);
    return key;
}
// Openings on facing block edges: reward actual matching passages rather
// than raw contact between occupied squares; penalize unmatched openings.
inline long long edgeScore(const std::vector<unsigned char>& a,const std::vector<unsigned char>& b) {
    long long score=0;
    for(std::size_t i=0;i<a.size() && i<b.size();++i) {
        if(a[i] && b[i]) score-=50000;
        else if(a[i]!=b[i]) score+=18000;
    }
    return score;
}
}
