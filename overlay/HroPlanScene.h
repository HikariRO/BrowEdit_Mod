#pragma once
#include "HroPlanAmbientCore.h"
#include "HroPlanRelief.h"
#include "HroPlanStyle.h"
#include "HroPlanAssembly.h"
#include <iostream>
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
struct AssemblyPiece {
    nlohmann::json components;
    std::string objectName;
    float x,y,z;
};
struct LinearSample {
    nlohmann::json components;
    std::string name,objectName;
    float length,width,offsetX,offsetZ,bottomOffset;
    bool alongX;
    hro_style::RepeatPoint source;
    float pitch=0;
    int evidence=0;
};
struct LightSample {std::array<float,3> color;float range,strength;};
struct Reference {
    std::vector<ModelSample> models;
    std::vector<AssemblyPiece> pieces;
    std::vector<hro_assembly::Group> groups;
    std::vector<LinearSample> linear;
    int suggestedLinear=-1,railObjects=0;
    std::vector<LightSample> lights;
    std::array<float,3> color{0.85f,0.78f,0.68f};
    float ambient=0.4f;
};
inline bool finite(glm::vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline Reference capture(Map* map){
    Reference r;
    auto g=map->rootNode->getComponent<Gnd>();
    auto rsw=map->rootNode->getComponent<Rsw>();
    auto gat=map->rootNode->getComponent<Gat>();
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
    std::vector<hro_assembly::Piece> bounds;
    std::vector<hro_style::RepeatPoint> repeatPoints;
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
        bool namedRail=m&&hro_style::trackName(m->fileName);
        hro_style::RepeatPoint origin{};
        if(m&&namedRail&&finite(o->scale)&&finite(o->rotation)){
            ++r.railObjects;
            origin={m->fileName,o->position.x,o->position.z,o->position.y,o->rotation.y,
                o->scale.x,o->scale.y,o->scale.z};
            if(std::abs(o->rotation.x)<0.1f&&std::abs(o->rotation.z)<0.1f&&repeatPoints.size()<4096)
                repeatPoints.push_back(origin);
        }
        // Do not guess dimensions for unloaded models, animated models,
        // bridges, rails, large structures or hanging/floating props.
        if(!m||!renderer||!renderer->matrixCached||!rsm||!rsm->loaded||
            !rsm->rootMesh||rsm->rootMesh->isAnimated||r.models.size()>=2048||
            !finite(m->aabb.min)||!finite(m->aabb.max)||!finite(o->scale)||!finite(o->rotation))return;
        auto lo=m->aabb.min,hi=m->aabb.max,dim=hi-lo;
        float ax=5*g->width+o->position.x,az=5*g->height+10-o->position.z;
        // A separate library for low, elongated static pieces. Use measured
        // world bounds and require the complete source footprint to be floor.
        // Never infer that a tall bridge or a blocking beam is a rail.
        float length=(std::max)(dim.x,dim.z),width=(std::min)(dim.x,dim.z);
        bool namedStraight=namedRail&&hro_style::straightTrackName(m->fileName);
        if(gat&&r.linear.size()<192&&width>=1&&width<=(namedStraight?35:20)&&length>=(namedStraight?8:12)&&length<=100&&
            length>=width*(namedStraight?1.15f:1.6f)&&dim.y>=0.1f&&dim.y<=(namedStraight?8:4)&&
            std::abs(o->rotation.x)<0.1f&&std::abs(o->rotation.z)<0.1f&&
            std::abs(o->rotation.y-90*std::round(o->rotation.y/90))<0.1f){
            float cx=(lo.x+hi.x)*0.5f,cz=(lo.z+hi.z)*0.5f;
            float cy=10*g->height+10-cz;
            auto bounds=hro_style::footprint(cx,cy,dim.x/2,dim.z/2);
            bool valid=bounds.x0>=0&&bounds.y0>=0&&bounds.x1<gat->width-1&&bounds.y1<gat->height-1;
            int cells=0,grounded=0;
            for(int y=bounds.y0;valid&&y<=bounds.y1;++y)for(int x=bounds.x0;x<=bounds.x1;++x){
                ++cells;auto c=gat->cubes[x][y];
                if(!c){valid=false;break;}
                float height=-(c->h1+c->h2+c->h3+c->h4)/4;
                if(c->gatType==0&&std::isfinite(height)&&std::abs(height-lo.y)<=(namedStraight?8:4))++grounded;
            }
            // Source rails often straddle blocked edge cells. Require
            // actual grounded walkable evidence; destination must still
            // have a completely clear footprint.
            valid=valid&&cells>0&&grounded*100>=cells*(namedStraight?65:100);
            bool duplicate=false;for(auto& sample:r.linear)
                if(sample.name==m->fileName&&sample.alongX==(dim.x>=dim.z)&&
                    std::abs(sample.length-length)<0.5f&&std::abs(sample.width-width)<0.5f){duplicate=true;break;}
            if(valid&&!duplicate){
                nlohmann::json object=*o,model=*m;
                object["type"]="rswobject";model["type"]="rswmodel";
                model["gatCollision"]=false;
                model["gatType"]=-1;
                r.linear.push_back({nlohmann::json::array({object,model}),m->fileName,m->objectName,
                    length,width,cx-ax,cz-az,lo.y+o->position.y,dim.x>=dim.z,origin,0,0});
            }
        }
        // Low elongated pieces belong to the separate linear library.
        // Do not turn them into randomly oriented blocking props.
        if(namedRail||(dim.y<=4&&length>=12&&length>=width*1.6f))return;
        if(dim.x<0.5f||dim.z<0.5f||dim.y<0.5f)return;
        int gx=int(std::floor(ax/10)),gy=int(std::floor((10*g->height+10-az)/10));
        if(gx<0||gy<0||gx>=g->width||gy>=g->height)return;
        auto c=g->cubes[gx][gy];if(!c||c->tileUp<0)return;
        float ground=-(c->h1+c->h2+c->h3+c->h4)/4;
        if(std::abs(lo.y-ground)>8)return;
        // A group may include medium equipment and support structures.
        // Capture geometry bounds, not a terrain fragment. Require
        // approximately level, textured ground beneath the whole piece.
        float maxSpan=hro_style::supportName(m->fileName)?85.0f:55.0f;
        if(dim.x<=maxSpan&&dim.z<=maxSpan&&dim.y<=100&&bounds.size()<2048&&
            !hro_style::trackName(m->fileName)){
            float y0=10*g->height+10-hi.z,y1=10*g->height+10-lo.z;
            int x0=int(std::floor(lo.x/10)),x1=int(std::ceil(hi.x/10))-1;
            int yy0=int(std::floor(y0/10)),yy1=int(std::ceil(y1/10))-1;
            bool supported=x0>=0&&yy0>=0&&x1<g->width&&yy1<g->height;
            for(int y=yy0;supported&&y<=yy1;++y)for(int x=x0;x<=x1;++x){
                auto c=g->cubes[x][y];
                if(!c||c->tileUp<0){supported=false;break;}
                for(float h:c->heights)if(!std::isfinite(h)||std::abs(h+ground)>5){supported=false;break;}
                if(!supported)break;
            }
            if(supported){
                nlohmann::json object=*o,model=*m;
                object["type"]="rswobject";model["type"]="rswmodel";
                model["gatCollision"]=true;model["gatType"]=-1;
                bounds.push_back({lo.x,y0,hi.x,y1,-ground,m->fileName});
                r.pieces.push_back({nlohmann::json::array({object,model}),m->objectName,
                    ax,5*g->height+o->position.z,o->position.y});
            }
        }
        if(dim.x>25||dim.z>25||dim.y>45||length>4*width)return;
        float reach=(std::max)({std::abs(lo.x-ax),std::abs(hi.x-ax),std::abs(lo.z-az),std::abs(hi.z-az)});
        if(!std::isfinite(reach)||reach>17.5f)return;
        int radius=int(std::ceil((reach+2.5f)/5));
        if(radius>4)return;
        nlohmann::json object=*o,model=*m;
        object["type"]="rswobject";model["type"]="rswmodel";
        model["gatCollision"]=true;
        r.models.push_back({nlohmann::json::array({object,model}),m->objectName,radius,lo.y+o->position.y});
    });
    r.groups=hro_assembly::learn(bounds);
    int best=-1;
    for(int i=0;i<int(r.linear.size());++i){
        auto& m=r.linear[i];m.pitch=m.length;
        if(!hro_style::straightTrackName(m.name))continue;
        auto measured=hro_style::repeatPitch(repeatPoints,m.source,m.alongX,m.length);
        if(measured.evidence){m.pitch=measured.step;m.evidence=measured.evidence;}
        // Require repeat evidence for automatic selection, not just a
        // suggestive name; manual selection remains possible.
        if(m.evidence>best&&m.evidence>=4){best=m.evidence;r.suggestedLinear=i;}
    }
    return r;
}
struct Result {int models=0,lights=0,blocked=0,lightmaps=0,groups=0,linear=0,railPieces=0;};
inline Result apply(Map* map,const Reference& ref,const hro_minimap::Grid& layout,
        unsigned seed,int density,bool objects,bool lights,int minCoverage,int minDifference,
        const hro_minimap::Grid& original,float brightness=1.0f,
        const std::vector<unsigned char>& rockMask={},int linearSample=-1,bool assemblies=true){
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
    // Generate straight repeated strips before props. Reserve their
    // footprints from decoration but do not alter GAT: these are low
    // models which the source GAT explicitly allowed walking across.
    std::vector<unsigned char> used(layout.types.size(),0);
    if(linearSample>=0&&linearSample<int(ref.linear.size())&&density>0){
        const auto& selected=ref.linear[linearSample];
        std::vector<const LinearSample*> variants{&selected};
        // Use genuine source instances in both orientations; no guessed
        // rotations, scaling or arbitrary corner pieces.
        const LinearSample* perpendicular=nullptr;
        for(auto& m:ref.linear)if(m.name==selected.name&&m.alongX!=selected.alongX&&m.evidence>=4&&
            (!perpendicular||m.evidence>perpendicular->evidence))perpendicular=&m;
        if(perpendicular)variants.push_back(perpendicular);
        std::vector<int> candidates=floorCells;
        for(std::size_t i=candidates.size();i>1;--i)std::swap(candidates[i-1],candidates[rng()%i]);
        int desired=(std::min)(28,(std::max)(2,int(floorCells.size())*density/22000));
        for(auto pos:candidates){
            if(result.linear>=desired)break;
            float x=(pos%w)*10+5.0f,y=(pos/w)*10+5.0f;
            bool placed=false;
            for(std::size_t variant=0;variant<variants.size()&&!placed;++variant){
                const auto& m=*variants[(variant+std::size_t(result.linear))%variants.size()];
                for(int count=6;count>=2;--count){
                    float span=m.length+(count-1)*m.pitch;
                    float hx=m.alongX?span/2:m.width/2,hy=m.alongX?m.width/2:span/2;
                    auto rect=hro_style::footprint(x,y,hx,hy,2.5f);
                    if(!hro_style::clear(layout,rect,used))continue;
                    float low=1e9f,high=-1e9f;
                    for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx){
                        auto c=gat->cubes[xx][yy];
                        low=(std::min)({low,c->h1,c->h2,c->h3,c->h4});
                        high=(std::max)({high,c->h1,c->h2,c->h3,c->h4});
                    }
                    // One level for all models: prevents steps between
                    // adjacent pieces. Only accept nearly level ground.
                    if(high-low>4)continue;
                    hro_style::mark(layout,rect,used);
                    for(int k=0;k<count;++k){
                        float shift=(k-(count-1)*0.5f)*m.pitch;
                        float px=x+(m.alongX?shift:0),py=y+(m.alongX?0:shift);
                        auto data=m.components;
                        data[0]["position"]=glm::vec3(px-5*w-m.offsetX,(low+high)*0.5f+m.bottomOffset,py-5*h+m.offsetZ);
                        auto n=new Node("HRO_linear_"+std::to_string(++result.models),map->rootNode);
                        n->addComponentsFromJson(data);
                        if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
                        ++result.railPieces;
                    }
                    ++result.linear;placed=true;break;
                }
            }
        }
    }
    int target=(std::min)(180,int(floorCells.size())*density/1600);
    int budget=int(positions.size()*8/100); // combined props and assemblies: at most 8% of floor GAT
    if(minCoverage>0){
        int minCells=int((std::size_t(layout.w-1)*(layout.h-1)*minCoverage+99)/100);
        budget=(std::min)(budget,(std::max)(0,int(positions.size())-minCells));
    }
    // Relocate coherent local assemblies as a unit. The original model
    // positions relative to one another are preserved, not the map layout.
    struct PlacedGroup {const hro_assembly::Group* group;float x,y,height;};
    std::vector<PlacedGroup> placed;
    if(assemblies&&density>0&&!ref.groups.empty()){
        int wanted=(std::min)(16,(std::max)(1,int(floorCells.size())*density/40000));
        std::vector<int> candidates=floorCells;
        for(std::size_t i=candidates.size();i>1;--i)std::swap(candidates[i-1],candidates[rng()%i]);
        std::vector<int> order(ref.groups.size());
        for(int i=0;i<int(order.size());++i)order[i]=i;
        for(std::size_t i=order.size();i>1;--i)std::swap(order[i-1],order[rng()%i]);
        // Try structurally distinctive and larger assemblies first.
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){
            return ref.groups[a].priority>ref.groups[b].priority;
        });
        int startBudget=budget;
        for(int gi:order){
            if(int(placed.size())>=wanted||budget<9)break;
            auto& group=ref.groups[gi];
            float hx=(group.x1-group.x0)*0.5f,hy=(group.y1-group.y0)*0.5f;
            int checked=0;
            for(auto pos:candidates){
                if(++checked>1800)break;
                float px=(pos%w)*10+5.0f,py=(pos/w)*10+5.0f;
                auto rect=hro_style::footprint(px,py,hx,hy,2.5f);
                if(!hro_style::clear(collision,rect,used))continue;
                float low=1e9f,high=-1e9f;
                for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx){
                    auto c=gat->cubes[xx][yy];
                    low=(std::min)({low,c->h1,c->h2,c->h3,c->h4});
                    high=(std::max)({high,c->h1,c->h2,c->h3,c->h4});
                }
                if(high-low>5)continue;
                int cost=hro_assembly::reserve(collision,rect,budget,used);
                if(!cost)continue;
                budget-=cost;
                placed.push_back({&group,px,py,(low+high)*0.5f});
                break;
            }
        }
        if(hro_plan::scan(collision).regions!=1||
           (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,collision)<minDifference)){
            collision=layout;placed.clear();budget=startBudget;
        }
        result.blocked=startBudget-budget;
        for(auto p:placed){
            float cx=(p.group->x0+p.group->x1)*0.5f,cy=(p.group->y0+p.group->y1)*0.5f;
            ++result.groups;
            for(int index:p.group->members){
                const auto& m=ref.pieces[index];
                auto data=m.components;
                data[0]["position"]=glm::vec3(p.x+m.x-cx-5*w,
                    p.height+m.z-p.group->base,p.y+m.y-cy-5*h);
                auto n=new Node("HRO_group_"+std::to_string(result.groups)+"_"+std::to_string(++result.models),map->rootNode);
                n->addComponentsFromJson(data);
                if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
            }
        }
    }
    auto groupCollision=collision;
    int groupBlocked=result.blocked;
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
            if(!hro_style::fits(layout,x,y,m.radius+1,used))continue;
            int blocked=hro_ambient::reserveSquare(collision,x,y,m.radius,budget);
            if(!blocked)continue;
            pending.push_back({&m,x,y});budget-=blocked;result.blocked+=blocked;
        }
        // Check the final collision mask before adding a single object.
        // On failure keep the original connected floor, not partial props.
        if(hro_plan::scan(collision).regions!=1||
           (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,collision)<minDifference)){
            collision=groupCollision;pending.clear();result.blocked=groupBlocked;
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
    }
    for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
        gat->cubes[x][y]->gatType=collision.types[std::size_t(y)*gat->width+x];
    std::cout<<"HRO generation: learned groups="<<ref.groups.size()<<" placed groups="<<result.groups
        <<" straight strips="<<result.linear<<" linear pieces="<<result.railPieces<<" models="<<result.models<<" blocked GAT="<<result.blocked<<std::endl;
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
        // Do not place point-light origins in the center of track strips.
        if(used[std::size_t(y*2)*layout.w+x*2])continue;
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
