#pragma once
#include "HroPlanCore.h"
#include <queue>
namespace hro_semantic {
// Spatial purpose and biome are independent of the GAT interpretation.
enum class Purpose { Auto, Natural, Urban, Interior, Cavern, Mine };
enum class Biome { Temperate, Volcanic, Frozen, Arid };
inline Purpose resolve(Purpose p,hro_plan::Family f,int structures=0){
    if(p!=Purpose::Auto)return p;
    if(f==hro_plan::Family::Outdoor)return structures>=8?Purpose::Urban:Purpose::Natural;
    return f==hro_plan::Family::Architecture?Purpose::Interior:Purpose::Cavern;
}
inline bool named(std::string file,std::initializer_list<const char*> terms){
    for(char& c:file)if(c>='A'&&c<='Z')c=char(c+32);
    for(auto term:terms)if(file.find(term)!=std::string::npos)return true;
    return false;
}
inline bool treeName(const std::string& file){return named(file,{"tree","palm","bush","\xeb\x82\x98\xeb\xac\xb4","\xb3\xaa\xb9\xab","\xc2\xb3\xc2\xaa\xc2\xb9\xc2\xab","\xec\x88\x98\xed\x92\x80","\xbc\xf6\xc7\xae","\xc2\xbc\xc3\xb6\xc3\x87\xc2\xae"});}
inline bool buildingName(const std::string& file){return named(file,{"house","building","shop","castle","\xea\xb1\xb4\xeb\xac\xbc","\xb0\xc7\xb9\xb0","\xc2\xb0\xc3\x87\xc2\xb9\xc2\xb0","\xea\xb0\x80\xec\x98\xa5","\xb0\xa1\xbf\xc1","\xc2\xb0\xc2\xa1\xc2\xbf\xc3\x81","\xec\x83\x81\xec\xa0\x90","\xbb\xf3\xc1\xa1","\xc2\xbb\xc3\xb3\xc3\x81\xc2\xa1"});}
inline bool lavaName(const std::string& file){return named(file,{"lava","magma","\xec\x9a\xa9\xec\x95\x94","\xbf\xeb\xbe\xcf","\xc2\xbf\xc3\xab\xc2\xbe\xc3\x8f","\xeb\xa7\x88\xea\xb7\xb8\xeb\xa7\x88","\xb8\xb6\xb1\xd7\xb8\xb6","\xc2\xb8\xc2\xb6\xc2\xb1\xc3\x97\xc2\xb8\xc2\xb6"});}
inline bool waterName(const std::string& file){return named(file,{"water","lake","river","\xeb\xac\xbc\xea\xb2\xb0","\xb9\xb0\xb0\xe1","\xc2\xb9\xc2\xb0\xc2\xb0\xc3\xa1","\xea\xb0\x95\xeb\xac\xbc","\xb0\xad\xb9\xb0","\xc2\xb0\xc2\xad\xc2\xb9\xc2\xb0","\xed\x98\xb8\xec\x88\x98","\xc8\xa3\xbc\xf6","\xc3\x88\xc2\xa3\xc2\xbc\xc3\xb6","\xeb\xb0\x94\xeb\x8b\xa4","\xb9\xd9\xb4\xd9","\xc2\xb9\xc3\x99\xc2\xb4\xc3\x99"});}
inline unsigned hash(unsigned x,unsigned y,unsigned seed){
    unsigned z=x*0x85ebca6bu^y*0xc2b2ae35u^seed;z^=z>>16;z*=0x7feb352du;z^=z>>15;z*=0x846ca68bu;return z^(z>>16);
}
inline float noise(float x,float y,unsigned seed){
    int ix=int(std::floor(x)),iy=int(std::floor(y));float a=x-ix,b=y-iy;
    a=a*a*(3-2*a);b=b*b*(3-2*b);
    auto v=[&](int i,int j){return float(hash(unsigned(i),unsigned(j),seed)&65535)/65535;};
    return (v(ix,iy)*(1-a)+v(ix+1,iy)*a)*(1-b)+(v(ix,iy+1)*(1-a)+v(ix+1,iy+1)*a)*b;
}
inline float field(int x,int y,int w,int h,unsigned seed){
    float u=float(x)/w,v=float(y)/h;
    return .55f*noise(u*4,v*4,seed)+.30f*noise(u*9,v*9,seed^12345)+.15f*noise(u*21,v*21,seed^81237);
}
inline hro_plan::Plan outdoor(int w,int h,unsigned seed,int density,Purpose purpose,Biome biome,bool water){
    if(w<32||h<32||w>512||h>512)throw std::invalid_argument("semantic dimensions");
    const bool urban=purpose==Purpose::Urban;
    const int n=w*h;
    using Entry=std::pair<float,int>;
    std::priority_queue<Entry> frontier;
    std::vector<unsigned char> walk(n,0),queued(n,0);
    std::vector<float> scores(n),fields(n);
    auto inside=[&](int x,int y){return x>0&&y>0&&x<w-1&&y<h-1;};
    float cx=w*(.4f+float(hash(1,0,seed)%21)/100),cy=h*(.4f+float(hash(0,1,seed)%21)/100);
    float angle=float(hash(2,0,seed)%628)/100;
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x){
        int i=y*w+x;float u=(x-cx)/w,v=(y-cy)/h,rad=std::sqrt(u*u+v*v);
        float a=std::atan2(v,u)-angle;
        float f=fields[i]=field(x,y,w,h,seed);
        if(urban){
            // Central square, radial avenues and a non-concentric ring. No
            // repeated uniform blocks. Grow connected road/market surfaces.
            float spoke=std::abs(std::sin(a*3))*rad;
            float ring=std::abs(rad-(.29f+.04f*std::sin(a*2)));
            scores[i]=-(std::min)({spoke,ring,(std::max)(0.f,rad-.10f)})+.045f*f;
        }else scores[i]=f;
    }
    auto enqueue=[&](int x,int y){if(inside(x,y)){int i=y*w+x;if(!queued[i]){queued[i]=1;frontier.push({scores[i],i});}}};
    // A continuous, irregular access backbone joins multiple clearings;
    // all subsequent growth is four-connected, with no rectangular grid.
    int count=0;
    auto visit=[&](int x,int y){if(!inside(x,y))return;int i=y*w+x;if(walk[i])return;
        walk[i]=queued[i]=1;++count;enqueue(x-1,y);enqueue(x+1,y);enqueue(x,y-1);enqueue(x,y+1);};
    if(urban)visit(int(cx),int(cy));
    else {
        int prev=int(cy);
        for(int x=1;x<w-1;++x){int y=(std::max)(1,(std::min)(h-2,int(cy+h*.18f*std::sin(x*6.28f/w+angle)+h*.07f*std::sin(x*13.f/w))));
            for(int j=(std::min)(prev,y);j<=(std::max)(prev,y);++j)visit(x,j);
            prev=y;
        }
    }
    int target=(std::min)((w-2)*(h-2),(std::max)(count,int(1LL*density*(2*w-1)*(2*h-1)/400)));
    while(count<target&&!frontier.empty()){
        int i=frontier.top().second;frontier.pop();visit(i%w,i/w);
    }
    hro_plan::Plan p{{2*w,2*h,std::vector<hro_minimap::Byte>(std::size_t(n)*4,1)},0,{}};
    p.roles.assign(p.gat.types.size(),hro_plan::Cliff);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        int i=y*w+x,role=hro_plan::Cliff;
        if(walk[i])role=hro_plan::Ground;
        else if(inside(x,y)){
            if(urban)role=hro_plan::Building;
            else if(water&&fields[i]<.43f)role=hro_plan::Water;
            else if(biome==Biome::Temperate&&fields[i]>.47f)role=hro_plan::Tree;
        }
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
            auto j=std::size_t(2*y+dy)*p.gat.w+2*x+dx;
            p.roles[j]=hro_minimap::Byte(role);p.gat.types[j]=walk[i]?0:1;
        }
    }
    return p;
}
// A hall and asymmetric wings. Corridors have an explicit architectural
// purpose rather than joining a random collection of equal cells.
inline hro_plan::Plan interior(int w,int h,unsigned seed,int density,int passage){
    if(w<32||h<32||w>512||h>512)throw std::invalid_argument("interior dimensions");
    std::mt19937 rng(seed);std::vector<unsigned char> walk(std::size_t(w)*h,0);
    int count=0,target=(std::min)((w-2)*(h-2),int(1LL*density*(2*w-1)*(2*h-1)/400));
    auto fill=[&](int x,int y){if(x>0&&y>0&&x<w-1&&y<h-1&&!walk[y*w+x]){walk[y*w+x]=1;++count;}};
    auto rect=[&](int x,int y,int rx,int ry){for(int j=y-ry;j<=y+ry;++j)for(int i=x-rx;i<=x+rx;++i)fill(i,j);};
    int cx=w/2+int(rng()%7)-3,cy=h/2+int(rng()%7)-3;
    int hallX=(std::max)(3,w/9),hallY=(std::max)(3,h/10);
    rect(cx,cy,hallX,hallY);
    std::vector<std::pair<int,int>> hubs{{cx,cy}};
    int corridor=(std::max)(1,(std::min)(4,passage))/2+1;
    auto join=[&](int x,int y,int a,int b){
        if(rng()%2){for(int i=(std::min)(x,a);i<=(std::max)(x,a);++i)rect(i,y,corridor,corridor);
            for(int j=(std::min)(y,b);j<=(std::max)(y,b);++j)rect(a,j,corridor,corridor);}
        else {for(int j=(std::min)(y,b);j<=(std::max)(y,b);++j)rect(x,j,corridor,corridor);
            for(int i=(std::min)(x,a);i<=(std::max)(x,a);++i)rect(i,b,corridor,corridor);}
    };
    for(int k=0;k<64&&count<target;++k){
        int rx=2+int(rng()%(std::max)(3,w/9)),ry=2+int(rng()%(std::max)(3,h/10));
        int x=rx+2+int(rng()%(std::max)(1,w-2*rx-4)),y=ry+2+int(rng()%(std::max)(1,h-2*ry-4));
        int best=0,dist=w+h;
        for(int i=0;i<int(hubs.size());++i){int d=std::abs(hubs[i].first-x)+std::abs(hubs[i].second-y);if(d<dist){dist=d;best=i;}}
        if(dist<(std::min)(w,h)/9)continue;
        join(x,y,hubs[best].first,hubs[best].second);rect(x,y,rx,ry);hubs.emplace_back(x,y);
    }
    hro_plan::Plan p{{2*w,2*h,std::vector<hro_minimap::Byte>(std::size_t(w)*h*4,1)},0,{}};
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x)if(walk[y*w+x])
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)p.gat.types[std::size_t(2*y+dy)*p.gat.w+2*x+dx]=0;
    return p;
}
inline hro_plan::Plan plan(const hro_minimap::Grid& ref,int w,int h,unsigned seed,int depth,int passage,
        int difference,bool organic,hro_plan::Family family,int coverage,Purpose purpose,Biome biome,bool water){
    purpose=resolve(purpose,family);
    if(purpose!=Purpose::Natural&&purpose!=Purpose::Urban&&purpose!=Purpose::Interior){
        auto f=purpose==Purpose::Interior?hro_plan::Family::Architecture:hro_plan::Family::Cavern;
        if(hro_minimap::valid(ref))return hro_plan::fromReference(ref,w,h,seed,depth,passage,difference,organic,f);
        hro_plan::Plan best;int err=101;
        for(unsigned i=0;i<12;++i){
            auto p=hro_plan::irregularDungeon(w,h,seed+i*0x9e3779b9u,depth,passage,coverage+int(i%6)*8-8,f==hro_plan::Family::Cavern&&organic);
            int e=std::abs(hro_plan::densityPercent(p.gat)-coverage);if(e<err){err=e;best=std::move(p);}
        }
        return best;
    }
    const bool guided=hro_minimap::valid(ref);
    int target=guided?hro_plan::densityPercent(ref):coverage;
    hro_plan::Plan best;int bestScore=-1000000;
    auto signature=hro_plan::spatialSignature(ref);
    // Bounded search, fewer attempts on very large maps; no external model.
    unsigned attempts=guided?(w*h>90000?8:16):(purpose==Purpose::Interior?8:1);
    for(unsigned i=0;i<attempts;++i){
        int density=(std::max)(purpose==Purpose::Interior?8:20,(std::min)(96,target+(guided?int(i%5)-2:0)*2));
        auto p=purpose==Purpose::Interior?interior(w,h,seed+i*0x9e3779b9u,density,passage):outdoor(w,h,seed+i*0x9e3779b9u,density,purpose,biome,water);
        int error=std::abs(hro_plan::densityPercent(p.gat)-target);
        int delta=guided?hro_plan::layoutDifference(ref,p.gat):100;
        int tier=error<=(purpose==Purpose::Interior?15:6)?(delta>=difference?2:1):0;
        int score=tier*200000-error*1500+(std::min)(delta,difference)*48-
            (guided?hro_plan::spatialDifference(signature,hro_plan::spatialSignature(p.gat)):0);
        if(score>bestScore){bestScore=score;best=std::move(p);}
    }
    return best;
}
// Annotate new cave basins only when a liquid surface was explicitly chosen.
// Never change GAT and never reinterpret an imported mask.
inline void caveLiquid(hro_plan::Plan& p,unsigned seed){
    auto& g=p.gat;if(!hro_minimap::valid(g))return;
    if(p.roles.size()!=g.types.size()){p.roles.assign(g.types.size(),hro_plan::Cliff);for(std::size_t i=0;i<g.types.size();++i)if(g.types[i]==0)p.roles[i]=hro_plan::Ground;}
    int w=g.w/2,h=g.h/2;std::vector<int> distance(std::size_t(w)*h,999),queue;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(hro_plan::floor(g,x,y)){
        distance[y*w+x]=0;queue.push_back(y*w+x);
    }
    for(std::size_t i=0;i<queue.size();++i){
        int pos=queue[i],x=pos%w,y=pos/w,d=distance[pos];if(d>=12)continue;
        auto visit=[&](int a,int b){if(a>=0&&b>=0&&a<w&&b<h&&distance[b*w+a]>d+1){distance[b*w+a]=d+1;queue.push_back(b*w+a);}};
        visit(x-1,y);visit(x+1,y);visit(x,y-1);visit(x,y+1);
    }
    for(int y=1;y<h-1;++y)for(int x=1;x<w-1;++x){
        if(distance[y*w+x]<2||distance[y*w+x]>12||field(x,y,w,h,seed)>.48f)continue;
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx)p.roles[std::size_t(2*y+dy)*g.w+2*x+dx]=hro_plan::Water;
    }
}
inline bool parcel(const hro_plan::Plan& p,int x0,int y0,int x1,int y1,int role,const std::vector<unsigned char>& used){
    const auto& g=p.gat;
    if(p.roles.size()!=g.types.size()||x0<2||y0<2||x1>=g.w-2||y1>=g.h-2||x1<x0||y1<y0)return false;
    for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
        auto i=std::size_t(y)*g.w+x;
        if(g.types[i]!=1||p.roles[i]!=role||(!used.empty()&&used[i]))return false;
        // The entire GND tile must be role-compatible, not only one GAT cell.
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
            auto j=std::size_t((y/2)*2+dy)*g.w+(x/2)*2+dx;
            if(g.types[j]!=1||p.roles[j]!=role)return false;
        }
    }
    return true;
}
}
