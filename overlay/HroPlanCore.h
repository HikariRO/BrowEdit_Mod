#pragma once
#include "HroMinimapCore.h"
#include <cstddef>
#include <random>
#include <cmath>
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
// Select exact technical palettes first; a colorful image is artwork, not
// a dark-floor RO minimap. Plain light/dark masks retain their old modes.
inline Mode suggestedMode(const Raster& r){
    if(!valid(r))return Mode::Classic;
    std::size_t n=0,exact=0,colorful=0,white=0,black=0,gray=0;
    for(int y=0;y<r.h;y+=4)for(int x=0;x<r.w;x+=4){
        auto c=r.pixels[std::size_t(y)*r.w+x];++n;
        if(classify(c,Mode::Technical,90)>=0)++exact;
        int lo=(std::min)({int(c[0]),int(c[1]),int(c[2])});
        int hi=(std::max)({int(c[0]),int(c[1]),int(c[2])});
        if(c==hro_minimap::RGB{255,0,255}||(c[0]>160&&c[1]<90&&c[2]<90))continue;
        colorful+=hi-lo>=12;
        white+=lo>=245;black+=hi<=5;gray+=hi-lo<8&&lo>=130&&hi<=175;
    }
    if(exact*100>=n*99&&exact>0){
        if((white+black)*100>=n*99)return white>black?Mode::Light:Mode::Technical;
        return Mode::Technical;
    }
    if(colorful*100>=n*8&&gray*100<n*65)return Mode::Illustrated;
    return brightRaster(r)?Mode::Light:Mode::Classic;
}
inline Plan illustrated(const Raster& r,int w,int h,const std::vector<Sample>& samples){
    if(!valid(r)||w<4||h<4||w>512||h>512)throw std::invalid_argument("invalid plan dimensions");
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    p.roles.assign(p.gat.types.size(),Cliff);
    for(int y=0;y<p.gat.h-1;++y)for(int x=0;x<p.gat.w-1;++x){
        const int px=int((2LL*x+1)*r.w/(2*p.gat.w));
        const int py=int((2LL*(p.gat.h-1-y)+1)*r.h/(2*p.gat.h));
        const auto i=std::size_t(y)*p.gat.w+x;
        // Vote within the source footprint of this cell, not a single pixel.
        // Ties prefer obstacles, and preserve narrow cliff/water strokes.
        int votes[6]{};
        const int sx=(std::max)(1,r.w/(p.gat.w*3)),sy=(std::max)(1,r.h/(p.gat.h*3));
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
            int xx=(std::max)(0,(std::min)(r.w-1,px+dx*sx));
            int yy=(std::max)(0,(std::min)(r.h-1,py+dy*sy));
            ++votes[roleOf(r.pixels[std::size_t(yy)*r.w+xx],samples)];
        }
        int role=Cliff;
        for(int k=0;k<6;++k)if(votes[k]>votes[role]||
            (votes[k]==votes[role]&&!passableRole(k)&&passableRole(role)))role=k;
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
// Independent irregular architecture. Subdivide by varying aspect ratio
// and random cuts; create rooms of variable size and offset within leaves.
// Connect sibling subtrees, then selected extra edges for loops.
inline Plan irregularDungeon(int w,int h,unsigned seed,int depth,int passage,int density,bool organic=false){
    if(w<32||h<32||w>512||h>512)throw std::invalid_argument("dungeon dimensions");
    depth=(std::max)(2,(std::min)(5,depth));passage=(std::max)(1,(std::min)(4,passage));
    density=(std::max)(12,(std::min)(78,density));
    std::mt19937 rng(seed);
    std::vector<unsigned char> mask(std::size_t(w)*h,0);
    auto carve=[&](int x,int y){if(x>0&&y>0&&x<w-1&&y<h-1)mask[std::size_t(y)*w+x]=1;};
    struct Point{int x,y;};
    std::vector<Point> rooms;
    auto join=[&](Point a,Point b){
        int width=passage;
        if(organic)width=(std::min)(7,passage+int(rng()%3));
        auto line=[&](Point p,Point q){
            for(;;){
                for(int dy=-(width-1)/2;dy<=width/2;++dy)
                    for(int dx=-(width-1)/2;dx<=width/2;++dx)carve(p.x+dx,p.y+dy);
                if(p.x==q.x&&p.y==q.y)break;
                if(p.x!=q.x)p.x+=p.x<q.x?1:-1;else p.y+=p.y<q.y?1:-1;
            }
        };
        if(organic){
            // Offset middle segment: routes have multiple bends instead of
            // all being single L-shaped corridors. Every step stays connected.
            bool horizontal=rng()%2;
            if(horizontal){
                int m=(a.x+b.x)/2;
                line(a,{m,a.y});line({m,a.y},{m,b.y});line({m,b.y},b);
            }else{
                int m=(a.y+b.y)/2;
                line(a,{a.x,m});line({a.x,m},{b.x,m});line({b.x,m},b);
            }
        }else{
            Point mid=rng()%2?Point{a.x,b.y}:Point{b.x,a.y};
            line(a,mid);line(mid,b);
        }
    };
    auto split=[&](auto&& self,int x,int y,int rw,int rh,int d)->Point{
        bool vertical=rw*5>rh*7||(rw*7>=rh*5&&rng()%2);
        if(vertical&&rw<22)vertical=false;
        if(!vertical&&rh<22&&rw>=22)vertical=true;
        if(d>0&&(vertical?rw:rh)>=22){
            int extent=vertical?rw:rh;
            int cut=(std::max)(10,(std::min)(extent-10,extent*(35+int(rng()%31))/100));
            Point a=vertical?self(self,x,y,cut,rh,d-1):self(self,x,y,rw,cut,d-1);
            Point b=vertical?self(self,x+cut,y,rw-cut,rh,d-1):self(self,x,y+cut,rw,rh-cut,d-1);
            join(a,b);return rng()%2?a:b;
        }
        int fill=(std::max)(35,(std::min)(96,int(std::sqrt(density/100.0)*100)+int(rng()%21)-10));
        int aw=(std::max)(3,(rw-2)*fill/100),ah=(std::max)(3,(rh-2)*fill/100);
        aw=(std::min)(rw-2,aw);ah=(std::min)(rh-2,ah);
        int l=x+1+int(rng()%unsigned(rw-aw-1)),t=y+1+int(rng()%unsigned(rh-ah-1));
        // A rounded, asymmetric chamber with a continuous central spine.
        // Every row contains the center, so the room cannot fragment.
        int cx=l+aw/2,cy=t+ah/2;
        for(int yy=t;yy<t+ah;++yy){
            int left=l,right=l+aw-1;
            if(organic&&aw>=7&&ah>=7){
                float v=(2.0f*(yy-t)+1)/ah-1;
                float shape=std::sqrt((std::max)(0.0f,1-v*v));
                int inset=int((1-shape)*aw*0.42f);
                left=(std::min)(cx,l+inset+int(rng()%3));
                right=(std::max)(cx,l+aw-1-inset-int(rng()%3));
            }
            for(int xx=left;xx<=right;++xx)carve(xx,yy);
        }
        Point p{cx,cy};rooms.push_back(p);return p;
    };
    split(split,1,1,w-2,h-2,depth);
    for(std::size_t i=0;i<rooms.size();++i)if(rooms.size()>2&&rng()%100<45){
        std::size_t j=i;int best=w+h;
        for(std::size_t k=0;k<rooms.size();++k)if(i!=k){
            int d=std::abs(rooms[i].x-rooms[k].x)+std::abs(rooms[i].y-rooms[k].y);
            if(d<best){best=d;j=k;}
        }
        if(j!=i)join(rooms[i],rooms[j]);
    }
    if(organic&&rooms.size()>3){
        // Join a second nearby chamber as well: nearest-only links often
        // duplicate the tree edge and leave a single linear route.
        for(std::size_t i=0;i<rooms.size();++i)if(rng()%100<55){
            std::vector<std::pair<int,std::size_t>> nearby;
            for(std::size_t k=0;k<rooms.size();++k)if(k!=i)
                nearby.push_back({std::abs(rooms[i].x-rooms[k].x)+std::abs(rooms[i].y-rooms[k].y),k});
            std::sort(nearby.begin(),nearby.end());
            join(rooms[i],rooms[nearby[1].second]);
        }
    }
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    for(int y=0;y<p.gat.h-1;++y)for(int x=0;x<p.gat.w-1;++x)
        if(mask[std::size_t(y/2)*w+x/2])p.gat.types[std::size_t(y)*p.gat.w+x]=0;
    return p;
}
inline int densityPercent(const hro_minimap::Grid& g){
    if(!hro_minimap::valid(g))return 0;
    int n=0;
    for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x)n+=hro_minimap::playable(g,x,y);
    return int(100LL*n/(std::size_t(g.w-1)*(g.h-1)));
}
// A compact, map-independent signature of local navigable space.
struct SpatialSignature {int open=0,narrow=0,terminal=0,edge=0;};
inline SpatialSignature spatialSignature(const hro_minimap::Grid& g){
    SpatialSignature out{};
    if(!hro_minimap::valid(g))return out;
    int n=0;
    const int stride=g.types.size()>262144?2:1;
    for(int y=0;y<g.h-1;y+=stride)for(int x=0;x<g.w-1;x+=stride){
        if(!hro_minimap::playable(g,x,y))continue;
        ++n;int immediate=0,clear=0;
        for(int d=0;d<4;++d){
            int dx=(d==0)-(d==1),dy=(d==2)-(d==3);
            int k=1;for(;k<=4;++k)if(!hro_minimap::playable(g,x+dx*k,y+dy*k))break;
            immediate+=k>1;clear+=k>4;
        }
        out.open+=clear==4;out.narrow+=clear<=2;
        out.terminal+=immediate<=1;out.edge+=immediate<4;
    }
    if(n){out.open=int(1000LL*out.open/n);out.narrow=int(1000LL*out.narrow/n);
        out.terminal=int(1000LL*out.terminal/n);out.edge=int(1000LL*out.edge/n);}
    return out;
}
inline int spatialDifference(const SpatialSignature& a,const SpatialSignature& b){
    return std::abs(a.open-b.open)+std::abs(a.narrow-b.narrow)+
        std::abs(a.terminal-b.terminal)+std::abs(a.edge-b.edge);
}
// Distinguish the distribution of accessible space from visible terrain.
enum class Family { Cavern, Architecture, Outdoor };
inline Family inferFamily(int visiblePercent,bool observedRock,int walkingPercent){
    if(visiblePercent>=80)return Family::Outdoor;
    if(visiblePercent>=0&&!observedRock)return Family::Architecture;
    if(visiblePercent<0&&walkingPercent>=55)return Family::Outdoor;
    return Family::Cavern;
}
inline int coverageTolerance(Family family,bool organic){
    return family==Family::Outdoor?6:(family==Family::Architecture||!organic?15:6);
}
// Upper bound on Jaccard difference for two coverages, on the same raster.
// Rounding margin is for advisory UI only; actual acceptance uses the mask.
inline int maximumDifference(int source,int lowest){
    int overlap=(std::max)(0,source+lowest-100),united=source+lowest-overlap;
    return united?100*(united-overlap)/united:0;
}
// Connected open terrain: carve independent, rounded obstacle islands
// inside jittered partitions separated by continuous navigable strips.
// Rank candidate GND cells globally; stop at the actual coverage target.
inline Plan openTerrain(int w,int h,unsigned seed,int density){
    if(w<32||h<32||w>512||h>512)throw std::invalid_argument("outdoor dimensions");
    std::mt19937 rng(seed);
    Plan p{{w*2,h*2,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    for(int y=2;y<2*h-2;++y)for(int x=2;x<2*w-2;++x)
        p.gat.types[std::size_t(y)*p.gat.w+x]=0;
    int target=(std::max)(30,(std::min)(98,density));
    int remaining=(2*w-4)*(2*h-4);
    int needed=(std::max)(0,(remaining-int(1LL*target*(2*w-1)*(2*h-1)/100)+2)/4);
    struct Candidate {float score;int pos;};
    std::vector<Candidate> cells;
    auto boundaries=[&](int size){
        std::vector<int> b{1};
        while(size-1-b.back()>30)b.push_back(b.back()+12+int(rng()%15));
        b.push_back(size-1);return b;
    };
    auto xs=boundaries(w),ys=boundaries(h);
    for(std::size_t row=1;row<ys.size();++row)for(std::size_t col=1;col<xs.size();++col){
        int l=xs[col-1]+1,r=xs[col]-2,t=ys[row-1]+1,b=ys[row]-2;
        if(l>r||t>b)continue;
        float cx=(l+r)*0.5f,cy=(t+b)*0.5f;
        float rx=(r-l+1)*0.5f,ry=(b-t+1)*0.5f;
        cx+=rx*(int(rng()%21)-10)/50.0f;cy+=ry*(int(rng()%21)-10)/50.0f;
        float bias=float(rng()%101)*0.006f;
        for(int y=t;y<=b;++y)for(int x=l;x<=r;++x){
            float dx=(x-cx)/rx,dy=(y-cy)/ry;
            // Rectangularly rounded islands, without holes or disconnected
            // walkable pockets. Ties are resolved by position.
            float score=(std::max)(dx*dx,dy*dy)+0.30f*(dx*dx+dy*dy)+bias;
            cells.push_back({score,y*w+x});
        }
    }
    needed=(std::min)(needed,int(cells.size()));
    if(needed<int(cells.size()))std::nth_element(cells.begin(),cells.begin()+needed,cells.end(),[](auto a,auto b){
        return a.score==b.score?a.pos<b.pos:a.score<b.score;});
    for(int i=0;i<needed;++i){
        int x=cells[i].pos%w,y=cells[i].pos/w;
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)
            p.gat.types[std::size_t(y*2+dy)*p.gat.w+x*2+dx]=1;
    }
    return p;
}
inline Plan fromReference(const hro_minimap::Grid& ref,int w,int h,unsigned seed,int depth,int passage,int minimum,bool organic=false,
                          Family family=Family::Cavern){
    const int density=hro_minimap::valid(ref)?densityPercent(ref):35;
    const auto sourceSignature=spatialSignature(ref);
    Plan best;int bestScore=-1000000;
    const int tolerance=coverageTolerance(family,organic);
    const unsigned attempts=family==Family::Outdoor?24:16;
    for(unsigned i=0;i<attempts;++i){
        const unsigned candidateSeed=seed+0x9e3779b9u*i;
        // Outside, search terrain with independently distributed islands, not
        // rooms. In architecture use rectilinear rooms and wider links.
        Plan p;
        if(family==Family::Outdoor){
            int offset=int(i%7)-3;
            p=openTerrain(w,h,candidateSeed,density+offset*2);
        }else if(family==Family::Architecture){
            p=irregularDungeon(w,h,candidateSeed,(std::max)(2,depth-int(i%3)),(std::max)(2,passage),
                density-4+int(i%5)*7,false);
        }else{
            p=irregularDungeon(w,h,candidateSeed,depth,passage,
                density-12+int(i%5)*5+(organic?4:0),organic);
            if(i>=8&&density>=55&&sourceSignature.open>=350)
                p=openTerrain(w,h,candidateSeed,density-6+int(i%4)*4);
        }
        int delta=hro_minimap::valid(ref)?layoutDifference(ref,p.gat):100;
        int error=std::abs(densityPercent(p.gat)-density);
        // Both hard constraints win. If none pass, prefer a candidate
        // meeting coverage in outdoor mode, so the UI can report novelty
        // honestly rather than presenting a sparse cave.
        int tier=delta>=minimum&&error<=tolerance?2:
            (family==Family::Outdoor?error<=tolerance:delta>=minimum)?1:0;
        int score=tier*200000-error*1600+(std::min)(delta,minimum)*32-
            (hro_minimap::valid(ref)?spatialDifference(sourceSignature,spatialSignature(p.gat)):0);
        if(family==Family::Cavern&&!organic)
            score=tier*200000-error*80+delta*16-
                (hro_minimap::valid(ref)?spatialDifference(sourceSignature,spatialSignature(p.gat)):0);
        if(score>bestScore){bestScore=score;best=std::move(p);}
    }
    return best;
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
// Explicit repair only: bridge a short gap between distinct regions,
// never across classified water, tree, or building. At most 64 new
// cells per invocation, and report the changes; manual review remains.
inline int bridgeShortGaps(Plan& p,int gap=3){
    auto& g=p.gat;if(!hro_minimap::valid(g)||p.roles.size()!=g.types.size())return 0;
    gap=(std::max)(1,(std::min)(4,gap));
    std::vector<int> labels(g.types.size(),-1),q,parent;
    for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x){
        int i=y*g.w+x;if(labels[i]>=0||!hro_minimap::playable(g,x,y))continue;
        int id=int(parent.size());parent.push_back(id);q.clear();q.push_back(i);labels[i]=id;
        for(std::size_t k=0;k<q.size();++k){
            int a=q[k],xx=a%g.w,yy=a/g.w;
            const int dx[]={-1,1,0,0},dy[]={0,0,-1,1};
            for(int j=0;j<4;++j){
                int nx=xx+dx[j],ny=yy+dy[j];if(!hro_minimap::playable(g,nx,ny))continue;
                int b=ny*g.w+nx;if(labels[b]<0){labels[b]=id;q.push_back(b);}
            }
        }
    }
    auto root=[&](int a){while(parent[a]!=a){parent[a]=parent[parent[a]];a=parent[a];}return a;};
    int changed=0;
    for(int d=1;d<=gap;++d)for(int y=0;y<g.h-1;++y)for(int x=0;x<g.w-1;++x){
        int a=y*g.w+x;if(labels[a]<0)continue;
        for(int axis=0;axis<2;++axis){
            int dx=axis==0,dy=axis==1;
            int xx=x+dx*(d+1),yy=y+dy*(d+1);
            if(!hro_minimap::playable(g,xx,yy))continue;
            int b=yy*g.w+xx;if(labels[b]<0||root(labels[a])==root(labels[b]))continue;
            bool ok=true;
            for(int k=1;k<=d;++k){
                int i=(y+dy*k)*g.w+x+dx*k;
                if(g.types[i]!=1||p.roles[i]!=Cliff){ok=false;break;}
            }
            if(!ok||changed+d>64)continue;
            parent[root(labels[b])]=root(labels[a]);
            for(int k=1;k<=d;++k){
                int i=(y+dy*k)*g.w+x+dx*k;
                g.types[i]=0;p.roles[i]=Stairs;labels[i]=labels[a];++changed;
            }
            if(changed>=64)return changed;
        }
    }
    return changed;
}
}
