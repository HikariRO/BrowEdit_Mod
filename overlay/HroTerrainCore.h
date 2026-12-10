#pragma once
#include <algorithm>
#include <cstddef>
#include <cmath>
#include <string>
#include <vector>
namespace hro_terrain {
inline bool blackTexture(std::string name) {
    auto slash=name.find_last_of("/\\");
    if(slash!=std::string::npos)name.erase(0,slash+1);
    for(char& c:name)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
    return name=="black.bmp";
}
// A dark tile is not usable floor merely because it has a GND tile reference.
// Existing GAT lanes on dark tiles are preserved and counted separately.
inline bool meaningful(bool visible,bool walkable) {return visible||walkable;}
// A new seam needs a visual wall only when there is actual terrain on at
// least one side and a non-degenerate vertical face. Black/void tiles alone
// must never produce a new textured wall.
inline bool seamWall(bool a,bool b,float h1,float h2,float n1,float n2) {
    return (a||b)&&std::isfinite(h1)&&std::isfinite(h2)&&std::isfinite(n1)&&std::isfinite(n2)&&
        (std::abs(h1-n1)>0.1f||std::abs(h2-n2)>0.1f);
}
inline int rankConnectivity(std::size_t largest,std::size_t original) {
    return original?int((std::min)(100ULL,largest*100ULL/original)):0;
}
// Multi-source BFS from the principal region's boundary. Only previously
// blocked cells explicitly approved by the caller may become a passage.
// An edge predicate checks the actual local geometry and walls.
template<class CanOpen,class CanCross>
std::vector<int> connection(int w,int h,const std::vector<int>& owner,
    const std::vector<int>& starts,CanOpen canOpen,CanCross canCross,int limit=12) {
    if(w<2||h<2||owner.size()!=std::size_t(w)*h||limit<1)return {};
    std::vector<int> parent(owner.size(),-2),depth(owner.size(),0),q;
    for(int s:starts)if(s>=0&&std::size_t(s)<owner.size()&&owner[s]==0&&parent[s]==-2) {
        parent[s]=-1;q.push_back(s);
    }
    for(std::size_t head=0;head<q.size();++head) {
        int i=q[head],x=i%w,y=i/w;
        const int next[]={x>0?i-1:-1,x+1<w-1?i+1:-1,y>0?i-w:-1,y+1<h-1?i+w:-1};
        for(int j:next) {
            if(j<0||parent[j]!=-2||owner[j]==0||!canCross(i,j))continue;
            if(owner[j]>0) {
                std::vector<int> path{j,i};
                for(int k=parent[i];k>=0;k=parent[k])path.push_back(k);
                std::reverse(path.begin(),path.end());return path;
            }
            if(depth[i]>=limit||!canOpen(j))continue;
            parent[j]=i;depth[j]=depth[i]+1;q.push_back(j);
        }
    }
    return {};
}
}
