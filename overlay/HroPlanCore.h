#pragma once
#include "HroMinimapCore.h"
#include <cstddef>
#include <random>
namespace hro_plan {
enum class Mode { Classic, Light, Technical, Illustrated };
struct Raster {int w=0,h=0;std::vector<hro_minimap::RGB> pixels;};
inline bool valid(const Raster& r){
    return r.w>0&&r.h>0&&r.w<=4096&&r.h<=4096&&r.pixels.size()==std::size_t(r.w)*r.h;
}
inline int classify(hro_minimap::RGB c,Mode mode,int threshold){
    if(mode==Mode::Technical){
        auto p=hro_minimap::palette();
        for(int i=0;i<7;++i)if(c==p[16+i])return i;
        return -1;
    }
    const int r=c[0],g=c[1],b=c[2];
    if(r>200&&b>200&&g<80)return 1; // magenta padding
    if(mode==Mode::Classic&&r>160&&g<90&&b<90)return 0; // red portal
    const int l=(299*r+587*g+114*b)/1000;
    return (mode==Mode::Classic?l<threshold:l>=threshold)?0:1;
}
// Roles are annotations for the editor; only floor/stairs are walkable.
// Water is blocked until a physical water/bridge generator exists.
enum Role { Ground, Cliff, Water, Tree, Building, Stairs };
struct Sample {hro_minimap::RGB color;int role;};
inline std::vector<Sample> snowSamples(){
    return {{{229,233,236},Ground},{{232,242,241},Ground},{{227,231,235},Ground},
        {{125,121,120},Cliff},{{100,82,79},Cliff},{{155,140,135},Cliff},
        {{201,225,233},Water},{{193,218,228},Water},
        {{95,125,97},Tree},{{166,194,189},Tree},
        {{148,153,153},Building},{{201,222,231},Building},{{104,76,53},Building},{{83,130,174},Building},
        {{239,234,220},Stairs},{{209,195,154},Stairs},{{203,205,218},Stairs}};
}
inline int roleOf(hro_minimap::RGB c,const std::vector<Sample>& samples){
    if(c[0]>200&&c[2]>200&&c[1]<80)return Cliff;
    int role=Cliff,best=200000;
    for(const auto& sample:samples){
        int r=int(c[0])-sample.color[0],g=int(c[1])-sample.color[1],b=int(c[2])-sample.color[2];
        const int d=r*r+g*g+b*b;
        if(d<=best){best=d;role=sample.role;} // newest sample wins ties
    }
    return role;
}
inline bool passableRole(int r){return r==Ground||r==Stairs;}
inline bool brightRaster(const Raster& r){
    if(!valid(r))return false;
    std::size_t bright=0,n=0;
    for(int y=0;y<r.h;y+=4)for(int x=0;x<r.w;x+=4){
        auto c=r.pixels[std::size_t(y)*r.w+x];++n;
        if((int(c[0])+c[1]+c[2])/3>=205&&!(c[0]>200&&c[2]>200&&c[1]<80))++bright;
    }
    return bright*100>=n*55;
}
struct Plan {hro_minimap::Grid gat;int unknown=0;std::vector<hro_minimap::Byte> roles;};
inline Plan illustrated(const Raster& r,int w,int h,const std::vector<Sample>& samples){
    if(!valid(r)||w<4||h<4||w>512||h>512)throw std::invalid_argument("invalid plan dimensions");
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    p.roles.assign(p.gat.types.size(),Cliff);
    for(int y=0;y<p.gat.h-1;++y)for(int x=0;x<p.gat.w-1;++x){
        const int px=int((2LL*x+1)*r.w/(2*p.gat.w));
        const int py=int((2LL*(p.gat.h-1-y)+1)*r.h/(2*p.gat.h));
        const auto i=std::size_t(y)*p.gat.w+x;
        const int role=roleOf(r.pixels[std::size_t(py)*r.w+px],samples);
        p.roles[i]=hro_minimap::Byte(role);p.gat.types[i]=passableRole(role)?0:1;
    }
    return p;
}
inline void paint(Plan& p,int x,int y,int radius,int role){
    auto& g=p.gat;if(!hro_minimap::valid(g)||role<0||role>Stairs)return;
    for(int dy=-radius;dy<=radius;++dy)for(int dx=-radius;dx<=radius;++dx){
        int xx=x+dx,yy=y+dy;if(dx*dx+dy*dy>radius*radius||xx<0||yy<0||xx>=g.w-1||yy>=g.h-1)continue;
        auto i=std::size_t(yy)*g.w+xx;
        g.types[i]=passableRole(role)?0:1;if(p.roles.size()==g.types.size())p.roles[i]=hro_minimap::Byte(role);
    }
}
inline int removeSmallRegions(Plan& p,int limit){
    auto& g=p.gat;if(!hro_minimap::valid(g)||limit<1)return 0;
    std::vector<unsigned char> seen(g.types.size(),0);std::vector<int> q;int removed=0;
    for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x){
        int i=y*g.w+x;if(seen[i]||!hro_minimap::playable(g,x,y))continue;
        q.clear();q.push_back(i);seen[i]=1;
        for(std::size_t k=0;k<q.size();++k){
            int a=q[k],xx=a%g.w,yy=a/g.w;
            const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
            for(int j=0;j<4;++j){
                int nx=xx+dx[j],ny=yy+dy[j];if(!hro_minimap::playable(g,nx,ny))continue;
                int b=ny*g.w+nx;if(!seen[b]){seen[b]=1;q.push_back(b);}
            }
        }
        if(int(q.size())<=limit)for(int a:q){
            g.types[a]=1;if(p.roles.size()==g.types.size())p.roles[a]=Cliff;++removed;
        }
    }
    return removed;
}
// Independent dungeon layout: new rooms on a coarse planning grid, a
// randomized spanning tree and optional additional passages. No source
// chunks, models or GAT geometry are copied.
inline Plan dungeon(int w,int h,unsigned seed,int count,int passage){
    if(w<32||h<32||w>512||h>512)throw std::invalid_argument("dungeon dimensions");
    count=(std::max)(2,(std::min)(5,count));passage=(std::max)(1,(std::min)(4,passage));
    const int cols=(std::min)(count,w/12),rows=(std::min)(count,h/12);
    std::mt19937 rng(seed);std::vector<unsigned char> layout(std::size_t(w)*h,0);
    auto carve=[&](int x,int y){if(x>0&&y>0&&x<w-1&&y<h-1)layout[std::size_t(y)*w+x]=1;};
    struct Room{int x,y;};std::vector<Room> rooms;
    for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
        int l=x*w/cols+3,r=(x+1)*w/cols-3,b=y*h/rows+3,t=(y+1)*h/rows-3;
        int rw=(std::max)(3,(r-l)*(55+int(rng()%36))/100);
        int rh=(std::max)(3,(t-b)*(55+int(rng()%36))/100);
        l+=int(rng()%unsigned((std::max)(1,r-l-rw+1)));
        b+=int(rng()%unsigned((std::max)(1,t-b-rh+1)));
        for(int yy=b;yy<b+rh;++yy)for(int xx=l;xx<l+rw;++xx)carve(xx,yy);
        rooms.push_back({l+rw/2,b+rh/2});
    }
    auto join=[&](int a,int b){
        auto p=rooms[a],q=rooms[b];
        auto line=[&](int x,int y,int tx,int ty){
            while(true){
                for(int dy=-(passage-1)/2;dy<=passage/2;++dy)
                    for(int dx=-(passage-1)/2;dx<=passage/2;++dx)carve(x+dx,y+dy);
                if(x==tx&&y==ty)break;
                if(x!=tx)x+=x<tx?1:-1;else y+=y<ty?1:-1;
            }
        };
        if(rng()%2){line(p.x,p.y,q.x,p.y);line(q.x,p.y,q.x,q.y);}
        else{line(p.x,p.y,p.x,q.y);line(p.x,q.y,q.x,q.y);}
    };
    struct Edge{int a,b;};std::vector<Edge> edges;
    for(int y=0;y<rows;++y)for(int x=0;x<cols;++x){
        int a=y*cols+x;if(x+1<cols)edges.push_back({a,a+1});if(y+1<rows)edges.push_back({a,a+cols});
    }
    for(std::size_t i=edges.size();i>1;--i)std::swap(edges[i-1],edges[rng()%i]);
    std::vector<int> parent(rooms.size());for(int i=0;i<int(parent.size());++i)parent[i]=i;
    auto root=[&](int a){while(parent[a]!=a){parent[a]=parent[parent[a]];a=parent[a];}return a;};
    for(auto e:edges){int a=root(e.a),b=root(e.b);if(a!=b){parent[b]=a;join(e.a,e.b);}else if(rng()%100<22)join(e.a,e.b);}
    Plan out{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    for(int y=0;y<out.gat.h-1;++y)for(int x=0;x<out.gat.w-1;++x)
        if(layout[std::size_t(y/2)*w+x/2])out.gat.types[std::size_t(y)*out.gat.w+x]=0;
    return out;
}
inline int layoutDifference(const hro_minimap::Grid& a,const hro_minimap::Grid& b){
    if(!hro_minimap::valid(a)||!hro_minimap::valid(b))return -1;
    int different=0,united=0;
    for(int y=0;y<128;++y)for(int x=0;x<128;++x){
        bool p=hro_minimap::playable(a,(2*x+1)*a.w/256,(2*y+1)*a.h/256);
        bool q=hro_minimap::playable(b,(2*x+1)*b.w/256,(2*y+1)*b.h/256);
        different+=p!=q;united+=p||q;
    }
    return united?different*100/united:0;
}
inline Plan convert(const Raster& r,int w,int h,Mode mode,int threshold){
    if(!valid(r)||w<4||h<4||w>512||h>512)throw std::invalid_argument("invalid plan dimensions");
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    // Native technical export can preserve every original GAT type (except
    // reserved server border); other images are sampled at GAT cell centers.
    for(int y=0;y<p.gat.h;++y)for(int x=0;x<p.gat.w;++x){
        const int px=int((2LL*x+1)*r.w/(2*p.gat.w));
        const int py=int((2LL*(p.gat.h-1-y)+1)*r.h/(2*p.gat.h));
        int t=classify(r.pixels[std::size_t(py)*r.w+px],mode,threshold);
        if(t<0){++p.unknown;t=1;}
        if(x==p.gat.w-1||y==p.gat.h-1)t=1;
        p.gat.types[std::size_t(y)*p.gat.w+x]=hro_minimap::Byte(t);
    }
    return p;
}
// GND cells with any traversable GAT subcell must have a floor. A
// half-cell blocked passage remains blocked at GAT resolution.
inline bool floor(const hro_minimap::Grid& g,int x,int y){
    for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)
        if(hro_minimap::playable(g,x*2+dx,y*2+dy))return true;
    return false;
}
struct Stats {int cells=0,regions=0,largest=0;};
inline Stats scan(const hro_minimap::Grid& g){
    Stats s;std::vector<unsigned char> seen(g.types.size(),0);
    std::vector<int> q;
    for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x){
        int i=y*g.w+x;if(seen[i]||!hro_minimap::playable(g,x,y))continue;
        ++s.regions;q.clear();q.push_back(i);seen[i]=1;
        for(std::size_t k=0;k<q.size();++k){
            int a=q[k],xx=a%g.w,yy=a/g.w;
            const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
            for(int j=0;j<4;++j){
                int nx=xx+dx[j],ny=yy+dy[j];
                if(!hro_minimap::playable(g,nx,ny))continue;
                int b=ny*g.w+nx;if(!seen[b]){seen[b]=1;q.push_back(b);}
            }
        }
        s.cells+=int(q.size());s.largest=(std::max)(s.largest,int(q.size()));
    }
    return s;
}
}
