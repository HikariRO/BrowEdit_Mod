#pragma once
#include "HroPlanRock.h"
#include <map>
#include <set>
#include <string>
#include <cstdint>
namespace hro_surface {
enum Role { Floor, FloorEdge, RockFoot, RockSlope, SideHigh, SideLow, FrontHigh, FrontLow };
using UV=std::array<float,8>;
inline UV full(){return {0,0,1,0,0,1,1,1};}
inline UV flipVertical(UV u){return {u[4],u[5],u[6],u[7],u[0],u[1],u[2],u[3]};}
inline bool validUV(const UV& u){
    for(float a:u)if(!std::isfinite(a)||std::abs(a)>16)return false;
    auto area=[&](int a,int b,int c){
        return (u[2*b]-u[2*a])*(u[2*c+1]-u[2*a+1])-(u[2*b+1]-u[2*a+1])*(u[2*c]-u[2*a]);
    };
    float a=area(0,1,2),b=area(3,2,1);
    return std::abs(a)>1e-6f&&std::abs(b)>1e-6f&&a*b>0;
}
inline unsigned hash(int x,int y,unsigned seed){
    unsigned n=unsigned(x)*73856093u ^ unsigned(y)*19349663u ^ seed;
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
inline float smoothNoise(int x,int y,unsigned seed,int scale=6){
    int ix=x/scale,iy=y/scale;
    float u=float(x%scale)/scale,v=float(y%scale)/scale;
    u=u*u*(3-2*u);v=v*v*(3-2*v);
    auto n=[&](int a,int b){return float(hash(a,b,seed)&65535u)/65535.0f;};
    return (1-v)*((1-u)*n(ix,iy)+u*n(ix+1,iy))+v*((1-u)*n(ix,iy+1)+u*n(ix+1,iy+1));
}
inline bool edge(const std::vector<unsigned char>& f,int w,int h,int x,int y){
    return x==0||y==0||x+1==w||y+1==h||!f[std::size_t(y)*w+x-1]||
        !f[std::size_t(y)*w+x+1]||!f[std::size_t(y-1)*w+x]||!f[std::size_t(y+1)*w+x];
}
struct Finish {
    UV uv=full();
    std::array<int,3> color{255,255,255};
    bool learned=false,atlas=false;
};
using Key=std::array<int,8>;
inline Key key(const UV& u){
    Key k{};for(int i=0;i<8;++i)k[i]=int(std::lround(u[i]*4096));return k;
}
struct Variant {UV uv;int count=0;};
struct Profile {
    int count=0;
    std::array<long long,3> colors{};
    std::map<Key,Variant> patterns;
    UV dominant=full();
    int atlasX=0,atlasY=0;
    std::vector<UV> atlas;
    void add(const UV& u,std::array<int,3> rgb){
        if(!validUV(u))return;
        ++count;
        for(int i=0;i<3;++i)colors[i]+=(std::max)(0,(std::min)(255,rgb[i]));
        auto k=key(u);auto it=patterns.find(k);
        if(it!=patterns.end()){++it->second.count;return;}
        if(patterns.size()<128)patterns.emplace(k,Variant{u,1});
    }
    void finalize(bool top){
        int best=0;
        for(const auto& p:patterns)if(p.second.count>best){best=p.second.count;dominant=p.second.uv;}
        if(!top||best==0)return;
        // Only infer a repeated atlas when every equal-size patch is
        // actually observed with the same orientation. No guessed cuts.
        float du=dominant[2]-dominant[0],dv=dominant[5]-dominant[1];
        constexpr float tol=0.0005f;
        if(std::abs(du)<tol||std::abs(dv)<tol||
           std::abs(dominant[3]-dominant[1])>tol||std::abs(dominant[4]-dominant[0])>tol||
           std::abs(dominant[6]-dominant[2])>tol||std::abs(dominant[7]-dominant[5])>tol)return;
        int nx=int(std::lround(1/std::abs(du))),ny=int(std::lround(1/std::abs(dv)));
        if(nx<1||ny<1||nx>8||ny>8||nx*ny<2||
           std::abs(nx*std::abs(du)-1)>tol||std::abs(ny*std::abs(dv)-1)>tol)return;
        std::vector<UV> a;
        for(int y=0;y<ny;++y)for(int x=0;x<nx;++x){
            float u=du>0?float(x)/nx:1-float(x)/nx;
            float v=dv>0?float(y)/ny:1-float(y)/ny;
            UV expected{u,v,u+du,v,u,v+dv,u+du,v+dv};
            auto it=patterns.find(key(expected));
            if(it==patterns.end())return;
            a.push_back(it->second.uv);
        }
        atlasX=nx;atlasY=ny;atlas=std::move(a);
    }
    Finish finish(int x,int y,bool invert=false)const{
        Finish r;r.learned=count>0;
        r.atlas=!atlas.empty();
        r.uv=r.atlas?atlas[std::size_t(y%atlasY)*atlasX+x%atlasX]:dominant;
        if(invert)r.uv=flipVertical(r.uv);
        if(count)for(int k=0;k<3;++k)r.color[k]=(std::max)(128,int(colors[k]/count));
        return r;
    }
};
struct Library {
    std::map<std::pair<std::string,Role>,Profile> profiles;
    int observations=0,atlases=0;
    void add(const std::string& texture,Role role,const UV& uv,std::array<int,3> rgb){
        if(texture.empty()||!validUV(uv))return;
        profiles[{texture,role}].add(uv,rgb);++observations;
    }
    void finalize(){
        atlases=0;
        for(auto& p:profiles){p.second.finalize(p.first.second<=RockSlope);atlases+=!p.second.atlas.empty();}
    }
    const Profile* find(const std::string& t,Role r)const{
        auto it=profiles.find({t,r});return it==profiles.end()?nullptr:&it->second;
    }
    int weight(const std::string& t,Role r)const{
        auto p=find(t,r);return p?p->count:0;
    }
    Finish finish(const std::string& t,Role r,int x,int y)const{
        if(auto p=find(t,r))return p->finish(x,y);
        if(r<=RockSlope){
            Role alt=r==Floor?FloorEdge:r==FloorEdge?Floor:r==RockFoot?RockSlope:RockFoot;
            if(auto p=find(t,alt))return p->finish(x,y);
        }else{
            // The first UV row belongs to the owner face, not always
            // the physical top of the wall. Reverse it if the high
            // side is opposite to the sampled orientation.
            bool low=r==SideLow||r==FrontLow;
            Role same=r==SideHigh?SideLow:r==SideLow?SideHigh:r==FrontHigh?FrontLow:FrontHigh;
            Role other=r==SideHigh?FrontHigh:r==SideLow?FrontLow:r==FrontHigh?SideHigh:SideLow;
            Role opposite=r==SideHigh?FrontLow:r==SideLow?FrontHigh:r==FrontHigh?SideLow:SideHigh;
            if(auto p=find(t,same))return p->finish(x,y,true);
            if(auto p=find(t,other))return p->finish(x,y);
            if(auto p=find(t,opposite))return p->finish(x,y,true);
            Finish f;if(low)f.uv=flipVertical(f.uv);return f;
        }
        return {};
    }
    // A coherent material field with role-specific frequencies, rather
    // than independent checkerboard blocks. Keep explicit first choice
    // dominant in the absence of source observations.
    std::size_t choose(const std::vector<std::string>& names,Role r,int x,int y,unsigned seed)const{
        if(names.size()<2)return 0;
        std::vector<int> weights;long long total=0;
        for(const auto& n:names){int w=weight(n,r);weights.push_back(w);total+=w;}
        if(total==0)return 0;
        float n=smoothNoise(x,y,seed+unsigned(r)*7919u);
        // Approximate uniform rank for interpolated noise, avoiding a
        // strong bias toward materials near the middle of the palette.
        n=(std::max)(0.0f,(std::min)(0.99999f,(n-0.18f)/0.64f));
        double point=n*total;
        for(std::size_t i=0;i<weights.size();++i){point-=weights[i];if(point<0)return i;}
        return 0;
    }
};
inline Role wallRole(bool side,float a,float b,float c,float d){
    bool high=a+b<=c+d;return side?(high?SideHigh:SideLow):(high?FrontHigh:FrontLow);
}
inline bool seam(float a,float b,float c,float d){
    // GND faces connect these two ordered edges. The profiler never
    // creates a wall when both endpoints already meet.
    return (std::max)(std::abs(a-c),std::abs(b-d))>0.01f;
}
inline int nearDistance(const hro_rock::Banks& b,int x,int y){
    return (std::min)({b.at(x,y),b.at(x+1,y),b.at(x,y+1),b.at(x+1,y+1)});
}
inline hro_relief::Heights cliff(const hro_rock::Banks& b,int x,int y,unsigned seed,float relief,float rise,float wallHeight){
    // A continuous rock foot protects every walkable corner. Further
    // back, a single piecewise-constant ledge exposes true side quads.
    // Budget the ledge inside the requested total rise.
    float step=(std::max)(0.0f,(std::min)(rise*0.60f,wallHeight));
    auto z=b.cell(x,y,seed,relief,rise-step);
    int threshold=b.width>=4&&smoothNoise(x,y,seed^0xe2a71c43u,10)>0.58f?2:1;
    if(nearDistance(b,x,y)>=threshold)for(auto& v:z)v-=step;
    return z;
}
}
