#pragma once
#include "HroPlanCore.h"
#include <cmath>
#include <limits>
#include <string>
namespace hro_style {
struct Material {int flat=0,blocked=0,steep=0,continuous=0;};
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
inline bool trackName(std::string s){
    for(auto& c:s)if(c>='A'&&c<='Z')c=char(c+32);
    auto slash=s.find_last_of("/\\");s=s.substr(slash==std::string::npos?0:slash+1);
    // Names are merely a suggestion. The operator can choose a model.
    if(s.find("cart")!=std::string::npos||s.find("bridge")!=std::string::npos||
       s.find("curve")!=std::string::npos||s.find("cross")!=std::string::npos||
       s.find("switch")!=std::string::npos||s.find("corner")!=std::string::npos||
       s.find("railing")!=std::string::npos||s.find("guardrail")!=std::string::npos)return false;
    return s.find("rail")!=std::string::npos||s.find("track")!=std::string::npos||
        s.find("레일")!=std::string::npos||s.find("선로")!=std::string::npos||s.find("철로")!=std::string::npos;
}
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
inline void mark(const hro_minimap::Grid& g,Rect r,std::vector<unsigned char>& used){
    for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x)used[std::size_t(y)*g.w+x]=1;
}
inline bool fits(const hro_minimap::Grid& g,int x,int y,int radius,const std::vector<unsigned char>& used){
    if(x-radius<0||y-radius<0||x+radius>=g.w||y+radius>=g.h)return false;
    for(int yy=y-radius;yy<=y+radius;++yy)for(int xx=x-radius;xx<=x+radius;++xx)
        if(used[std::size_t(yy)*g.w+xx])return false;
    return true;
}
}
