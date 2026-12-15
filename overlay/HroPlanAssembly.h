#pragma once
#include "HroPlanStyle.h"
namespace hro_assembly {
inline int propTarget(int floor,int sourceFloor,int sourceModels,int density){
    if(floor<=0||density<=0)return 0;
    int estimated=sourceFloor>0&&sourceModels>0?
        int((std::min)(1200LL,1LL*floor*sourceModels*density/(100LL*sourceFloor))):
        int((std::min)(1200LL,1LL*floor*density/2400));
    return (std::min)(1200,(std::max)(1,estimated));
}
inline int lightTarget(int floor,int sourceFloor,int sourceLights,int density){
    if(floor<=0||density<=0)return 0;
    int estimated=sourceFloor>0&&sourceLights>0?
        int((std::min)(180LL,1LL*floor*sourceLights*density/(100LL*sourceFloor))):
        int((std::min)(180LL,1LL*floor*density/18000));
    return (std::min)(180,(std::max)(1,estimated));
}
struct Piece {float x0,y0,x1,y1,base;std::string asset;bool walkable=false;};
struct Group {std::vector<int> members;float x0,y0,x1,y1,base;int priority=0;};
inline std::vector<Group> learn(const std::vector<Piece>& p){
    std::vector<Group> out;
    std::vector<unsigned char> used(p.size(),0);
    for(int i=0;i<int(p.size())&&out.size()<96;++i){
        if(used[i])continue;
        auto a=p[i];
        Group g{{i},a.x0,a.y0,a.x1,a.y1,a.base};
        std::vector<std::pair<float,int>> nearby;
        for(int j=0;j<int(p.size());++j)if(j!=i&&!used[j]){
            auto b=p[j];
            float dx=(b.x0+b.x1-a.x0-a.x1)*0.5f;
            float dy=(b.y0+b.y1-a.y0-a.y1)*0.5f;
            if(dx*dx+dy*dy<=45*45&&std::abs(b.base-a.base)<=3)
                nearby.push_back({dx*dx+dy*dy,j});
        }
        std::sort(nearby.begin(),nearby.end());
        for(auto item:nearby){
            auto b=p[item.second];
            float x0=(std::min)(g.x0,b.x0),y0=(std::min)(g.y0,b.y0);
            float x1=(std::max)(g.x1,b.x1),y1=(std::max)(g.y1,b.y1);
            if(x1-x0>125||y1-y0>125)continue;
            g.x0=x0;g.y0=y0;g.x1=x1;g.y1=y1;g.members.push_back(item.second);
            if(g.members.size()>=26)break;
        }
        // Grow a composition along actual adjacent footprints. This
        // captures linked equipment instead of only a radius around seed.
        for(std::size_t k=1;k<g.members.size()&&g.members.size()<26;++k){
            auto a=p[g.members[k]];
            for(int j=0;j<int(p.size())&&g.members.size()<26;++j){
                if(used[j]||std::find(g.members.begin(),g.members.end(),j)!=g.members.end())continue;
                auto b=p[j];if(std::abs(b.base-g.base)>3)continue;
                float dx=(std::max)({0.0f,a.x0-b.x1,b.x0-a.x1});
                float dy=(std::max)({0.0f,a.y0-b.y1,b.y0-a.y1});
                if(dx*dx+dy*dy>64)continue;
                float x0=(std::min)(g.x0,b.x0),y0=(std::min)(g.y0,b.y0),
                    x1=(std::max)(g.x1,b.x1),y1=(std::max)(g.y1,b.y1);
                if(x1-x0>125||y1-y0>125)continue;
                g.x0=x0;g.y0=y0;g.x1=x1;g.y1=y1;g.members.push_back(j);
            }
        }
        if(g.members.size()<3)continue;
        bool varied=false;for(int j:g.members)if(p[j].asset!=a.asset)varied=true;
        if(!varied&&g.members.size()<4)continue;
        for(int j:g.members){used[j]=1;g.priority+=hro_style::supportName(p[j].asset)?10:1;}
        out.push_back(std::move(g));
    }
    return out;
}
inline std::vector<hro_style::Rect> groupFootprint(const Group& g,const std::vector<Piece>& pieces,float x,float y){
    std::vector<hro_style::Rect> result;
    for(int i:g.members){
        const auto& p=pieces[i];if(p.walkable)continue;
        result.push_back(hro_style::footprint(x+(p.x0+p.x1-g.x0-g.x1)*0.5f,
            y+(p.y0+p.y1-g.y0-g.y1)*0.5f,(p.x1-p.x0)*0.5f,(p.y1-p.y0)*0.5f));
    }
    return result;
}
// Only block the union of solid source footprints. The entire
// assembly still reserves its area and a clear outside detour.
inline int reservePieces(hro_minimap::Grid& g,hro_style::Rect area,
        const std::vector<hro_style::Rect>& pieces,int budget,const std::vector<unsigned char>& used){
    if(!hro_minimap::valid(g)||!hro_style::clear(g,{area.x0-1,area.y0-1,area.x1+1,area.y1+1},used))return -1;
    int w=area.x1-area.x0+1,h=area.y1-area.y0+1;
    if(w<=0||h<=0||w>64||h>64)return -1;
    // The caller rolls back to GAT 0; never reserve or overwrite water
    // or other special walkable types.
    for(int y=area.y0-1;y<=area.y1+1;++y)for(int x=area.x0-1;x<=area.x1+1;++x)
        if(g.types[std::size_t(y)*g.w+x]!=0)return -1;
    std::vector<unsigned char> mask(std::size_t(w)*h,0);
    int cost=0;
    for(auto r:pieces){
        if(r.x0<area.x0||r.y0<area.y0||r.x1>area.x1||r.y1>area.y1||r.x0>r.x1||r.y0>r.y1)return -1;
        for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x){
            auto& m=mask[std::size_t(y-area.y0)*w+x-area.x0];if(!m){m=1;++cost;}
        }
    }
    if(cost>budget)return -1;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(mask[std::size_t(y)*w+x])
        g.types[std::size_t(y+area.y0)*g.w+x+area.x0]=1;
    return cost;
}
inline int reserve(hro_minimap::Grid& g,hro_style::Rect r,int budget,const std::vector<unsigned char>& used){
    if(!hro_minimap::valid(g)||r.x0>r.x1||r.y0>r.y1||
       r.x0<2||r.y0<2||r.x1>=g.w-3||r.y1>=g.h-3)return 0;
    int cost=(r.x1-r.x0+1)*(r.y1-r.y0+1);
    if(cost>budget)return 0;
    hro_style::Rect ring{r.x0-1,r.y0-1,r.x1+1,r.y1+1};
    if(!hro_style::clear(g,ring,used))return 0;
    for(int y=ring.y0;y<=ring.y1;++y)for(int x=ring.x0;x<=ring.x1;++x)
        if(g.types[std::size_t(y)*g.w+x]!=0)return 0;
    for(int y=r.y0;y<=r.y1;++y)for(int x=r.x0;x<=r.x1;++x)
        g.types[std::size_t(y)*g.w+x]=1;
    return cost;
}
}
