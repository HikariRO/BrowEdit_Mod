#pragma once
#include "HroPlanAmbientCore.h"
#include "HroPlanRelief.h"
#include "HroPlanStyle.h"
#include "HroPlanAssembly.h"
#include "HroPlanContext.h"
#include "HroPlanUnified.h"
#include <iostream>
#include <browedit/components/RsmRenderer.h>
#include <browedit/components/BillboardRenderer.h>
#include <map>
namespace hro_scene {
struct ModelSample {
    nlohmann::json components;
    std::string objectName;
    float halfX,halfY,offsetX,offsetY,bottomOffset;
    bool walkable;
    int role;
    float sourceX,sourceY,sourceZ;
    hro_context::Profile context{};
    bool groupAssociated=false;
};
struct AssemblyPiece {
    nlohmann::json components;
    std::string objectName;
    float x,y,z;
    int role=0;
};
struct LinearSample {
    nlohmann::json components;
    std::string name,objectName;
    float length,width,offsetX,offsetZ,bottomOffset;
    bool alongX;
    hro_style::RepeatPoint source;
    float pitch=0;
    int evidence=0;
    hro_style::RailEnds ends;
    float observedPitch=0;
    bool verified=false,fromNeighbours=false,compacted=false;
};
struct RailAttachment {int model;float dx,dy,dz;int parent;};
struct LightSample {std::array<float,3> color;float range,strength;hro_context::Profile context{};};
struct SoundSample {std::string file;float volume,range,cycle;long width,height;};
struct SourceLamp {LightSample sample;float x,y,z;};
struct SceneLamp {LightSample sample;float dx,dy,height;};
struct Reference {
    std::vector<ModelSample> models;
    std::vector<ModelSample> parcelModels; // roles: Building or Tree; separate from railroad roles
    std::vector<AssemblyPiece> pieces;
    std::vector<hro_assembly::Group> groups;
    std::vector<hro_context::Profile> groupContext;
    std::vector<hro_assembly::Piece> groupBounds;
    std::vector<LinearSample> linear;
    std::vector<AssemblyPiece> junctionPieces;
    std::vector<hro_style::Junction> junctions;
    std::vector<std::vector<RailAttachment>> attachments;
    int suggestedLinear=-1,railObjects=0;
    std::vector<LightSample> lights;
    std::vector<SoundSample> sounds;
    std::vector<std::vector<SceneLamp>> groupLights;
    int learnedGroupLights=0,neighbourVariants=0,fallbackVariants=0,compactVariants=0;
    int urbanEvidence=0,treeEvidence=0;
    int sourceFloor=0,sourceModels=0,sourceCarts=0,sourceSupports=0,eligibleCarts=0,eligibleSupports=0,nearAttachments=0;
    int measuredRails=0,verifiedVariants=0,adjustedPitch=0,attachmentHeightReject=0,attachmentBlocked=0;
    std::vector<ModelSample> attachmentModels;
    std::array<float,3> color{0.85f,0.78f,0.68f};
    float ambient=0.4f;
};
inline bool finite(glm::vec3 v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
// Match the original renderer: matrixCache * per-mesh render matrix.
// Read face vertices (not the transformed corners of the broad AABB).
inline std::vector<hro_style::MeshPoint> renderedPoints(Rsm* rsm,RsmRenderer* renderer){
    std::vector<hro_style::MeshPoint> points;
    bool valid=true;
    rsm->rootMesh->foreach([&](Rsm::Mesh* mesh){
        if(!valid)return;
        if(mesh->isAnimated||mesh->index<0||std::size_t(mesh->index)>=renderer->renderInfo.size()){
            valid=false;return;
        }
        const auto matrix=renderer->matrixCache*renderer->renderInfo[mesh->index].matrix;
        for(const auto& face:mesh->faces)for(int k=0;k<3;++k){
            auto index=face.vertexIds[k];
            if(index>=mesh->vertices.size()||points.size()>=30000){valid=false;return;}
            auto p=glm::vec3(matrix*glm::vec4(mesh->vertices[index],1.0f));
            if(!finite(p)){valid=false;return;}
            points.push_back({p.x,p.y,p.z});
        }
    });
    if(!valid)points.clear();
    return points;
}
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
    hro_minimap::Grid sourceContext;
    if(gat&&gat->width>=2&&gat->height>=2&&gat->width<=4096&&gat->height<=4096){
        sourceContext={gat->width,gat->height,std::vector<hro_minimap::Byte>(std::size_t(gat->width)*gat->height,1)};
        for(int y=0;y<gat->height-1;++y)for(int x=0;x<gat->width-1;++x){
            auto c=gat->cubes[x][y];
            if(c&&c->gatType>=0&&c->gatType<=6){
                sourceContext.types[std::size_t(y)*gat->width+x]=hro_minimap::Byte(c->gatType);
                if(c->gatType==0)++r.sourceFloor;
            }
        }
    }
    const hro_context::Field sourceField(sourceContext);
    std::vector<hro_assembly::Piece> bounds;
    std::vector<hro_style::JunctionPiece> junctionBounds;
    std::vector<hro_style::RepeatPoint> repeatPoints;
    std::vector<hro_style::RailObservation> observations;
    std::vector<SourceLamp> sourceLamps;
    map->rootNode->traverse([&](Node* node){
        auto o=node->getComponent<RswObject>();if(!o||!finite(o->position))return;
        if(auto l=node->getComponent<RswLight>()){
            if(l->enabled&&l->lightType==RswLight::Type::Point&&finite(l->color)&&
               std::isfinite(l->range)&&std::isfinite(l->intensity)&&l->range>0&&l->intensity>0&&r.lights.size()<512)
                {
                    LightSample sample{{l->color.x,l->color.y,l->color.z},
                        hro_ambient::clamp(l->range,35,100),hro_ambient::clamp(l->intensity,0.5f,1.5f)};
                    int lx=int(std::floor((5*g->width+o->position.x)/5));
                    int ly=int(std::floor((5*g->height+o->position.z)/5));
                    sample.context=sourceField.sample({(lx/2)*2,(ly/2)*2,(lx/2)*2+1,(ly/2)*2+1});
                    r.lights.push_back(sample);
                    sourceLamps.push_back({sample,5*g->width+o->position.x,5*g->height+o->position.z,o->position.y});
                }
        }
        if(auto a=node->getComponent<RswSound>()){
            if(!a->fileName.empty()&&a->fileName.size()<80&&std::isfinite(a->range)&&
                std::isfinite(a->vol)&&std::isfinite(a->cycle)&&a->range>0&&a->vol>0&&a->cycle>0&&
                a->width>0&&a->height>0&&r.sounds.size()<256)
                r.sounds.push_back({a->fileName,a->vol,a->range,a->cycle,a->width,a->height});
        }
        auto m=node->getComponent<RswModel>();auto renderer=node->getComponent<RsmRenderer>();
        auto rsm=node->getComponent<Rsm>();
        if(m){++r.sourceModels;int role=hro_style::railRole(m->fileName);
            if(role==1)++r.sourceCarts;else if(role==2)++r.sourceSupports;}
        bool namedRail=m&&hro_style::trackName(m->fileName);
        bool namedJunction=m&&hro_style::junctionName(m->fileName);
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
        auto lo=m->aabb.min,hi=m->aabb.max;
        int role=hro_style::railRole(m->fileName);
        std::vector<hro_style::MeshPoint> points;
        if(namedRail||role){
            points=renderedPoints(rsm,renderer);
            if(!points.empty()){
                lo=glm::vec3(1e9f);hi=glm::vec3(-1e9f);
                for(auto p:points){
                    glm::vec3 v(p.x,p.y,p.z);lo=glm::min(lo,v);hi=glm::max(hi,v);
                }
            }
        }
        auto dim=hi-lo;
        if(namedRail&&!points.empty()&&observations.size()<4096){
            observations.push_back({origin,(lo.x+hi.x)*0.5f,
                10*g->height+10-(lo.z+hi.z)*0.5f,lo.y});
            ++r.measuredRails;
        }
        // Restore the proven v3.702 planning envelope for named rails.
        // Rendered vertices remain available for the quality test and
        // real neighbour/accessory measurements. Do not lose candidates
        // because a different bounding convention changed eligibility.
        if(namedRail){lo=m->aabb.min;hi=m->aabb.max;dim=hi-lo;}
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
                    hro_style::sameVariant(sample.source,origin)&&
                    std::abs(sample.length-length)<0.5f&&std::abs(sample.width-width)<0.5f){duplicate=true;break;}
            if(valid&&!duplicate){
                nlohmann::json object=*o,model=*m;
                object["type"]="rswobject";model["type"]="rswmodel";
                model["gatCollision"]=false;
                model["gatType"]=-1;
                r.linear.push_back({nlohmann::json::array({object,model}),m->fileName,m->objectName,
                    length,width,cx-ax,cz-az,lo.y+o->position.y,dim.x>=dim.z,origin,0,0,
                    hro_style::railEnds(points,dim.x>=dim.z),0});
            }
        }
        // Low elongated pieces belong to the separate linear library.
        // Do not turn them into randomly oriented blocking props.
        // Capture source junctions and adjacent grounded straight
        // instances as a local composition, with their original pivots.
        if(gat&&(namedJunction||namedStraight)&&junctionBounds.size()<2048&&
            dim.x>=1&&dim.z>=1&&dim.x<=65&&dim.z<=65&&dim.y>0&&dim.y<=8&&
            std::abs(o->rotation.x)<0.1f&&std::abs(o->rotation.z)<0.1f){
            auto low=m->aabb.min,high=m->aabb.max;
            float y0=10*g->height+10-high.z,y1=10*g->height+10-low.z;
            auto rect=hro_style::footprint((low.x+high.x)*0.5f,(y0+y1)*0.5f,
                (high.x-low.x)*0.5f,(y1-y0)*0.5f);
            bool inside=rect.x0>=0&&rect.y0>=0&&rect.x1<gat->width-1&&rect.y1<gat->height-1&&
                rect.x0<=rect.x1&&rect.y0<=rect.y1;
            int total=0,supported=0;float groundSum=0;
            for(int y=rect.y0;inside&&y<=rect.y1;++y)for(int x=rect.x0;x<=rect.x1;++x){
                ++total;auto c=gat->cubes[x][y];if(!c||c->gatType!=0)continue;
                float height=-(c->h1+c->h2+c->h3+c->h4)*0.25f;
                if(std::isfinite(height)&&std::abs(height-low.y)<=6){++supported;groundSum+=height;}
            }
            if(inside&&supported>0&&supported*100>=total*75){
                nlohmann::json object=*o,model=*m;
                object["type"]="rswobject";model["type"]="rswmodel";
                model["gatCollision"]=false;model["gatType"]=-1;
                junctionBounds.push_back({low.x,y0,high.x,y1,-groundSum/supported,
                    namedJunction,dim.x>=dim.z});
                r.junctionPieces.push_back({nlohmann::json::array({object,model}),m->objectName,
                    ax,5*g->height+o->position.z,o->position.y,0});
            }
        }
        if(namedRail||namedJunction||(dim.y<=4&&length>=12&&length>=width*1.6f))return;
        if(dim.x<0.5f||dim.z<0.5f||dim.y<0.5f)return;
        int gx=int(std::floor(ax/10)),gy=int(std::floor((10*g->height+10-az)/10));
        if(gx<0||gy<0||gx>=g->width||gy>=g->height)return;
        auto c=g->cubes[gx][gy];if(!c||c->tileUp<0)return;
        float ground=-(c->h1+c->h2+c->h3+c->h4)/4;
        // Railway equipment may be elevated by its parent mesh. Keep
        // this library separate so it cannot become a floating random prop.
        if(role&&!points.empty()&&dim.x<=60&&dim.z<=60&&dim.y<=100&&
           std::abs(lo.y-ground)<=20&&r.attachmentModels.size()<1024){
            float cx=(lo.x+hi.x)*0.5f,cy=10*g->height+10-(lo.z+hi.z)*0.5f;
            float ox=cx-ax,oy=cy-(5*g->height+o->position.z);
            auto rect=hro_style::footprint(cx,cy,dim.x/2,dim.z/2);
            bool inside=gat&&rect.x0>=0&&rect.y0>=0&&rect.x1<gat->width-1&&rect.y1<gat->height-1;
            bool walkable=inside;
            for(int y=rect.y0;walkable&&y<=rect.y1;++y)for(int x=rect.x0;x<=rect.x1;++x){
                auto c=gat->cubes[x][y];if(!c||c->gatType!=0){walkable=false;break;}
            }
            if(inside){
                nlohmann::json object=*o,model=*m;
                object["type"]="rswobject";model["type"]="rswmodel";
                model["gatCollision"]=!walkable;model["gatType"]=-1;
                r.attachmentModels.push_back({nlohmann::json::array({object,model}),m->objectName,
                    dim.x/2,dim.z/2,ox,oy,lo.y+o->position.y,walkable,role,
                    o->position.x,o->position.z,o->position.y});
            }
        }
        if(std::abs(lo.y-ground)>8)return;
        // Observe static structures on already-blocked, approximately level ground.
        // Never infer physical geometry from a filename; names only distinguish vegetation.
        if(!role&&gat&&r.parcelModels.size()<512&&dim.x<=180&&dim.z<=180&&dim.y<=240&&
           (dim.x>35||dim.z>35||dim.y>35)){
            float cx=(lo.x+hi.x)*0.5f,cy=10*g->height+10-(lo.z+hi.z)*0.5f;
            float ox=cx-ax,oy=cy-(5*g->height+o->position.z);
            auto rect=hro_style::footprint(cx,cy,dim.x/2,dim.z/2);
            bool inside=rect.x0>=1&&rect.y0>=1&&rect.x1<gat->width-2&&rect.y1<gat->height-2;
            int blocked=0,total=0;
            for(int y=rect.y0;inside&&y<=rect.y1;++y)for(int x=rect.x0;x<=rect.x1;++x){
                auto gc=gat->cubes[x][y];auto tc=g->cubes[x/2][y/2];
                if(!gc||!tc||tc->tileUp<0){inside=false;break;}
                for(float h:tc->heights)if(!std::isfinite(h)||std::abs(h+ground)>8){inside=false;break;}
                ++total;blocked+=gc->gatType==1;
            }
            bool tree=hro_semantic::treeName(m->fileName);
            if(inside&&total>0&&blocked*100>=total*(tree?10:35)&&std::abs(ox)<=60&&std::abs(oy)<=60){
                bool building=hro_semantic::buildingName(m->fileName);
                // Unknown names stay unclassified unless broad, tall and
                // substantially blocked; eligible only in explicitly urban lots.
                bool substantial=dim.x>=35&&dim.z>=35&&dim.y>=25&&blocked*100>=total*60;
                if(tree||building||substantial){
                    r.urbanEvidence+=building&&!tree;r.treeEvidence+=tree;
                    nlohmann::json object=*o,model=*m;
                    object["type"]="rswobject";model["type"]="rswmodel";model["gatCollision"]=true;model["gatType"]=-1;
                    r.parcelModels.push_back({nlohmann::json::array({object,model}),m->objectName,
                        dim.x/2,dim.z/2,ox,oy,lo.y+o->position.y,false,
                        tree?hro_plan::Tree:hro_plan::Building,o->position.x,o->position.z,o->position.y,sourceField.sample(rect)});
                }
            }
        }
        // A group may include medium equipment and support structures.
        // Capture geometry bounds, not a terrain fragment. Require
        // approximately level, textured ground beneath the whole piece.
        float maxSpan=hro_style::supportName(m->fileName)?105.0f:75.0f;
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
                auto rect=hro_style::footprint((lo.x+hi.x)*0.5f,(y0+y1)*0.5f,dim.x/2,dim.z/2);
                bool walkable=gat&&rect.x0>=0&&rect.y0>=0&&rect.x1<gat->width-1&&rect.y1<gat->height-1;
                for(int y=rect.y0;walkable&&y<=rect.y1;++y)for(int x=rect.x0;x<=rect.x1;++x){
                    auto c=gat->cubes[x][y];if(!c||c->gatType!=0){walkable=false;break;}
                }
                model["gatCollision"]=!walkable;
                bounds.push_back({lo.x,y0,hi.x,y1,-ground,m->fileName,walkable});
                r.pieces.push_back({nlohmann::json::array({object,model}),m->objectName,
                    ax,5*g->height+o->position.z,o->position.y,role});
            }
        }
        if(dim.x>35||dim.z>35||dim.y>65||length>5*width)return;
        float cx=(lo.x+hi.x)*0.5f,cy=10*g->height+10-(lo.z+hi.z)*0.5f;
        float ox=cx-ax,oy=cy-(5*g->height+o->position.z);
        if(std::abs(ox)>30||std::abs(oy)>30)return;
        auto rect=hro_style::footprint(cx,cy,dim.x/2,dim.z/2);
        // Only reproduce a walk-through footprint when the original GAT
        // explicitly permits every covered cell. Never guess from a name.
        bool walkable=gat&&rect.x0>=0&&rect.y0>=0&&rect.x1<gat->width-1&&rect.y1<gat->height-1;
        for(int y=rect.y0;walkable&&y<=rect.y1;++y)for(int x=rect.x0;x<=rect.x1;++x){
            auto c=gat->cubes[x][y];
            if(!c||c->gatType!=0){walkable=false;break;}
        }
        nlohmann::json object=*o,model=*m;
        object["type"]="rswobject";model["type"]="rswmodel";
        model["gatCollision"]=!walkable;model["gatType"]=-1;
        if(role==1)++r.eligibleCarts;else if(role==2)++r.eligibleSupports;
        r.models.push_back({nlohmann::json::array({object,model}),m->objectName,
            dim.x/2,dim.z/2,ox,oy,lo.y+o->position.y,walkable,role,
            o->position.x,o->position.z,o->position.y,sourceField.sample(rect)});
    });
    r.junctions=hro_style::learnJunctions(junctionBounds);
    r.groups=hro_assembly::learn(bounds);
    r.groupBounds=std::move(bounds);
    for(const auto& group:r.groups)
        r.groupContext.push_back(sourceField.sample(hro_style::footprint(
            (group.x0+group.x1)*0.5f,(group.y0+group.y1)*0.5f,
            (group.x1-group.x0)*0.5f,(group.y1-group.y0)*0.5f)));
    for(auto& m:r.models)for(const auto& group:r.groups){
        if(hro_context::groupAffinity(5*g->width+m.sourceX+m.offsetX,5*g->height+m.sourceY+m.offsetY,
                                     group.x0,group.y0,group.x1,group.y1)){
            m.groupAssociated=true;break;
        }
    }
    // Start learning complete local scenes: attach observed point lights
    // to the nearest supported assembly and keep their relative offsets.
    r.groupLights.resize(r.groups.size());
    for(const auto& lamp:sourceLamps){
        int bestGroup=-1;float bestDistance=1e9f;
        for(int i=0;i<int(r.groups.size());++i){
            const auto& group=r.groups[i];
            float dx=(std::max)({0.0f,group.x0-lamp.x,lamp.x-group.x1});
            float dy=(std::max)({0.0f,group.y0-lamp.y,lamp.y-group.y1});
            float height=group.base-lamp.z;
            float d=dx*dx+dy*dy;
            if(d<=400&&height>=5&&height<=60&&d<bestDistance){
                bestGroup=i;bestDistance=d;
            }
        }
        if(bestGroup>=0&&r.groupLights[bestGroup].size()<6){
            const auto& group=r.groups[bestGroup];
            r.groupLights[bestGroup].push_back({lamp.sample,lamp.x-(group.x0+group.x1)*0.5f,
                lamp.y-(group.y0+group.y1)*0.5f,group.base-lamp.z});
            ++r.learnedGroupLights;
        }
    }
    int best=-1;
    for(int i=0;i<int(r.linear.size());++i){
        auto& m=r.linear[i];m.pitch=m.length;
        if(!hro_style::straightTrackName(m.name))continue;
        auto legacy=hro_style::repeatPitch(repeatPoints,m.source,m.alongX,m.length);
        auto neighbours=hro_style::neighbourPitch(observations,m.source,m.alongX,
            m.ends.length>0?m.ends.length:m.length);
        // Prefer actual rendered neighbours when compatible with the
        // planning footprint; otherwise use the v3.702 repeat evidence.
        m.fromNeighbours=neighbours.evidence>=4&&neighbours.step<=m.length*1.10f;
        auto measured=m.fromNeighbours?neighbours:legacy;
        auto spacing=hro_style::chooseRailSpacing(measured,m.ends);
        if(spacing.evidence>=4){
            m.observedPitch=measured.step;m.pitch=spacing.step;m.evidence=spacing.evidence;
            m.verified=spacing.verified;
            if(m.verified){++r.verifiedVariants;
                if(std::abs(m.pitch-measured.step)>0.25f)++r.adjustedPitch;}
            else {
                ++r.fallbackVariants;
                // The profile test is inconclusive, but a repeated named
                // straight piece can use its measured longitudinal extent.
                // Keep the conservative v3.702 planning envelope.
                float compact=hro_style::compactRailPitch(m.pitch,m.ends.length);
                if(compact<m.pitch){m.pitch=compact;m.compacted=true;++r.compactVariants;}
            }
            if(m.fromNeighbours)++r.neighbourVariants;
        }
        // Never require a symmetric mesh profile for automatic selection.
        if(m.evidence>=4&&m.pitch<=m.length*1.10f){
            int score=m.evidence+(m.verified?10000:0);
            if(score>best){best=score;r.suggestedLinear=i;}
        }
    }
    // Capture actual offsets of recognized railway accessories relative
    // to the nearest observed rail of the same orientation and scale.
    // Preserve their original model orientation and scale.
    r.attachments.resize(r.linear.size());
    for(int i=0;i<int(r.linear.size());++i){
        auto& rail=r.linear[i];
        if(!hro_style::straightTrackName(rail.name))continue;
        for(int j=0;j<int(r.attachmentModels.size());++j){
            auto& m=r.attachmentModels[j];
            const hro_style::RailObservation* nearest=nullptr;float bestDist=1e9f;
            for(auto& p:observations)if(hro_style::sameVariant(p.pivot,rail.source)){
                float dx=5*g->width+m.sourceX+m.offsetX-p.cx,
                      dy=5*g->height+m.sourceY+m.offsetY-p.cy;
                float along=std::abs(rail.alongX?dx:dy),across=std::abs(rail.alongX?dy:dx);
                if(along>rail.pitch*0.85f||across>rail.width/2+(m.role==1?6:25))continue;
                ++r.nearAttachments;
                float bottom=m.bottomOffset-m.sourceZ;
                if(std::abs(bottom-p.bottom)>(m.role==1?14:18)){++r.attachmentHeightReject;continue;}
                float d=dx*dx+dy*dy;if(d<bestDist){nearest=&p;bestDist=d;}
            }
            if(nearest){
                if(!m.walkable)++r.attachmentBlocked;
                r.attachments[i].push_back({j,m.sourceX-nearest->pivot.x,m.sourceY-nearest->pivot.y,m.sourceZ-nearest->pivot.z,
                    int(nearest-observations.data())});
            }
        }
    }
    return r;
}
// Plan structures on the new walkable mask BEFORE constructing GND/GAT.
// Pads are chosen from genuine model footprints, not source map locations.
struct RailRun {int variant;std::vector<hro_style::TrackCell> cells;float level;};
struct GroupSite {int group;float x,y,level;};
struct StructurePlan {
    hro_relief::Pads pads;
    hro_minimap::Grid collision;
    std::vector<unsigned char> used;
    std::vector<RailRun> rails;
    std::vector<GroupSite> groups,junctions,parcels;
    int budget=0,blocked=0,variants=0,learned=0,spaceReject=0,padReject=0,reserveReject=0,maxBeforeRelief=0;
    int contextGroups=0,contextGroupCost=0;
    StructurePlan(const hro_minimap::Grid& g,int w,int h,unsigned seed,float relief):
        pads(w,h,seed,relief),collision(g),used(g.types.size(),0){}
};
inline bool railwayActive(const Reference& ref,int index){
    return index>=0&&index<int(ref.linear.size())&&
        hro_style::straightTrackName(ref.linear[index].name)&&ref.linear[index].evidence>=4;
}
inline StructurePlan prepare(const Reference& ref,const hro_minimap::Grid& layout,int w,int h,
        unsigned seed,float relief,int density,int linearSample,bool assemblies,int minCoverage,
        int minDifference,const hro_minimap::Grid& original,hro_unified::Layout layoutMode=hro_unified::Layout::Free,const hro_plan::Plan* semantic=nullptr){
    StructurePlan plan(layout,w,h,seed,relief);
    if(!hro_minimap::valid(layout)||density<=0)return plan;
    const int expectedRegions=hro_plan::scan(layout).regions;
    std::mt19937 rng(seed^0x7d671cc3u);
    std::vector<int> positions,floorCells;
    for(int y=0;y<layout.h-1;++y)for(int x=0;x<layout.w-1;++x)
        if(hro_minimap::playable(layout,x,y))positions.push_back(y*layout.w+x);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(hro_plan::floor(layout,x,y))floorCells.push_back(y*w+x);
    plan.budget=expectedRegions==1?hro_unified::collisionBudget(layoutMode,int(positions.size()*8/100)):0;
    if(minCoverage>0){
        int minimum=int((std::size_t(layout.w-1)*(layout.h-1)*minCoverage+99)/100);
        plan.budget=(std::min)(plan.budget,(std::max)(0,int(positions.size())-minimum));
    }
    auto pad=[&](hro_style::Rect r,float& level){
        // A GAT cell occupies one half of a GND tile.
        return plan.pads.add(r.x0/2,r.y0/2,r.x1/2+1,r.y1/2+1,level);
    };
    // Learned junctions remain in the reference library, but cannot be
    // placed independently: their outgoing arms must be connected by a
    // future route graph with verified mesh joins.
    if(linearSample>=0&&linearSample<int(ref.linear.size())){
        const auto& selected=ref.linear[linearSample];
        const bool railway=railwayActive(ref,linearSample);
        auto railBudget=hro_style::railwayBudget(ref.railObjects,ref.sourceFloor,int(positions.size()),density);
        std::vector<hro_style::Rect> railReservations;
        std::vector<int> variants{linearSample};
        if(railwayActive(ref,linearSample))for(int i=0;i<int(ref.linear.size());++i){
            const auto& m=ref.linear[i];
            if(i!=linearSample&&m.name==selected.name&&m.evidence>=4&&m.pitch<=m.length*1.10f)
                variants.push_back(i);
        }
        std::stable_sort(variants.begin()+1,variants.end(),[&](int a,int b){return ref.linear[a].width<ref.linear[b].width;});
        if(variants.size()>12)variants.resize(12);
        plan.variants=int(variants.size());
        for(int i:variants)if(i<int(ref.attachments.size()))plan.learned+=int(ref.attachments[i].size());
        auto candidates=positions;
        for(std::size_t i=candidates.size();i>1;--i)std::swap(candidates[i-1],candidates[rng()%i]);
        if(candidates.size()>20000)candidates.resize(20000);
        const int desired=railway?railBudget.routes:(std::min)(90,(std::max)(2,int(floorCells.size())*density/8500));
        const hro_style::ClearIndex searchIndex(layout,plan.used);
        bool staticSearch=true;
        auto sample=[&](const LinearSample& m,float x,float y,hro_style::TrackCell& out){
            auto rect=hro_style::footprint(x,y,m.alongX?m.length/2:m.width/2,m.alongX?m.width/2:m.length/2);
            if(!(staticSearch?searchIndex.clear(rect):hro_style::clear(layout,rect,plan.used))){++plan.spaceReject;return false;}
            // Height is deliberately not consulted until the pad is planned.
            out={x,y,0,rect};return true;
        };
        struct Candidate {int variant,count;float x,y;};
        std::vector<Candidate> runs;
        for(int i:variants){
            const auto& m=ref.linear[i];
            if(hro_style::straightTrackName(m.name)&&m.evidence<4)continue;
            if(!std::isfinite(m.pitch)||m.pitch<=0||m.pitch>m.length*1.10f)continue;
            for(int pos:candidates){
                float x=(pos%layout.w)*5+2.5f,y=(pos/layout.w)*5+2.5f;
                auto run=hro_style::trackRun(x,y,m.pitch,m.alongX,railway?(std::min)(32,railBudget.pieces):18,
                    [&](float px,float py,hro_style::TrackCell& p){return sample(m,px,py,p);});
                if(run.size()<2)continue;
                if(railway){
                    if(!hro_style::usefulRailLength(int(run.size()),m.pitch))continue;
                    auto rect=hro_style::railBounds(run);
                    if(!railBudget.permits(int(run.size()),hro_style::railArea(rect))||
                        !hro_style::railTerminal(layout,searchIndex,rect,m.alongX,false)||
                        !hro_style::railTerminal(layout,searchIndex,rect,m.alongX,true))continue;
                }
                runs.push_back({i,int(run.size()),x,y});
                plan.maxBeforeRelief=(std::max)(plan.maxBeforeRelief,int(run.size()));
            }
        }
        std::stable_sort(runs.begin(),runs.end(),[&](const Candidate& a,const Candidate& b){
            // A verified join is better, but don't sacrifice a long
            // reference-supported run for a tiny verified fragment.
            int sa=a.count*4+(ref.linear[a.variant].verified?3:0);
            int sb=b.count*4+(ref.linear[b.variant].verified?3:0);
            if(sa!=sb)return sa>sb;
            return a.count*ref.linear[a.variant].pitch>b.count*ref.linear[b.variant].pitch;
        });
        staticSearch=false; // reservations now change after each accepted run
        for(const auto& c:runs){
            if(int(plan.rails.size())>=desired)break;
            const auto& m=ref.linear[c.variant];
            auto run=hro_style::trackRun(c.x,c.y,m.pitch,m.alongX,c.count,
                [&](float px,float py,hro_style::TrackCell& p){return sample(m,px,py,p);});
            if(int(run.size())!=c.count)continue;
            auto rect=hro_style::railBounds(run);
            if(railway){
                if(!railBudget.permits(int(run.size()),hro_style::railArea(rect)))continue;
                bool separated=true;
                for(auto other:railReservations)if(!hro_style::separatedRail(rect,other)){separated=false;break;}
                if(!separated){++plan.reserveReject;continue;}
            }
            if(!hro_style::clear(layout,rect,plan.used)){++plan.spaceReject;continue;}
            float level=0;if(!pad(rect,level)){++plan.padReject;continue;}
            hro_style::mark(layout,rect,plan.used);
            if(railway){
                railBudget.consume(int(run.size()),hro_style::railArea(rect));
                railReservations.push_back(rect);
            }
            plan.rails.push_back({c.variant,std::move(run),level});
        }
    }
    if(assemblies&&!ref.groups.empty()){
        const hro_context::Field context(layout);
        int wanted=(std::min)(36,(std::max)(1,int(floorCells.size())*density/16000));
        for(std::size_t i=floorCells.size();i>1;--i)std::swap(floorCells[i-1],floorCells[rng()%i]);
        std::vector<int> order(ref.groups.size());for(int i=0;i<int(order.size());++i)order[i]=i;
        for(std::size_t i=order.size();i>1;--i)std::swap(order[i-1],order[rng()%i]);
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){return ref.groups[a].priority>ref.groups[b].priority;});
        for(int gi:order){
            if(int(plan.groups.size())>=wanted)break;
            const auto& group=ref.groups[gi];
            float hx=(group.x1-group.x0)*0.5f,hy=(group.y1-group.y0)*0.5f;
            // Score a bounded shuffled set of sites by source surroundings;
            // ties retain seeded order. Geometry and GAT checks remain authoritative.
            std::vector<std::pair<int,int>> ranked;
            auto origin=gi<int(ref.groupContext.size())?ref.groupContext[gi]:hro_context::Profile{};
            for(std::size_t k=0;k<floorCells.size()&&k<1800;++k){
                int pos=floorCells[k];
                float x=(pos%w)*10+5.0f,y=(pos/w)*10+5.0f;
                auto rect=hro_style::footprint(x,y,hx,hy);
                ranked.emplace_back(hro_context::mismatch(origin,context.sample(rect)),pos);
            }
            std::stable_sort(ranked.begin(),ranked.end(),[](auto a,auto b){return a.first<b.first;});
            for(auto candidate:ranked){
                int pos=candidate.second;
                float x=(pos%w)*10+5.0f,y=(pos/w)*10+5.0f;
                auto rect=hro_style::footprint(x,y,hx,hy,2.5f);
                if(!hro_style::clear(plan.collision,rect,plan.used)){++plan.spaceReject;continue;}
                auto blocked=hro_assembly::groupFootprint(group,ref.groupBounds,x,y);
                int cost=hro_assembly::reservePieces(plan.collision,rect,blocked,plan.budget,plan.used);
                if(cost<0){++plan.reserveReject;continue;}
                auto undo=[&](){for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx)
                    plan.collision.types[std::size_t(yy)*layout.w+xx]=0;};
                if(hro_plan::scan(plan.collision).regions!=expectedRegions||
                   (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,plan.collision)<minDifference)){
                    undo();++plan.reserveReject;continue;}
                float level=0;if(!pad(rect,level)){undo();++plan.padReject;continue;}
                hro_style::mark(layout,rect,plan.used);
                plan.budget-=cost;plan.blocked+=cost;plan.groups.push_back({gi,x,y,level});
                if(origin.valid){++plan.contextGroups;plan.contextGroupCost+=candidate.first;}
                break;
            }
        }
    }
    // The reserve ring guarantees a detour, but keep a final safety check.
    if(hro_plan::scan(plan.collision).regions!=expectedRegions||
       (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,plan.collision)<minDifference)){
        return StructurePlan(layout,w,h,seed,relief);
    }
    if(semantic&&!ref.parcelModels.empty()&&semantic->roles.size()==layout.types.size()){
        std::vector<int> sites;
        for(int y=2;y<h-2;++y)for(int x=2;x<w-2;++x){
            int role=hro_unified::protectedRole(*semantic,x,y);
            if(role==hro_plan::Building||role==hro_plan::Tree)sites.push_back(y*w+x);
        }
        // Large buildings first, then small sites. Each accepted footprint
        // is on a blocked semantic parcel and flattened before construction.
        std::shuffle(sites.begin(),sites.end(),rng);
        std::vector<int> order(ref.parcelModels.size());for(int i=0;i<int(order.size());++i)order[i]=i;
        std::shuffle(order.begin(),order.end(),rng);
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){
            const auto& x=ref.parcelModels[a];const auto& y=ref.parcelModels[b];return x.halfX*x.halfY>y.halfX*y.halfY;});
        int wanted=(std::min)(180,int(sites.size())*density/1800);
        int checks=0;
        for(int pass=0;pass<3&&int(plan.parcels.size())<wanted&&checks<80000;++pass)for(int mi:order){
            if(int(plan.parcels.size())>=wanted||checks>=80000)break;
            const auto& m=ref.parcelModels[mi];
            auto offset=std::size_t(rng()%sites.size());
            for(std::size_t k=0;k<sites.size()&&k<500&&checks<80000;++k,++checks){
                int pos=sites[(k+offset)%sites.size()];
                float x=(pos%w)*10+5.f,y=(pos/w)*10+5.f;
                auto rect=hro_style::footprint(x,y,m.halfX,m.halfY,5.f);
                if(!hro_semantic::parcel(*semantic,rect.x0,rect.y0,rect.x1,rect.y1,m.role,plan.used))continue;
                float level=0;if(!pad(rect,level))continue;
                hro_style::mark(layout,rect,plan.used);plan.parcels.push_back({mi,x,y,level});break;
            }
        }
    }
    return plan;
}
struct Result {int parcels=0;int contextProps=0,contextPropCost=0,contextLights=0,contextLightCost=0;int models=0,lights=0,blocked=0,lightmaps=0,groups=0,linear=0,railPieces=0,props=0,walkableProps=0,anchoredLights=0,longestRail=0,railVariants=0,railCarts=0,railSupports=0,learnedAttachments=0,attachmentSpaceReject=0,attachmentGroundReject=0,attachmentCollisionReject=0,verifiedPieces=0,fallbackPieces=0,sceneLights=0,compactPieces=0,occlusionCells=0,edgeProps=0,junctions=0,junctionPieces=0,largeGroups=0,sounds=0,wallLightmaps=0;};
inline Result apply(Map* map,const Reference& ref,const hro_minimap::Grid& layout,
        unsigned seed,int density,bool objects,bool lights,int minCoverage,int minDifference,
        const hro_minimap::Grid& original,float brightness,
        const std::vector<unsigned char>& rockMask,int linearSample,bool assemblies,const StructurePlan& structures,bool sounds,bool finishLighting){
    Result result;auto g=map->rootNode->getComponent<Gnd>();auto gat=map->rootNode->getComponent<Gat>();
    auto collision=structures.collision;const int w=g->width,h=g->height;
    const int expectedRegions=hro_plan::scan(layout).regions;
    (void)assemblies;(void)minCoverage;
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
    auto used=structures.used;
    std::vector<std::pair<int,int>> lightAnchors;
    auto anchor=[&](float x,float y){
        int gx=int(x/10),gy=int(y/10);
        if(gx>=0&&gy>=0&&gx<w&&gy<h)lightAnchors.push_back({gx,gy});
    };
    const bool railway=railwayActive(ref,linearSample);
    struct RailPlaced {int variant;float x,y,height;};
    std::vector<RailPlaced> railPlaced;
    result.railVariants=structures.variants;result.learnedAttachments=structures.learned;
    for(const auto& run:structures.rails){
        const auto& m=ref.linear[run.variant];
        for(auto p:run.cells){
            float rx=p.x-5*w-m.offsetX,ry=p.y-5*h+m.offsetZ,rz=run.level+m.bottomOffset;
            auto data=m.components;data[0]["position"]=glm::vec3(rx,rz,ry);
            auto n=new Node("HRO_linear_"+std::to_string(++result.models),map->rootNode);
            n->addComponentsFromJson(data);
            if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
            railPlaced.push_back({run.variant,rx,ry,rz});++result.railPieces;
            if(m.verified)++result.verifiedPieces;else ++result.fallbackPieces;
            if(m.compacted)++result.compactPieces;
        }
        if(!run.cells.empty()){
            anchor(run.cells.front().x,run.cells.front().y);
            anchor(run.cells.back().x,run.cells.back().y);
            auto middle=run.cells[run.cells.size()/2];anchor(middle.x,middle.y);
        }
        ++result.linear;result.longestRail=(std::max)(result.longestRail,int(run.cells.size()));
    }
    for(const auto& site:structures.junctions){
        const auto& j=ref.junctions[site.group];
        float cx=(j.x0+j.x1)*0.5f,cy=(j.y0+j.y1)*0.5f;
        ++result.junctions;anchor(site.x,site.y);
        for(int index:j.members){
            const auto& m=ref.junctionPieces[index];
            auto data=m.components;
            data[0]["position"]=glm::vec3(site.x+m.x-cx-5*w,site.level+m.z-j.base,site.y+m.y-cy-5*h);
            auto n=new Node("HRO_junction_"+std::to_string(++result.models),map->rootNode);
            n->addComponentsFromJson(data);
            if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
            ++result.junctionPieces;
        }
    }
    // Accessories can overlap the parent rail but not other accessories
    // or reserved groups. Non-walkable source models require a safe GAT
    // reservation and count against the existing decoration budget.
    int budget=structures.budget;
    result.blocked=structures.blocked;
    std::vector<unsigned char> accessoryUsed(layout.types.size(),0);
    // Protect junction compositions and group footprints from accessories
    // whose parent is a different straight run.
    for(const auto& site:structures.junctions){
        const auto& j=ref.junctions[site.group];
        hro_style::mark(layout,hro_style::footprint(site.x,site.y,(j.x1-j.x0)*0.5f,(j.y1-j.y0)*0.5f),accessoryUsed);
    }
    for(const auto& site:structures.groups){
        const auto& j=ref.groups[site.group];
        hro_style::mark(layout,hro_style::footprint(site.x,site.y,(j.x1-j.x0)*0.5f,(j.y1-j.y0)*0.5f,2.5f),accessoryUsed);
    }
    if(railway&&objects&&density>0){
        for(const auto& p:railPlaced){
            if(p.variant>=int(ref.attachments.size()))continue;
            const auto& learned=ref.attachments[p.variant];if(learned.empty())continue;
            // Prefer a support from the same observed parent as a cart
            // whenever one was placed. Retain the source composition.
            int parent=-1;
            for(int role:{1,2}){
                if(rng()%100>=unsigned(role==1?18:55)*unsigned(density)/100)continue;
                std::vector<std::size_t> order;
                std::size_t first=rng()%learned.size();
                for(std::size_t k=0;k<learned.size();++k)order.push_back((first+k)%learned.size());
                if(parent>=0)std::stable_partition(order.begin(),order.end(),[&](std::size_t k){return learned[k].parent==parent;});
                for(auto k:order){
                    auto a=learned[k];const auto& m=ref.attachmentModels[a.model];
                    if(m.role!=role)continue;
                    float x=p.x+a.dx,y=p.y+a.dy,z=p.height+a.dz;
                    auto rect=hro_style::footprint(x+5*w+m.offsetX,y+5*h+m.offsetY,m.halfX,m.halfY);
                    if(!hro_style::clear(collision,rect,accessoryUsed)){++result.attachmentSpaceReject;continue;}
                    float lo=1e9f,hi=-1e9f;
                    for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx){
                        auto c=gat->cubes[xx][yy];lo=(std::min)({lo,c->h1,c->h2,c->h3,c->h4});
                        hi=(std::max)({hi,c->h1,c->h2,c->h3,c->h4});
                    }
                    if(hi-lo>5||std::abs(z-m.bottomOffset-(lo+hi)*0.5f)>(role==1?14:10)){
                        ++result.attachmentGroundReject;continue;
                    }
                    if(!m.walkable){
                        int cost=hro_assembly::reserve(collision,rect,budget,accessoryUsed);
                        if(!cost){++result.attachmentCollisionReject;continue;}
                        if(hro_plan::scan(collision).regions!=expectedRegions||
                           (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,collision)<minDifference)){
                            for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx)
                                collision.types[std::size_t(yy)*layout.w+xx]=0;
                            ++result.attachmentCollisionReject;continue;
                        }
                        budget-=cost;result.blocked+=cost;
                    }
                    hro_style::mark(layout,rect,accessoryUsed);hro_style::mark(layout,rect,used);
                    auto data=m.components;data[0]["position"]=glm::vec3(x,z,y);
                    auto n=new Node("HRO_rail_attachment_"+std::to_string(++result.models),map->rootNode);
                    n->addComponentsFromJson(data);
                    if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
                    if(role==1){++result.railCarts;parent=a.parent;}else ++result.railSupports;
                    anchor(x+5*w+m.offsetX,y+5*h+m.offsetY);break;
                }
            }
        }
    }
    // Learn the source model density per walkable GAT cell, with hard
    // limits to keep generation bounded on unusually large references.
    int target=hro_assembly::propTarget(int(positions.size()),ref.sourceFloor,ref.sourceModels,density);
    // Emit the groups reserved before terrain construction. Do not
    // discard an entire assembly just because its accessory has no match.
    for(const auto& p:structures.groups){
        const auto& group=ref.groups[p.group];
        float cx=(group.x0+group.x1)*0.5f,cy=(group.y0+group.y1)*0.5f;
        ++result.groups;anchor(p.x,p.y);
        if(group.members.size()>=12)++result.largeGroups;
        for(int index:group.members){
            const auto& m=ref.pieces[index];
            auto data=m.components;
            data[0]["position"]=glm::vec3(p.x+m.x-cx-5*w,p.level+m.z-group.base,p.y+m.y-cy-5*h);
            auto n=new Node("HRO_group_"+std::to_string(result.groups)+"_"+std::to_string(++result.models),map->rootNode);
            n->addComponentsFromJson(data);
            if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
        }
    }
    // Already-blocked lots: no collision budget is consumed and exact GAT
    // stays identical. Emit only the measured model reserved on a flat pad.
    for(const auto& site:structures.parcels){
        const auto& m=ref.parcelModels[site.group];auto data=m.components;
        data[0]["position"]=glm::vec3(site.x-m.offsetX-5*w,site.level+m.bottomOffset,site.y-m.offsetY-5*h);
        auto n=new Node("HRO_parcel_"+std::to_string(++result.models),map->rootNode);n->addComponentsFromJson(data);
        if(auto model=n->getComponent<RswModel>())model->objectName=m.objectName;
        ++result.parcels;anchor(site.x,site.y);
    }
    target=hro_context::remainingProps(target,result.models);
    const hro_context::Field context(layout);
    auto groupCollision=collision;
    auto groupUsed=used;
    int groupBlocked=result.blocked;
    struct Pending{const ModelSample* sample;float x,y,height;bool edge;int contextCost;};
    std::vector<Pending> pending;
    if(objects&&!ref.models.empty()&&!positions.empty()){
        // Spatially distributed candidates, with measured rectangular
        // footprints instead of a large symmetric radius around the pivot.
        std::vector<int> candidates=positions;
        for(std::size_t i=candidates.size();i>1;--i)std::swap(candidates[i-1],candidates[rng()%i]);
        if(candidates.size()>30000)candidates.resize(30000);
        for(int pass=0;pass<4&&int(pending.size())<target;++pass)for(int pos:candidates){
            if(int(pending.size())>=target)break;
            float x=(pos%layout.w)*5+2.5f,y=(pos/layout.w)*5+2.5f;
            bool associated=false;
            for(const auto& site:structures.groups){
                const auto& group=ref.groups[site.group];
                float hx=(group.x1-group.x0)*0.5f,hy=(group.y1-group.y0)*0.5f;
                if(hro_context::groupAffinity(x,y,site.x-hx,site.y-hy,site.x+hx,site.y+hy)){
                    associated=true;break;
                }
            }
            const ModelSample* best=nullptr;
            hro_style::Rect rect{};int bestCost=100000;
            bool edge=false;
            // Bounded tournament among observed models. No asset names or
            // map type hardcoded. Keep actual source transforms and bias
            // associated props toward the relocated assemblies.
            for(int attempt=0;attempt<6;++attempt){
                const auto& m=ref.models[rng()%ref.models.size()];
                if(railway&&(m.role==1||m.role==2))continue;
                auto footprint=hro_style::footprint(x,y,m.halfX,m.halfY);
                if(!hro_style::clear(collision,footprint,used))continue;
                auto profile=context.sample(footprint);
                bool isEdge=false;
                for(int yy=footprint.y0-1;yy<=footprint.y1+1&&!isEdge;++yy)
                    for(int xx=footprint.x0-1;xx<=footprint.x1+1;++xx)
                        if(!hro_minimap::playable(layout,xx,yy)){isEdge=true;break;}
                if(!m.context.valid&&pass==0&&!isEdge)continue;
                int cost=hro_context::propCost(m.context,profile,m.groupAssociated,associated);
                if(cost<bestCost){best=&m;rect=footprint;bestCost=cost;edge=isEdge;}
            }
            if(!best)continue;
            const auto& m=*best;
            float lo=1e9f,hi=-1e9f;
            for(int yy=rect.y0;yy<=rect.y1;++yy)for(int xx=rect.x0;xx<=rect.x1;++xx){
                auto c=gat->cubes[xx][yy];
                lo=(std::min)({lo,c->h1,c->h2,c->h3,c->h4});
                hi=(std::max)({hi,c->h1,c->h2,c->h3,c->h4});
            }
            if(hi-lo>5)continue;
            int blocked=0;
            if(!m.walkable){
                blocked=hro_assembly::reserve(collision,rect,budget,used);
                if(!blocked)continue;
            }
            hro_style::mark(layout,rect,used);
            pending.push_back({&m,x-m.offsetX,y-m.offsetY,(lo+hi)*0.5f,edge,bestCost});
            budget-=blocked;result.blocked+=blocked;
        }
        // Keep the accepted structural layer if decoration invalidates GAT.
        if(hro_plan::scan(collision).regions!=expectedRegions||
           (hro_minimap::valid(original)&&hro_plan::layoutDifference(original,collision)<minDifference)){
            collision=groupCollision;used=groupUsed;pending.clear();result.blocked=groupBlocked;
        }
        for(const auto& p:pending){
            auto data=p.sample->components;
            data[0]["position"]=glm::vec3(p.x-5*w,p.sample->bottomOffset+p.height,p.y-5*h);
            auto n=new Node("HRO_prop_"+std::to_string(++result.models),map->rootNode);
            n->addComponentsFromJson(data);
            if(auto m=n->getComponent<RswModel>())m->objectName=p.sample->objectName;
            ++result.props;if(p.sample->walkable)++result.walkableProps;
            if(p.sample->context.valid){++result.contextProps;result.contextPropCost+=p.contextCost;}
            if(p.edge)++result.edgeProps;
            if(p.sample->groupAssociated)anchor(p.x+p.sample->offsetX,p.y+p.sample->offsetY);
        }
    }
    for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
        gat->cubes[x][y]->gatType=collision.types[std::size_t(y)*gat->width+x];
    std::cout<<"HRO generation: learned groups="<<ref.groups.size()<<" placed groups="<<result.groups
        <<" straight strips="<<result.linear<<" linear pieces="<<result.railPieces<<" models="<<result.models<<" blocked GAT="<<result.blocked<<std::endl;
    // Ambient audio is independent of lamp placement and rail RNG.
    if(sounds&&!ref.sounds.empty()&&!floorCells.empty()&&density>0){
        std::mt19937 audio(seed^0x61756469u);
        auto candidates=floorCells;
        std::shuffle(candidates.begin(),candidates.end(),audio);
        int target=hro_ambient::soundTarget(int(ref.sounds.size()),int(positions.size()),ref.sourceFloor,density);
        std::vector<std::pair<int,int>> placed;
        for(int pos:candidates){
            if(result.sounds>=target)break;
            int x=pos%w,y=pos/w;
            if(!hro_minimap::playable(collision,x*2,y*2)||used[std::size_t(y*2)*layout.w+x*2])continue;
            bool clear=true;
            for(auto q:placed)if((q.first-x)*(q.first-x)+(q.second-y)*(q.second-y)<100){clear=false;break;}
            if(!clear)continue;
            const auto& sample=ref.sounds[audio()%ref.sounds.size()];
            auto c=g->cubes[x][y];
            auto n=new Node("HRO_sound_"+std::to_string(++result.sounds),map->rootNode);
            auto o=new RswObject();o->position=glm::vec3(x*10+5-5*w,
                hro_relief::sample({c->h1,c->h2,c->h3,c->h4},0.5f,0.5f),y*10+5-5*h);n->addComponent(o);
            auto a=new RswSound(sample.file);a->vol=sample.volume;a->range=sample.range;
            a->cycle=sample.cycle;a->width=sample.width;a->height=sample.height;n->addComponent(a);
            n->addComponent(new BillboardRenderer("data\\sound.png","data\\sound_selected.png"));
            n->addComponent(new CubeCollider(5));placed.emplace_back(x,y);
        }
    }
    if(!lights||floorCells.empty()||density==0)return result;
    std::vector<hro_ambient::Lamp> lamps;
    // Distribute local light sources across the actual new floor.
    // Avoid reusing the positions of any source objects or lights.
    int lightTarget=hro_assembly::lightTarget(int(positions.size()),ref.sourceFloor,int(ref.lights.size()),density);
    for(std::size_t i=floorCells.size();i>1;--i)std::swap(floorCells[i-1],floorCells[rng()%i]);
    // First illuminate the vicinity of relocated structures, then fill
    // remaining dark paths. Search nearby open cells, not occupied props.
    std::vector<int> anchored;
    std::vector<unsigned char> queued(floor.size(),0);
    for(auto p:lightAnchors)for(int d=1;d<=4;++d)for(int dy=-d;dy<=d;++dy)for(int dx=-d;dx<=d;++dx){
        if(std::abs(dx)+std::abs(dy)!=d)continue;
        int x=p.first+dx,y=p.second+dy;
        if(x<0||y<0||x>=w||y>=h)continue;
        int i=y*w+x;if(floor[i]&&!queued[i]){queued[i]=1;anchored.push_back(i);}
    }
    const int anchorCount=int(anchored.size());
    anchored.insert(anchored.end(),floorCells.begin(),floorCells.end());
    // Replay the reference lights relative to each relocated assembly,
    // before distributing the remaining ambient lamps. Keep the point
    // on actual floor; group footprint may contain blocking geometry.
    auto addLamp=[&](int x,int y,const LightSample& sample,float height,bool scene){
        if(x<0||y<0||x>=w||y>=h||!floor[std::size_t(y)*w+x])return false;
        if(!scene&&used[std::size_t(y*2)*layout.w+x*2])return false;
        if(!scene&&!hro_minimap::playable(collision,x*2,y*2)&&!hro_minimap::playable(collision,x*2+1,y*2+1))return false;
        int spacing=scene?4:36;
        for(auto l:lamps)if((l.x-x)*(l.x-x)+(l.y-y)*(l.y-y)<spacing)return false;
        lamps.push_back({x,y,sample.range,height,sample.strength,sample.color});
        auto n=new Node("HRO_light_"+std::to_string(++result.lights),map->rootNode);
        auto c=g->cubes[x][y];
        float ground=hro_relief::sample({c->h1,c->h2,c->h3,c->h4},0.5f,0.5f);
        auto o=new RswObject();o->position=glm::vec3(x*10+5-5*w,ground-height,y*10+5-5*h);n->addComponent(o);
        auto l=new RswLight();l->color=glm::vec3(sample.color[0],sample.color[1],sample.color[2]);
        l->range=sample.range;l->intensity=sample.strength;l->affectShadowMap=true;
        n->addComponent(l);n->addComponent(new BillboardRenderer("data\\light.png","data\\light_selected.png"));
        n->addComponent(new CubeCollider(5));
        return true;
    };
    for(const auto& p:structures.groups){
        if(p.group>=int(ref.groupLights.size()))continue;
        for(const auto& l:ref.groupLights[p.group]){
            if(int(lamps.size())>=lightTarget/2)break;
            if(addLamp(int(std::floor((p.x+l.dx)/10)),int(std::floor((p.y+l.dy)/10)),l.sample,l.height,true)){
                ++result.sceneLights;++result.anchoredLights;
            }
        }
    }
    for(int candidate=0;candidate<int(anchored.size());++candidate){
        if(candidate<anchorCount&&int(lamps.size())>=lightTarget*2/3)candidate=anchorCount;
        if(candidate>=int(anchored.size()))break;
        int pos=anchored[candidate];
        if(int(lamps.size())>=lightTarget)break;
        int x=pos%w,y=pos/w;
        LightSample sample{ref.color,75,1.2f};int cost=100000;
        auto profile=context.sample({x*2,y*2,x*2+1,y*2+1});
        for(int k=0;k<6&&!ref.lights.empty();++k){
            const auto& observed=ref.lights[rng()%ref.lights.size()];
            int match=hro_context::mismatch(observed.context,profile);
            if(match<cost){sample=observed;cost=match;}
        }
        if(addLamp(x,y,sample,18,false)){
            if(candidate<anchorCount)++result.anchoredLights;
            if(sample.context.valid){++result.contextLights;result.contextLightCost+=cost;}
        }
    }
    // Approximate occlusion by solid decorative footprints. Do not
    // change the GAT or pretend this is triangle-level shadow baking.
    std::vector<unsigned char> occlusion(floor.size(),0);
    for(int y=0;y<h;++y)for(int x=0;x<w;++x)if(floor[std::size_t(y)*w+x]){
        int blocked=0;
        for(int dy=0;dy<2;++dy)for(int dx=0;dx<2;++dx){
            auto i=std::size_t(y*2+dy)*layout.w+x*2+dx;
            if(layout.types[i]==0&&collision.types[i]!=0)++blocked;
        }
        if(blocked>=3){occlusion[std::size_t(y)*w+x]=1;++result.occlusionCells;}
    }
    auto field=hro_ambient::lightField(floor,w,h,lamps,ref.ambient,occlusion);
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
        for(auto& c:sum)c/=float(count);
        if(finishLighting&&rockMask.size()==floor.size()){
            // Windows headers define "near" as a legacy macro.
            int rockContactCount=0;
            for(int yy=vy-1;yy<=vy;++yy)for(int xx=vx-1;xx<=vx;++xx)
                if(xx>=0&&yy>=0&&xx<w&&yy<h&&rockMask[std::size_t(yy)*w+xx])++rockContactCount;
            sum=hro_ambient::contactShade(sum,rockContactCount);
        }
        return sum;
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
        // A wall's UV/lightmap top row belongs to its owner cube.
        // Match the exact vertex order used by GndRenderer, and let
        // the raised edge receive less additive light than the foot.
        auto wallShade=[&](int vx,int vy,float height,float other){
            auto s=rockShade(vx,vy);
            return finishLighting?hro_ambient::wallShade(s,height,other):s;
        };
        if(c->tileSide>=0&&x+1<w){
            auto n=g->cubes[x+1][y];
            assign(c->tileSide,{wallShade(x+1,y+1,c->h4,n->h3),wallShade(x+1,y,c->h2,n->h1),
                wallShade(x+1,y+1,n->h3,c->h4),wallShade(x+1,y,n->h1,c->h2)});
            ++result.wallLightmaps;
        }
        if(c->tileFront>=0&&y+1<h){
            auto n=g->cubes[x][y+1];
            assign(c->tileFront,{wallShade(x,y+1,c->h3,n->h1),wallShade(x+1,y+1,c->h4,n->h2),
                wallShade(x,y+1,n->h1,c->h3),wallShade(x+1,y+1,n->h2,c->h4)});
            ++result.wallLightmaps;
        }
    }
    result.lightmaps=int(cache.size());return result;
}
}
