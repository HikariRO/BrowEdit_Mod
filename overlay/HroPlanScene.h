#pragma once
#include "HroPlanAmbientCore.h"
#include "HroPlanRelief.h"
#include <browedit/components/RsmRenderer.h>
#include <browedit/components/BillboardRenderer.h>
#include <map>
namespace hro_scene {
struct ModelSample {
    nlohmann::json components;
    std::string objectName;
    int radius;
    float bottomOffset;
};
struct LightSample {std::array<float,3> color;float range,strength;};
struct Reference {
    std::vector<ModelSample> models;
    std::vector<LightSample> lights;
    std::array<float,3> color{0.85f,0.78f,0.68f};
    float ambient=0.4f;
};
inline bool finite(glm::vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline Reference capture(Map* map){
    Reference r;
    auto g=map->rootNode->getComponent<Gnd>();
    auto rsw=map->rootNode->getComponent<Rsw>();
    if(!g||!rsw)return r;
    if(std::isfinite(rsw->light.lightmapAmbient))
        r.ambient=hro_ambient::clamp(rsw->light.lightmapAmbient,0.2f,0.65f);
    // Learn the hue of baked local illumination if the source lacks
    // editable point lights. Ignore black/near-black additive samples.
    double rgb[3]{};int n=0;
    for(auto m:g->lightmaps)if(m&&m->data){
        int size=g->lightmapWidth*g->lightmapHeight;
        for(int i=0;i<size;i+=4){
            const auto* c=m->data+size+3*i;
            if(int(c[0])+c[1]+c[2]<80)continue;
            for(int k=0;k<3;++k)rgb[k]+=c[k];++n;
        }
    }
    if(n){double maxc=(std::max)({rgb[0],rgb[1],rgb[2]});
        if(maxc>0)for(int k=0;k<3;++k)r.color[k]=float(rgb[k]/maxc);}
    map->rootNode->traverse([&](Node* node){
        auto o=node->getComponent<RswObject>();if(!o||!finite(o->position))return;
        if(auto l=node->getComponent<RswLight>()){
            if(l->enabled&&l->lightType==RswLight::Type::Point&&finite(l->color)&&
               std::isfinite(l->range)&&std::isfinite(l->intensity)&&l->range>0&&l->intensity>0&&r.lights.size()<512)
                r.lights.push_back({{l->color.x,l->color.y,l->color.z},
                    hro_ambient::clamp(l->range,35,100),hro_ambient::clamp(l->intensity,0.5f,1.5f)});
        }
        auto m=node->getComponent<RswModel>();auto renderer=node->getComponent<RsmRenderer>();
        auto rsm=node->getComponent<Rsm>();
        // Do not guess dimensions for unloaded models, animated models,
        // bridges, rails, large structures or hanging/floating props.
        if(!m||!renderer||!renderer->matrixCached||!rsm||!rsm->loaded||
            !rsm->rootMesh||rsm->rootMesh->isAnimated||r.models.size()>=2048||
            !finite(m->aabb.min)||!finite(m->aabb.max)||!finite(o->scale)||!finite(o->rotation))return;
        auto lo=m->aabb.min,hi=m->aabb.max,dim=hi-lo;
        if(dim.x<0.5f||dim.z<0.5f||dim.y<0.5f||dim.x>25||dim.z>25||dim.y>45||
            (std::max)(dim.x,dim.z)>4*(std::min)(dim.x,dim.z))return;
        float ax=5*g->width+o->position.x,az=5*g->height+10-o->position.z;
        int gx=int(std::floor(ax/10)),gy=int(std::floor((10*g->height+10-az)/10));
        if(gx<0||gy<0||gx>=g->width||gy>=g->height)return;
        auto c=g->cubes[gx][gy];if(!c||c->tileUp<0)return;
        float ground=-(c->h1+c->h2+c->h3+c->h4)/4;
        if(std::abs(lo.y-ground)>8)return;
        float reach=(std::max)({std::abs(lo.x-ax),std::abs(hi.x-ax),std::abs(lo.z-az),std::abs(hi.z-az)});
        if(!std::isfinite(reach)||reach>17.5f)return;
        int radius=int(std::ceil((reach+2.5f)/5));
        if(radius>4)return;
        nlohmann::json object=*o,model=*m;
        object["type"]="rswobject";model["type"]="rswmodel";
        model["gatCollision"]=true;
        r.models.push_back({nlohmann::json::array({object,model}),m->objectName,radius,lo.y+o->position.y});
    });
    return r;
}
struct Result {int models=0,lights=0,blocked=0,lightmaps=0;};
inline Result apply(Map* map,const Reference& ref,const hro_minimap::Grid& layout,
        unsigned seed,int density,bool objects,bool lights,int minCoverage,int minDifference,
        const hro_minimap::Grid& original,float brightness=1.0f,
        const std::vector<unsigned char>& rockMask={}){
    Result result;auto g=map->rootNode->getComponent<Gnd>();auto gat=map->rootNode->getComponent<Gat>();
    auto collision=layout;const int w=g->width,h=g->height;
    std::mt19937 rng(seed^0x4af39c21u);
    std::vector<unsigned char> floor(std::size_t(w)*h,0);
    std::vector<int> floorCells,positions;
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(hro_plan::floor(layout,x,y)){
        floor[std::size_t(y)*w+x]=1;floorCells.push_back(y*w+x);
    }
    for(int y=0;y<layout.h-1;++y)for(int x=0;x<layout.w-1;++x)
        if(hro_minimap::playable(layout,x,y))positions.push_back(y*layout.w+x);
    int target=(std::min)(180,int(floorCells.size())*density/1600);
    int budget=int(positions.size()/20); // at most 5% of floor GAT
    if(minCoverage>0){
        int minCells=int((std::size_t(layout.w-1)*(layout.h-1)*minCoverage+99)/100);
        budget=(std::min)(budget,(std::max)(0,int(positions.size())-minCells));
    }
    struct Pending{const ModelSample* sample;int x,y;};
    std::vector<Pending> pending;
    if(objects&&!ref.models.empty()&&!positions.empty()){
        for(int attempt=0;attempt<target*100&&int(pending.size())<target&&budget>0;++attempt){
            auto& m=ref.models[rng()%ref.models.size()];
            int pos=positions[rng()%positions.size()],x=pos%layout.w,y=pos/layout.w;
            // Avoid props that would visibly float or sink on sloped ground.
            if(x-m.radius<0||y-m.radius<0||x+m.radius>=gat->width||y+m.radius>=gat->height)continue;
            float lo=1e9f,hi=-1e9f;
            for(int yy=y-m.radius;yy<=y+m.radius;++yy)for(int xx=x-m.radius;xx<=x+m.radius;++xx){
                auto c=gat->cubes[xx][yy];
                lo=(std::min)({lo,c->h1,c->h2,c->h3,c->h4});
                hi=(std::max)({hi,c->h1,c->h2,c->h3,c->h4});
            }
            if(hi-lo>5)continue;
            int blocked=hro_ambient::reserveSquare(collision,x,y,m.radius,budget);
            if(!blocked)continue;
            pending.push_back({&m,x,y});budget-=blocked;result.blocked+=blocked;
        }
        // Check the final collision mask before adding a single object.
        // On failure keep the original connected floor, not partial props.
        if(hro_plan::scan(collision).regions!=1||
           (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,collision)<minDifference)){
            collision=layout;pending.clear();result.blocked=0;
        }
        for(const auto& p:pending){
            auto data=p.sample->components;
            auto c=g->cubes[p.x/2][p.y/2];
            float height=hro_relief::sample({c->h1,c->h2,c->h3,c->h4},(p.x%2+0.5f)*0.5f,(p.y%2+0.5f)*0.5f);
            data[0]["position"]=glm::vec3(p.x*5+2.5f-5*w,p.sample->bottomOffset+height,p.y*5+2.5f-5*h);
            auto n=new Node("HRO_prop_"+std::to_string(++result.models),map->rootNode);
            n->addComponentsFromJson(data);
            if(auto m=n->getComponent<RswModel>())m->objectName=p.sample->objectName;
        }
        for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
            gat->cubes[x][y]->gatType=collision.types[std::size_t(y)*gat->width+x];
    }
    if(!lights||floorCells.empty()||density==0)return result;
    std::vector<hro_ambient::Lamp> lamps;
    // Distribute local light sources across the actual new floor.
    // Avoid reusing the positions of any source objects or lights.
    int lightTarget=(std::min)(120,(std::max)(1,int(floorCells.size())*density/4500));
    for(std::size_t i=floorCells.size();i>1;--i)std::swap(floorCells[i-1],floorCells[rng()%i]);
    for(auto pos:floorCells){
        if(int(lamps.size())>=lightTarget)break;
        int x=pos%w,y=pos/w;
        if(!hro_minimap::playable(collision,x*2,y*2)&&!hro_minimap::playable(collision,x*2+1,y*2+1))continue;
        bool separated=true;for(auto l:lamps)if((l.x-x)*(l.x-x)+(l.y-y)*(l.y-y)<36){separated=false;break;}
        if(!separated)continue;
        LightSample sample=ref.lights.empty()?LightSample{ref.color,75,1.2f}:ref.lights[rng()%ref.lights.size()];
        lamps.push_back({x,y,sample.range,18,sample.strength,sample.color});
        auto n=new Node("HRO_light_"+std::to_string(++result.lights),map->rootNode);
        auto c=g->cubes[x][y];
        float height=hro_relief::sample({c->h1,c->h2,c->h3,c->h4},0.5f,0.5f);
        auto o=new RswObject();o->position=glm::vec3(x*10+5-5*w,height-18,y*10+5-5*h);n->addComponent(o);
        auto l=new RswLight();l->color=glm::vec3(sample.color[0],sample.color[1],sample.color[2]);
        l->range=sample.range;l->intensity=sample.strength;l->affectShadowMap=true;
        n->addComponent(l);n->addComponent(new BillboardRenderer("data\\light.png","data\\light_selected.png"));
        n->addComponent(new CubeCollider(5));
    }
    auto field=hro_ambient::lightField(floor,w,h,lamps,ref.ambient);
    // Lift dark baked floors without touching the black outside terrain.
    for(std::size_t i=0;i<field.size();++i)if(floor[i]){
        auto& z=field[i];
        z[0]=hro_ambient::clamp(z[0]*brightness,0,1);
        for(int k=1;k<4;++k)z[k]=hro_ambient::clamp(z[k]*brightness+0.035f*brightness*ref.color[k-1],0,1);
    }
    auto isFloor=[&](int x,int y){return x>=0&&y>=0&&x<w&&y<h&&floor[std::size_t(y)*w+x]!=0;};
    auto center=[&](int x,int y){return field[std::size_t(y)*w+x];};
    auto corner=[&](int x,int y,int vx,int vy){
        hro_ambient::Shade sum{};int count=0;
        for(int yy=vy-1;yy<=vy;++yy)for(int xx=vx-1;xx<=vx;++xx){
            if(!isFloor(xx,yy))continue;
            if(xx!=x&&yy!=y&&(!isFloor(x,yy)||!isFloor(xx,y)))continue;
            auto s=center(xx,yy);for(int k=0;k<4;++k)sum[k]+=s[k];++count;
        }
        if(!count)return center(x,y);
        for(auto& c:sum)c/=float(count);return sum;
    };
    std::map<std::string,int> cache;
    int lw=g->lightmapWidth,lh=g->lightmapHeight,n=lw*lh;
    auto assign=[&](int tile,const std::array<hro_ambient::Shade,4>& shade){
        if(tile<0||std::size_t(tile)>=g->tiles.size()||!g->tiles[tile])return;
        std::string bytes(std::size_t(n)*4,'\0');
        for(int y=0;y<lh;++y)for(int x=0;x<lw;++x){
            float u=hro_ambient::clamp(float(x-1)/(std::max)(1,lw-2),0,1);
            float v=hro_ambient::clamp(float(y-1)/(std::max)(1,lh-2),0,1);
            for(int k=0;k<4;++k){
                float a=(1-u)*shade[0][k]+u*shade[1][k],b=(1-u)*shade[2][k]+u*shade[3][k];
                int value=int(hro_ambient::clamp((1-v)*a+v*b,0,1)*255+0.5f);
                // Bounded palette fallback on exceptionally large maps.
                if(cache.size()>=24000){
                    value=int(hro_ambient::clamp((shade[0][k]+shade[1][k]+shade[2][k]+shade[3][k])/4,0,1)*7+0.5f)*255/7;
                }
                bytes[k==0?y*lw+x:n+3*(y*lw+x)+k-1]=char(value);
            }
        }
        auto it=cache.find(bytes);
        if(it!=cache.end()){g->tiles[tile]->lightmapIndex=it->second;return;}
        auto lm=new Gnd::Lightmap(g);std::copy(bytes.begin(),bytes.end(),lm->data);
        int index=int(g->lightmaps.size());g->lightmaps.push_back(lm);
        cache.emplace(std::move(bytes),index);g->tiles[tile]->lightmapIndex=index;
    };
    // Illuminate the rock from nearby path samples, with distance
    // attenuation. Black background never receives additive light.
    auto rockShade=[&](int vx,int vy){
        hro_ambient::Shade sum{};float weight=0;
        for(int dy=-4;dy<=3;++dy)for(int dx=-4;dx<=3;++dx){
            int xx=vx+dx,yy=vy+dy;if(!isFloor(xx,yy))continue;
            float d=std::sqrt((dx+0.5f)*(dx+0.5f)+(dy+0.5f)*(dy+0.5f));
            float a=1.0f/(1+d*d);
            auto z=center(xx,yy);
            sum[0]+=z[0]*a*0.8f;
            for(int k=1;k<4;++k)sum[k]+=z[k]*a/(1+d*0.6f);
            weight+=a;
        }
        if(weight>0){
            for(auto& c:sum)c/=weight;
            sum[0]=hro_ambient::clamp(sum[0],0.20f,0.8f);
        }else sum={0.22f,0,0,0};
        return sum;
    };
    for(int y=0;y<h;++y)for(int x=0;x<w;++x){
        auto c=g->cubes[x][y];
        if(isFloor(x,y))assign(c->tileUp,{corner(x,y,x,y),corner(x,y,x+1,y),corner(x,y,x,y+1),corner(x,y,x+1,y+1)});
        else if(rockMask.size()==floor.size()&&rockMask[std::size_t(y)*w+x])
            assign(c->tileUp,{rockShade(x,y),rockShade(x+1,y),rockShade(x,y+1),rockShade(x+1,y+1)});
        if(c->tileSide>=0&&x+1<w&&(isFloor(x,y)||isFloor(x+1,y))){
            auto s=center(isFloor(x,y)?x:x+1,y);assign(c->tileSide,{s,s,s,s});
        }
        if(c->tileFront>=0&&y+1<h&&(isFloor(x,y)||isFloor(x,y+1))){
            auto s=center(x,isFloor(x,y)?y:y+1);assign(c->tileFront,{s,s,s,s});
        }
    }
    result.lightmaps=int(cache.size());return result;
}
}
