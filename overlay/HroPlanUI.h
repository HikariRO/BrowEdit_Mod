#pragma once
#include "HroPlanCore.h"
#include "HroPlanWebp.h"
#include "HroMinimapPath.h"
#include "HroMinimapDialog.h"
#include <browedit/BrowEdit.h>
#include <browedit/Map.h>
#include <browedit/MapView.h>
#include <browedit/Node.h>
#include <browedit/components/Gnd.h>
#include <browedit/components/Gat.h>
#include <browedit/components/Rsw.h>
#include <chrono>
#include "HroPlanScene.h"
#include "HroPlanRelief.h"
#include "HroPlanRock.h"
#include "HroPlanSurface.h"
#include "HroPlanHybrid.h"
#include "HroPlanStyle.h"
#include "HroPlanUnified.h"
#include "HroPlanKnowledge.h"
#include <browedit/util/FileIO.h>
#include <browedit/Localization.h>
#include <stb/stb_image.h>
#include <fstream>
#include <memory>
#include <filesystem>
namespace hro_plan_ui {
inline const char* tr(const char* en,const char* es){return i18n::spanish?es:en;}
struct State {
    bool pending=false,dirty=false;
    hro_unified::Layout layoutMode=hro_unified::Layout::Exact;
    bool useLayoutReference=false,allowIslands=false;
    hro_semantic::Purpose purpose=hro_semantic::Purpose::Auto;
    hro_semantic::Biome biome=hro_semantic::Biome::Temperate;
    std::string liquidTex;
    int coverage=55,styleChoice=0,adaptedCells=0;
    long long planningMillis=0;
    char knowledgeName[64]="hro_style";
    std::vector<std::string> knowledgeNames;
    std::string knowledgeSelected,styleLabel;
    struct ActiveStyle {
        hro_scene::Reference scene;
        hro_surface::Library surfaces;
        std::vector<std::string> floors,walls,rocks,alternatives;
        std::string floorTex,wallTex,rockTex,blackTex,liquidTex;
        hro_semantic::Purpose purpose=hro_semantic::Purpose::Auto;
        hro_semantic::Biome biome=hro_semantic::Biome::Temperate;
        hro_plan::Family family=hro_plan::Family::Cavern;
        bool rockBanks=false,cliffFinishes=true,hasEnvironment=false;
        int sourceWallFaces=0,wallHeight=40,relief=24,bankRise=65;
    };
    std::unique_ptr<ActiveStyle> active;
    int seed=12345,rooms=4,passage=3,role=0,brush=3,novelty=65;
    bool useMaterials=true,hasEnvironment=false,decorate=true,localLights=true;
    int decorationDensity=85,brightness=135,relief=24;
    bool organic=true,rockBanks=false,mixMaterials=false,linearModels=true,assemblies=true;
    bool cliffFinishes=true,learnedFinishes=true,ambientSounds=true;
    hro_surface::Library surfaces;
    int sourceWallFaces=0;
    int linearSample=-1;
    std::string rockTex;
    int bankWidth=4,bankRise=65;
    int referenceVisual=-1;
    hro_plan::Family family=hro_plan::Family::Cavern;
    std::vector<std::string> rocks,rockAlternatives;
    hro_scene::Reference scene;
    decltype(Rsw::light) referenceLight{};
    decltype(Rsw::fog) referenceFog{};
    std::vector<std::string> floors, walls;
    std::string referenceName,blackTex;
    std::vector<hro_plan::Sample> samples=hro_plan::snowSamples();
    hro_minimap::Grid reference;
    char path[2048]{},name[64]="hro_new_map",filter[128]{};
    int w=150,h=150,mode=0,threshold=90,wallHeight=40;
    hro_plan::Raster raster;
    hro_plan::Plan plan;
    hro_plan::Stats stats;
    std::vector<std::string> textures;
    std::string floorTex,wallTex,protectedTex,message,report;
    bool showReport=false;
    unsigned long long auditId=0;
    std::string auditReport;
};
inline State& state(){static State s;return s;}
inline bool isFree(const State& s){return s.layoutMode==hro_unified::Layout::Free;}
inline const hro_minimap::Grid& layoutReference(const State& s){
    static const hro_minimap::Grid empty{};
    return isFree(s)&&s.useLayoutReference?s.reference:empty;
}
inline std::filesystem::path knowledgeDirectory(){return hro_hybrid::installation().parent_path()/L"knowledge";}
inline void loadTextures(State& s);
inline void open(BrowEdit* editor){
    auto& s=state();s=State{};s.pending=true;s.localLights=false;
    s.seed=int(std::chrono::steady_clock::now().time_since_epoch().count()&0x7fffffff);
    try{s.knowledgeNames=hro_knowledge::names(knowledgeDirectory());loadTextures(s);}catch(const std::exception& e){s.message=e.what();}
    if(editor->activeMapView){s.layoutMode=hro_unified::Layout::Free;s.useLayoutReference=true;s.dirty=true;s.styleChoice=1;}
    if(editor->activeMapView){
        auto map=editor->activeMapView->map;
        s.referenceName=map->name;
        s.scene=hro_scene::capture(map);s.linearSample=s.scene.suggestedLinear;s.localLights=!s.scene.lights.empty();s.styleLabel=s.referenceName;
        if(auto rsw=map->rootNode->getComponent<Rsw>()){
            s.referenceLight=rsw->light;s.referenceFog=rsw->fog;s.hasEnvironment=true;
        }
        auto g=map->rootNode->getComponent<Gnd>();
        auto gat=map->rootNode->getComponent<Gat>();
        if(gat&&gat->width>=2&&gat->height>=2&&gat->width<=4096&&gat->height<=4096){
            s.reference={gat->width,gat->height,std::vector<hro_minimap::Byte>(std::size_t(gat->width)*gat->height,1)};
            for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
                if(gat->cubes[x][y])s.reference.types[std::size_t(y)*gat->width+x]=hro_minimap::Byte(gat->cubes[x][y]->gatType);
        }
        if(g){
            s.w=g->width;s.h=g->height;
            std::vector<int> floors(g->textures.size(),0),walls(floors),rocks(floors);
            std::vector<hro_style::Material> materialStats(g->textures.size());
            auto texIndex=[&](int tile){
                if(tile<0||std::size_t(tile)>=g->tiles.size()||!g->tiles[tile])return -1;
                int t=g->tiles[tile]->textureIndex;
                if(t<0||std::size_t(t)>=g->textures.size()||!g->textures[t])return -1;
                return t;
            };
            auto add=[&](int tile,std::vector<int>& weights){
                if(tile<0||std::size_t(tile)>=g->tiles.size()||!g->tiles[tile])return;
                int t=g->tiles[tile]->textureIndex;if(t<0||std::size_t(t)>=g->textures.size()||!g->textures[t])return;
                auto f=g->textures[t]->file;
                auto slash=f.find_last_of("/\\");
                auto leaf=f.substr(slash==std::string::npos?0:slash+1);
                std::transform(leaf.begin(),leaf.end(),leaf.begin(),[](char c){return c>='A'&&c<='Z'?char(c+32):c;});
                if(leaf=="black.bmp")s.blackTex=f;
                else if(leaf!="backside.bmp"&&!f.empty()&&f.size()<40)++weights[t];
            };
            std::vector<unsigned char> sourceFloor(std::size_t(g->width)*g->height,0);
            if(hro_minimap::valid(s.reference))for(int y=0;y<g->height;++y)for(int x=0;x<g->width;++x)
                sourceFloor[std::size_t(y)*g->width+x]=hro_plan::floor(s.reference,x,y);
            auto observe=[&](int index,hro_surface::Role role){
                int t=texIndex(index);if(t<0)return;
                auto f=g->textures[t]->file;
                if(f.empty()||f.size()>=40||f==s.blackTex)return;
                auto p=g->tiles[index];
                s.surfaces.add(f,role,{p->v1.x,p->v1.y,p->v2.x,p->v2.y,p->v3.x,p->v3.y,p->v4.x,p->v4.y},
                    {p->color.r,p->color.g,p->color.b});
            };
            std::vector<float> heights;
            long long visibleTop=0;
            for(int y=0;y<g->height;++y)for(int x=0;x<g->width;++x){
                auto c=g->cubes[x][y];if(!c)continue;
                int topTexture=texIndex(c->tileUp);
                if(topTexture>=0){
                    auto name=g->textures[topTexture]->file;
                    auto slash=name.find_last_of("/\\");
                    auto leaf=name.substr(slash==std::string::npos?0:slash+1);
                    std::transform(leaf.begin(),leaf.end(),leaf.begin(),[](char c){return c>='A'&&c<='Z'?char(c+32):c;});
                    const auto color=g->tiles[c->tileUp]->color;
                    if(leaf!="black.bmp"&&leaf!="backside.bmp"&&!leaf.empty()&&(color.r>5||color.g>5||color.b>5))++visibleTop;
                }
                if(sourceFloor[std::size_t(y)*g->width+x]){
                    add(c->tileUp,floors);
                    observe(c->tileUp,hro_surface::edge(sourceFloor,g->width,g->height,x,y)?hro_surface::FloorEdge:hro_surface::Floor);
                }
                else {
                    add(c->tileUp,rocks);
                    bool foot=false;
                    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
                        if(x+dx>=0&&y+dy>=0&&x+dx<g->width&&y+dy<g->height&&
                            sourceFloor[std::size_t(y+dy)*g->width+x+dx])foot=true;
                    observe(c->tileUp,foot?hro_surface::RockFoot:hro_surface::RockSlope);
                    int t=texIndex(c->tileUp);
                    if(t>=0&&rocks[t]>0){
                        auto& m=materialStats[t];++m.blocked;
                        float slope=(std::max)({std::abs(c->h1-c->h2),std::abs(c->h1-c->h3),
                            std::abs(c->h2-c->h4),std::abs(c->h3-c->h4)});
                        if(std::isfinite(slope)&&slope>=5){
                            ++m.steep;
                            if(x+1<g->width&&g->cubes[x+1][y]&&texIndex(g->cubes[x+1][y]->tileUp)==t)++m.continuous;
                            if(y+1<g->height&&g->cubes[x][y+1]&&texIndex(g->cubes[x][y+1]->tileUp)==t)++m.continuous;
                        }
                    }
                }
                add(c->tileSide,walls);add(c->tileFront,walls);
                if(c->tileSide>=0&&x+1<g->width&&g->cubes[x+1][y]){
                    auto n=g->cubes[x+1][y];
                    float d=(std::abs(c->h2-n->h1)+std::abs(c->h4-n->h3))*0.5f;
                    if(std::isfinite(d)&&d>0.01f){
                        ++s.sourceWallFaces;
                        observe(c->tileSide,hro_surface::wallRole(true,c->h2,c->h4,n->h1,n->h3));
                        if(d>=10&&d<=100)heights.push_back(d);
                    }
                }
                if(c->tileFront>=0&&y+1<g->height&&g->cubes[x][y+1]){
                    auto n=g->cubes[x][y+1];
                    float d=(std::abs(c->h3-n->h1)+std::abs(c->h4-n->h2))*0.5f;
                    if(std::isfinite(d)&&d>0.01f){
                        ++s.sourceWallFaces;
                        observe(c->tileFront,hro_surface::wallRole(false,c->h3,c->h4,n->h1,n->h2));
                        if(d>=10&&d<=100)heights.push_back(d);
                    }
                }
            }
            s.surfaces.finalize();
            auto pick=[&](const std::vector<int>& v){
                auto i=std::max_element(v.begin(),v.end());
                return i!=v.end()&&*i>0?g->textures[std::size_t(i-v.begin())]->file:std::string{};
            };
            s.floorTex=pick(floors);s.wallTex=pick(walls);
            if(s.wallTex.empty())s.wallTex=s.floorTex;
            auto palette=[&](std::vector<int> weights,std::vector<std::string>& dst){
                for(int i=0;i<8;++i){
                    auto it=std::max_element(weights.begin(),weights.end());
                    if(it==weights.end()||*it<=0)break;
                    dst.push_back(g->textures[std::size_t(it-weights.begin())]->file);*it=0;
                }
            };
            palette(floors,s.floors);palette(walls,s.walls);palette(rocks,s.rocks);
            int rock=hro_style::rockMaterial(materialStats);
            if(rock>=0){
                s.rockTex=g->textures[rock]->file;
                for(int i=0;i<int(materialStats.size());++i)if(i!=rock&&g->textures[i]&&
                    hro_style::rockSecondary(materialStats[i],materialStats[rock])&&
                    g->textures[i]->file.size()<40)s.rockAlternatives.push_back(g->textures[i]->file);
            }
            else if(!s.rocks.empty())s.rockTex=s.rocks.front();
            {
                s.mixMaterials=s.floors.size()>1||s.walls.size()>1||s.rocks.size()>1;
                s.referenceVisual=int(visibleTop*100/(std::max)(1,g->width*g->height));
                s.family=hro_plan::inferFamily(s.referenceVisual,rock>=0,hro_plan::densityPercent(s.reference));
                s.rockBanks=s.family!=hro_plan::Family::Architecture&&!s.rocks.empty()&&
                    s.referenceVisual-hro_plan::densityPercent(s.reference)>=10;
                if(s.family==hro_plan::Family::Outdoor){
                    s.rockBanks=rock>=0;s.cliffFinishes=rock>=0;s.relief=16;s.bankRise=40;
                }
            }
            if(s.family==hro_plan::Family::Outdoor){
                s.novelty=55; // initial suggestion only, never relax a chosen threshold
                if(s.scene.urbanEvidence>=8&&s.scene.urbanEvidence>s.scene.treeEvidence/2){
                    s.purpose=hro_semantic::Purpose::Urban;s.relief=0;s.rockBanks=false;
                }
            }else if(s.family==hro_plan::Family::Cavern&&s.scene.railObjects>=8)s.purpose=hro_semantic::Purpose::Mine;
            int liquidCount=20;
            for(int i=0;i<int(rocks.size());++i)if(rocks[i]>liquidCount&&g->textures[i]){
                auto f=g->textures[i]->file;
                if(hro_semantic::lavaName(f)||hro_semantic::waterName(f)){
                    s.liquidTex=f;liquidCount=rocks[i];
                    if(hro_semantic::lavaName(f))s.biome=hro_semantic::Biome::Volcanic;
                }
            }
            if(!heights.empty()){
                auto mid=heights.begin()+heights.size()/2;
                std::nth_element(heights.begin(),mid,heights.end());s.wallHeight=int(*mid);
            }
        }
    }
    if(editor->activeMapView){
        s.active=std::make_unique<State::ActiveStyle>();
        auto& a=*s.active;a.scene=s.scene;a.surfaces=s.surfaces;a.floors=s.floors;a.walls=s.walls;a.rocks=s.rocks;
        a.alternatives=s.rockAlternatives;a.floorTex=s.floorTex;a.wallTex=s.wallTex;a.rockTex=s.rockTex;a.blackTex=s.blackTex;
        a.family=s.family;a.purpose=s.purpose;a.biome=s.biome;a.liquidTex=s.liquidTex;a.rockBanks=s.rockBanks;a.cliffFinishes=s.cliffFinishes;a.hasEnvironment=s.hasEnvironment;
        a.sourceWallFaces=s.sourceWallFaces;a.wallHeight=s.wallHeight;a.relief=s.relief;a.bankRise=s.bankRise;
    }
}
inline void acceptRaster(State& s,hro_plan::Raster raster){
    s.raster=std::move(raster);s.dirty=true;s.message.clear();
    // Suggest light-floor interpretation for predominantly bright artwork.
    // Technical and illustrated modes remain explicit user choices.
    s.mode=int(hro_plan::suggestedMode(s.raster));
    s.threshold=s.mode==1?150:90;
    if(s.mode==int(hro_plan::Mode::Technical)&&s.raster.w%2==0&&s.raster.h%2==0&&s.raster.w<=1024&&s.raster.h<=1024){
        s.w=s.raster.w/2;s.h=s.raster.h/2;
    }
}
inline void load(State& s){
    // Never leave a previous valid raster available after a failed reload.
    s.raster={};s.plan={};s.stats={};s.dirty=false;
    const auto input=hro_minimap_path::cleanInput(s.path);
    if(input.empty())throw std::runtime_error(tr("Select an image first.","Selecciona primero una imagen."));
    auto path=hro_minimap_path::fromUtf8(input);
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)throw std::runtime_error(tr("Cannot open image.","No se puede abrir la imagen."));
    auto len=in.tellg();
    if(len<=0)throw std::runtime_error(tr("Image file is empty or unreadable.","El archivo de imagen esta vacio o no se puede leer."));
    if(len>32*1024*1024)throw std::runtime_error(tr("Image file exceeds 32 MB.","El archivo supera los 32 MB."));
    std::vector<unsigned char> bytes(static_cast<std::size_t>(len));
    in.seekg(0);in.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
    if(!in)throw std::runtime_error(tr("Image read failed.","Error de lectura de la imagen."));
    int w=0,h=0,c=0;
    if(hro_plan_webp::isWebp(bytes)){
        using hro_plan_webp::Status;
        hro_plan::Raster raster;
        const auto status=hro_plan_webp::decode(bytes,raster,w,h);
        if(status==Status::Dimensions)
            throw std::runtime_error(std::string(tr("Invalid dimensions (maximum 4096 per side): ",
                "Dimensiones no admitidas (maximo 4096 por lado): "))+std::to_string(w)+" x "+std::to_string(h));
        if(status==Status::Animated)
            throw std::runtime_error(tr("Animated WebP is not supported. Use a static image.",
                "WebP animado no admitido. Usa una imagen estatica."));
        if(status!=Status::Ok)
            throw std::runtime_error(tr("WebP could not be decoded. File may be damaged.",
                "No se pudo decodificar WebP. El archivo puede estar danado."));
        acceptRaster(s,std::move(raster));return;
    }
    if(!stbi_info_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c))
        throw std::runtime_error(tr("Unsupported or damaged image. Use BMP, PNG, JPG or WebP.",
            "Formato no admitido o imagen danada. Usa BMP, PNG, JPG o WebP."));
    if(w<1||h<1||w>4096||h>4096)
        throw std::runtime_error(std::string(tr("Invalid dimensions (maximum 4096 per side): ",
            "Dimensiones no admitidas (maximo 4096 por lado): "))+std::to_string(w)+" x "+std::to_string(h));
    std::unique_ptr<unsigned char,decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(bytes.data(),int(bytes.size()),&w,&h,&c,4),stbi_image_free);
    if(!pixels)throw std::runtime_error(tr("Image could not be decoded.","No se pudo decodificar la imagen."));
    hro_plan::Raster raster{w,h,std::vector<hro_minimap::RGB>(std::size_t(w)*h)};
    for(std::size_t i=0;i<raster.pixels.size();++i){
        auto p=pixels.get()+i*4;
        raster.pixels[i]=p[3]<128?hro_minimap::RGB{255,0,255}:hro_minimap::RGB{p[0],p[1],p[2]};
    }
    acceptRaster(s,std::move(raster));
}
inline void rebuild(State& s){
    const int minSize=isFree(s)?32:4;
    s.w=(std::max)(minSize,(std::min)(512,s.w));s.h=(std::max)(minSize,(std::min)(512,s.h));
    if(!isFree(s)&&!hro_plan::valid(s.raster)){s.plan={};s.stats={};s.dirty=false;return;}
    s.adaptedCells=0;
    auto planningStart=std::chrono::steady_clock::now();
    if(isFree(s))s.plan=hro_unified::freePlan(layoutReference(s),s.w,s.h,unsigned(s.seed),s.rooms,s.passage,s.novelty,s.organic,s.family,s.coverage,s.purpose,s.biome,!s.liquidTex.empty());
    else{
        s.plan=hro_unified::interpret(s.raster,s.w,s.h,static_cast<hro_plan::Mode>(s.mode),s.threshold,s.samples);
        // Adaptive repair is deliberately limited to the explicit button.
        // Exact always starts from the interpreted raster without repair.
    }
    s.stats=hro_plan::scan(s.plan.gat);s.dirty=false;
    s.planningMillis=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-planningStart).count();
    if(s.rockBanks&&s.stats.regions==1){
        try{
            hro_hybrid::Bytes mask(std::size_t(s.w)*s.h);
            for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x)
                mask[std::size_t(y)*s.w+x]=hro_plan::floor(s.plan.gat,x,y)||hro_unified::protectedRole(s.plan,x,y)>=0;
            hro_hybrid::scheduleBanks(std::move(mask),s.w,s.h,s.bankWidth);
        }catch(...){/* Native path remains available. */}
    }
}
inline void loadTextures(State& s){
    s.textures.clear();
    for(auto f:util::FileIO::listAllFiles()){
        std::replace(f.begin(),f.end(),'/','\\');
        std::string lower=f;std::transform(lower.begin(),lower.end(),lower.begin(),[](char c){return c>='A'&&c<='Z'?char(c+32):c;});
        const std::string prefix="data\\texture\\";
        if(lower.compare(0,prefix.size(),prefix)!=0)continue;
        auto dot=lower.find_last_of('.');
        if(dot==std::string::npos)continue;
        auto ext=lower.substr(dot);
        if(ext!=".bmp"&&ext!=".tga"&&ext!=".png"&&ext!=".jpg")continue;
        auto name=f.substr(prefix.size());if(name.size()>=40)continue;
        s.textures.push_back(name);
    }
    std::sort(s.textures.begin(),s.textures.end());
    s.textures.erase(std::unique(s.textures.begin(),s.textures.end()),s.textures.end());
}
inline void textureCombo(State& s,const char* label,std::string& value){
    auto display=util::iso_8859_1_to_utf8(value);
    if(ImGui::BeginCombo(label,value.empty()?tr("Select texture","Seleccionar textura"):display.c_str())){
        int shown=0;
        for(const auto& f:s.textures){
            auto text=util::iso_8859_1_to_utf8(f);
            if(s.filter[0]&&text.find(s.filter)==std::string::npos)continue;
            if(ImGui::Selectable(text.c_str(),f==value))value=f;
            if(++shown>=250)break;
        }
        ImGui::EndCombo();
    }
}
inline std::uint64_t modelFingerprint(const std::string& file){
    if(!hro_knowledge::asset(file,true))return 0;
    auto local=util::utf8_to_iso_8859_1(file);
    if(!hro_knowledge::asset(local,true))return 0;
    const auto path="data\\model\\"+local;
    if(!util::FileIO::exists(path))return 0;
    std::unique_ptr<std::istream> in(util::FileIO::open(path));
    return in?hro_knowledge::fingerprint(*in):0;
}
inline void selectManual(State& s){
    s.styleChoice=0;s.styleLabel.clear();s.liquidTex.clear();s.knowledgeSelected.clear();s.scene={};s.surfaces={};s.floors.clear();s.walls.clear();s.rocks.clear();
    s.rockAlternatives.clear();s.floorTex.clear();s.wallTex.clear();s.rockTex.clear();s.blackTex.clear();
    s.hasEnvironment=false;s.localLights=false;s.sourceWallFaces=0;s.linearSample=-1;s.mixMaterials=false;if(isFree(s))s.dirty=true;
}
inline void selectActive(State& s){
    if(!s.active)return;
    const auto& a=*s.active;s.styleChoice=1;s.styleLabel=s.referenceName;s.knowledgeSelected.clear();
    s.scene=a.scene;s.surfaces=a.surfaces;s.floors=a.floors;s.walls=a.walls;s.rocks=a.rocks;s.rockAlternatives=a.alternatives;
    s.floorTex=a.floorTex;s.wallTex=a.wallTex;s.rockTex=a.rockTex;s.blackTex=a.blackTex;
    s.family=a.family;s.purpose=a.purpose;s.biome=a.biome;s.liquidTex=a.liquidTex;s.rockBanks=a.rockBanks;s.cliffFinishes=a.cliffFinishes;s.sourceWallFaces=a.sourceWallFaces;
    s.wallHeight=a.wallHeight;s.relief=a.relief;s.bankRise=a.bankRise;s.hasEnvironment=a.hasEnvironment;
    s.localLights=!s.scene.lights.empty();s.linearSample=s.scene.suggestedLinear;
    s.mixMaterials=s.floors.size()>1||s.walls.size()>1||s.rocks.size()>1;
    if(isFree(s))s.dirty=true;
}
inline void saveKnowledge(State& s){
    if(s.styleChoice!=1||!s.active)throw std::runtime_error(tr("Select an open reference first.","Selecciona primero el mapa abierto como estilo."));
    hro_knowledge::Record r;r.name=s.knowledgeName;r.family=s.family;r.floors=s.floors;r.walls=s.walls;r.rocks=s.rocks;
    r.purpose=s.purpose;r.biome=s.biome;r.liquid=s.liquidTex;
    r.surfaces=s.surfaces;r.sourceFloor=s.scene.sourceFloor;r.sourceModels=s.scene.sourceModels;
    auto first=[](std::vector<std::string>& p,const std::string& value){
        if(!hro_knowledge::asset(value)||!util::FileIO::exists("data\\texture\\"+value))return;
        p.erase(std::remove(p.begin(),p.end(),value),p.end());p.insert(p.begin(),value);
    };
    first(r.floors,s.floorTex);first(r.walls,s.wallTex);first(r.rocks,s.rockTex);
    std::map<std::string,std::uint64_t> checked;
    std::map<std::string,int> perModel;
    std::vector<std::pair<const hro_scene::ModelSample*,bool>> observations;
    for(const auto& m:s.scene.parcelModels)observations.emplace_back(&m,true);
    for(const auto& m:s.scene.models)observations.emplace_back(&m,false);
    int parcels=0;
    for(auto observation:observations){
        if(r.models.size()>=hro_knowledge::MaxModels)break;
        const auto& sample=*observation.first;
        bool parcel=observation.second;
        if(parcel&&parcels>=32)continue;
        try{
            const auto& object=sample.components.at(0);const auto& model=sample.components.at(1);
            hro_knowledge::Model m;m.file=model.at("fileName").get<std::string>();
            if((!parcel&&sample.role)||hro_style::trackName(m.file)||hro_style::junctionName(m.file)||!hro_knowledge::asset(m.file,true))continue;
            if(perModel[m.file]>=4)continue;
            if(checked.size()>=hro_knowledge::MaxModels&&checked.find(m.file)==checked.end())continue;
            auto it=checked.find(m.file);
            if(it==checked.end())it=checked.emplace(m.file,modelFingerprint(m.file)).first;
            m.fingerprint=it->second;if(!m.fingerprint)continue;
            auto rotation=object.at("rotation").get<glm::vec3>(),scale=object.at("scale").get<glm::vec3>();
            m.rotation={rotation.x,rotation.y,rotation.z};m.scale={scale.x,scale.y,scale.z};
            m.halfX=sample.halfX;m.halfY=sample.halfY;m.offsetX=sample.offsetX;m.offsetY=sample.offsetY;
            m.bottomOffset=sample.bottomOffset;m.walkable=sample.walkable;m.context=sample.context;m.siteRole=parcel?sample.role:0;
            if(hro_knowledge::validModel(m)){++perModel[m.file];parcels+=parcel;r.models.push_back(std::move(m));}
        }catch(...){/* A bad sample cannot invalidate a material profile. */}
    }
    hro_knowledge::saveNew(knowledgeDirectory(),r);
    s.knowledgeNames=hro_knowledge::names(knowledgeDirectory());
    s.message="Perfil guardado: "+r.name+"; modelos verificados: "+std::to_string(r.models.size());
}
inline void selectKnowledge(State& s,const std::string& name){
    if(!hro_knowledge::identifier(name))hro_knowledge::fail();
    auto r=hro_knowledge::load(knowledgeDirectory()/(name+".hrok"));
    if(r.name!=name)hro_knowledge::fail();
    auto available=[](const std::string& f){return hro_knowledge::asset(f)&&util::FileIO::exists("data\\texture\\"+f);};
    auto filter=[&](std::vector<std::string>& p){p.erase(std::remove_if(p.begin(),p.end(),[&](const auto& f){return !available(f);}),p.end());};
    filter(r.floors);filter(r.walls);filter(r.rocks);
    if(r.floors.empty())throw std::runtime_error(tr("No saved floor textures are available in the mounted resources.","No hay texturas de suelo del perfil en los recursos cargados."));
    hro_scene::Reference scene;scene.sourceFloor=r.sourceFloor;scene.sourceModels=r.sourceModels;
    std::map<std::string,std::uint64_t> checked;
    for(const auto& m:r.models)try{
        auto it=checked.find(m.file);
        if(it==checked.end())it=checked.emplace(m.file,modelFingerprint(m.file)).first;
        if(!it->second||it->second!=m.fingerprint||hro_style::railRole(m.file)||hro_style::trackName(m.file)||hro_style::junctionName(m.file))continue;
        RswObject object;object.rotation=glm::vec3(m.rotation[0],m.rotation[1],m.rotation[2]);
        object.scale=glm::vec3(m.scale[0],m.scale[1],m.scale[2]);
        RswModel model(m.file);model.gatCollision=!m.walkable;model.gatType=-1;
        nlohmann::json o=object,j=model;o["type"]="rswobject";j["type"]="rswmodel";
        auto& library=m.siteRole?scene.parcelModels:scene.models;
        library.push_back({nlohmann::json::array({o,j}),m.file,m.halfX,m.halfY,m.offsetX,m.offsetY,
            m.bottomOffset,m.walkable,m.siteRole,0,0,0,m.context,false});
    }catch(...){/* Missing or changed assets are never blindly restored. */}
    selectManual(s);s.styleChoice=2;s.styleLabel=name;s.knowledgeSelected=name;s.family=r.family;s.purpose=r.purpose;s.biome=r.biome;if(available(r.liquid))s.liquidTex=r.liquid;
    s.scene=std::move(scene);s.surfaces=std::move(r.surfaces);s.floors=std::move(r.floors);s.walls=std::move(r.walls);s.rocks=std::move(r.rocks);
    s.floorTex=s.floors.front();s.wallTex=s.walls.empty()?s.floorTex:s.walls.front();
    if(!s.rocks.empty())s.rockTex=s.rocks.front();
    s.rockBanks=s.family!=hro_plan::Family::Architecture&&!s.rocks.empty();
    if(s.purpose==hro_semantic::Purpose::Urban){s.rockBanks=false;s.relief=0;}
    s.mixMaterials=s.floors.size()>1||s.walls.size()>1||s.rocks.size()>1;
    s.message="Perfil local: "+name+"; modelos disponibles/verificados: "+std::to_string(s.scene.models.size()+s.scene.parcelModels.size())+"/"+std::to_string(r.models.size());
    if(isFree(s))s.dirty=true;
}
inline int tile(Gnd* g,short texture,const hro_surface::Finish& f={}){
    auto t=new Gnd::Tile();t->textureIndex=texture;t->lightmapIndex=0;
    t->v1={f.uv[0],f.uv[1]};t->v2={f.uv[2],f.uv[3]};t->v3={f.uv[4],f.uv[5]};t->v4={f.uv[6],f.uv[7]};
    t->color=glm::ivec4(f.color[0],f.color[1],f.color[2],255);
    g->tiles.push_back(t);return int(g->tiles.size())-1;
}
inline void create(BrowEdit* editor,State& s){
    const auto start=std::chrono::steady_clock::now();
    std::string name=s.name;
    if(name.empty()||name.size()>24||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
        throw std::runtime_error(tr("Use 1-24 letters, numbers or underscores.","Usa 1-24 letras, numeros o guiones bajos."));
    s.stats=hro_plan::scan(s.plan.gat);
    if(hro_minimap::valid(layoutReference(s))&&hro_plan::layoutDifference(layoutReference(s),s.plan.gat)<s.novelty)
        throw std::runtime_error(tr("Layout too similar; change seed.","Distribucion demasiado similar; cambia la semilla."));
    if(hro_minimap::valid(layoutReference(s))&&
        std::abs(hro_plan::densityPercent(layoutReference(s))-hro_plan::densityPercent(s.plan.gat))>hro_plan::coverageTolerance(s.family,s.organic))
        throw std::runtime_error(tr("Walkable coverage differs too much; adjust profile or seed.","La superficie transitable difiere demasiado; ajusta perfil o semilla."));
    if(s.stats.cells<1||(!s.allowIslands&&s.stats.regions!=1)||s.plan.unknown)throw std::runtime_error(tr("The plan must have walkable cells, allowed regions and no unknown colors.","El plano debe tener celdas transitables, regiones permitidas y ningun color desconocido."));
    if(s.floorTex.empty()||s.wallTex.empty()||!util::FileIO::exists("data\\texture\\"+s.floorTex)||!util::FileIO::exists("data\\texture\\"+s.wallTex))
        throw std::runtime_error(tr("Select two available game textures.","Selecciona dos texturas disponibles del juego."));
    const std::string root="data\\"+name;
    for(auto ext:{".rsw",".gnd",".gat"})if(util::FileIO::exists(root+ext)||std::filesystem::exists(root+ext))
        throw std::runtime_error(tr("Map already exists. Choose a new name.","El mapa existe. Elige otro nombre."));
    for(auto m:editor->maps)if(m&&m->name==root+".rsw")throw std::runtime_error("Map is already open.");
    auto map=std::make_unique<Map>(root+".rsw",s.w,s.h,editor);
    auto g=map->rootNode->getComponent<Gnd>();auto gat=map->rootNode->getComponent<Gat>();
    if(s.hasEnvironment&&s.useMaterials){
        auto rsw=map->rootNode->getComponent<Rsw>();rsw->light=s.referenceLight;rsw->fog=s.referenceFog;
    }
    // Reuse material names and environmental parameters, not source geometry.
    // Local props and lamps are placed independently after geometry generation.
    auto addTexture=[&](const std::string& f){
        for(int i=0;i<int(g->textures.size());++i)if(g->textures[i]->file==f)return i;
        g->textures.push_back(new Gnd::Texture("",f));return int(g->textures.size())-1;
    };
    std::vector<int> floorIds{addTexture(s.floorTex)},wallIds{addTexture(s.wallTex)};
    auto append=[&](const std::vector<std::string>& palette,std::vector<int>& ids){
        for(auto& f:palette)if(util::FileIO::exists("data\\texture\\"+f)){
            int id=addTexture(f);if(std::find(ids.begin(),ids.end(),id)==ids.end())ids.push_back(id);
        }
    };
    int black=-1;
    if(s.useMaterials){
        if(s.mixMaterials){if(hro_semantic::resolve(s.purpose,s.family)!=hro_semantic::Purpose::Urban)append(s.floors,floorIds);append(s.walls,wallIds);}
        if(!s.blackTex.empty()&&util::FileIO::exists("data\\texture\\"+s.blackTex))black=addTexture(s.blackTex);
    }
    if(black<0&&util::FileIO::exists("data\\texture\\black.bmp"))black=addTexture("black.bmp");
    hro_surface::Finish darkFinish{};darkFinish.color={0,0,0};
    std::vector<int> blockedIds=floorIds;
    if(s.family==hro_plan::Family::Outdoor&&s.useMaterials){
        std::vector<int> observed;append(s.rocks,observed);if(!observed.empty())blockedIds=std::move(observed);
    }
    std::vector<int> protectedIds=blockedIds;
    if(!s.protectedTex.empty()&&util::FileIO::exists("data\\texture\\"+s.protectedTex))protectedIds={addTexture(s.protectedTex)};
    std::vector<int> liquidIds=protectedIds;
    bool hasLiquid=!s.liquidTex.empty()&&util::FileIO::exists("data\\texture\\"+s.liquidTex);
    if(hasLiquid)liquidIds={addTexture(s.liquidTex)};
    auto oldMaterial=[&](const std::vector<int>& ids,int x,int y){
        unsigned hash=unsigned(x/4)*73856093u ^ unsigned(y/4)*19349663u ^ unsigned(s.seed);
        hash^=hash>>16;hash*=0x7feb352du;hash^=hash>>15;
        if(ids.size()<2||hash%100<75)return ids[0];
        return ids[1+(hash/100)%(ids.size()-1)];
    };
    const auto& guide=layoutReference(s);
    int minimum=hro_minimap::valid(guide)?(std::max)(0,hro_plan::densityPercent(guide)-hro_plan::coverageTolerance(s.family,s.organic)):0;
    auto structures=hro_scene::prepare(s.scene,s.plan.gat,s.w,s.h,unsigned(s.seed),
        float(s.relief),s.decorationDensity,
        s.linearModels?s.linearSample:-1,s.assemblies,
        minimum,s.novelty,guide,s.layoutMode,s.decorate?&s.plan:nullptr);
    auto floor=[&](int x,int y){return hro_plan::floor(s.plan.gat,x,y);};
    bool outdoor=s.family==hro_plan::Family::Outdoor;
    bool banksEnabled=s.rockBanks;
    std::vector<int> rockIds;
    if(banksEnabled){
        if(!s.rockTex.empty()&&util::FileIO::exists("data\\texture\\"+s.rockTex))
            rockIds.push_back(addTexture(s.rockTex));
        else rockIds.push_back(wallIds.front());
        if(s.useMaterials&&s.mixMaterials)append(s.rockAlternatives,rockIds);
    }
    if(rockIds.empty())rockIds=wallIds;
    std::vector<unsigned char> floorMask(std::size_t(s.w)*s.h,0);
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x)floorMask[std::size_t(y)*s.w+x]=floor(x,y);
    // Expand only the visible relief, never the walkability mask.
    auto reliefMask=floorMask;
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x)if(hro_unified::protectedRole(s.plan,x,y)>=0)reliefMask[std::size_t(y)*s.w+x]=1;
    auto bankResult=hro_hybrid::takeBanks(reliefMask,s.w,s.h,s.bankWidth);
    auto& banks=bankResult.banks;
    std::vector<unsigned char> rockMask(floorMask.size(),0);
    const bool finishes=s.useMaterials&&s.learnedFinishes;
    const bool cliffs=banksEnabled&&s.cliffFinishes;
    int learnedTiles=0,atlasTiles=0,wallFaces=0,rockFaces=0;
    std::set<int> usedRock;
    auto finishTile=[&](const std::vector<int>& ids,hro_surface::Role role,int x,int y,bool rock){
        int id=ids.front();
        if(finishes){
            std::vector<std::string> names;
            for(int i:ids)names.push_back(g->textures[i]->file);
            id=ids[s.surfaces.choose(names,role,x,y,unsigned(s.seed))];
        }else id=oldMaterial(ids,x,y);
        auto f=finishes?s.surfaces.finish(g->textures[id]->file,role,x,y):hro_surface::Finish{};
        // Fallback vertical mapping must face the physical high edge.
        if(!finishes&&(role==hro_surface::SideLow||role==hro_surface::FrontLow))
            f.uv=hro_surface::flipVertical(f.uv);
        learnedTiles+=f.learned;atlasTiles+=f.atlas;
        if(rock){usedRock.insert(id);++rockFaces;}
        return tile(g,short(id),f);
    };
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
        auto c=g->cubes[x][y];bool f=floor(x,y);
        int semanticRole=hro_unified::protectedRole(s.plan,x,y);
        bool protectedSurface=semanticRole>=0;
        bool rocky=banksEnabled&&!f&&!protectedSurface&&banks.visible(x,y);
        rockMask[std::size_t(y)*s.w+x]=rocky;
        auto z=cliffs?hro_surface::cliff(banks,x,y,unsigned(s.seed),float(s.relief),float(s.bankRise),float(s.wallHeight)):
            banksEnabled?banks.cell(x,y,unsigned(s.seed),float(s.relief),float(s.bankRise)):
            hro_relief::cell(x,y,unsigned(s.seed),float(s.relief),(f||outdoor||protectedSurface)?0.0f:-float(s.wallHeight));
        z=structures.pads.apply(x,y,z);
        if(semanticRole==hro_plan::Water&&hasLiquid)z={float(s.relief+12),float(s.relief+12),float(s.relief+12),float(s.relief+12)}; // static liquid surface
        c->h1=z[0];c->h2=z[1];c->h3=z[2];c->h4=z[3];
        auto floorRole=hro_surface::edge(floorMask,s.w,s.h,x,y)?hro_surface::FloorEdge:hro_surface::Floor;
        auto rockRole=hro_surface::nearDistance(banks,x,y)==0?hro_surface::RockFoot:hro_surface::RockSlope;
        c->tileUp=f?finishTile(floorIds,floorRole,x,y,false):rocky?finishTile(rockIds,rockRole,x,y,true):
            protectedSurface?finishTile(semanticRole==hro_plan::Water?liquidIds:protectedIds,hro_surface::Floor,x,y,false):outdoor?finishTile(blockedIds,hro_surface::RockSlope,x,y,false):
            (black>=0?tile(g,short(black)):tile(g,short(floorIds.front()),darkFinish));
        c->tileSide=c->tileFront=-1;
        c->calcNormal();
    }
    // Assign vertical faces after both adjacent cubes have their final
    // heights, including platform corrections. No degenerate walls.
    const auto& cliffIds=outdoor&&banksEnabled?rockIds:s.sourceWallFaces>0?wallIds:rockIds;
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
        auto c=g->cubes[x][y];
        if(x+1<s.w){
            auto n=g->cubes[x+1][y];
            if(hro_surface::seam(c->h2,c->h4,n->h1,n->h3)){
                auto role=hro_surface::wallRole(true,c->h2,c->h4,n->h1,n->h3);
                c->tileSide=finishTile(banksEnabled?cliffIds:wallIds,role,x,y,false);++wallFaces;
            }
        }
        if(y+1<s.h){
            auto n=g->cubes[x][y+1];
            if(hro_surface::seam(c->h3,c->h4,n->h1,n->h2)){
                auto role=hro_surface::wallRole(false,c->h3,c->h4,n->h1,n->h2);
                c->tileFront=finishTile(banksEnabled?cliffIds:wallIds,role,x,y,false);++wallFaces;
            }
        }
    }
    for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x){
        auto c=gat->cubes[x][y];c->gatType=s.plan.gat.types[std::size_t(y)*gat->width+x];
        auto ground=g->cubes[x/2][y/2];
        auto z=hro_relief::subcell({ground->h1,ground->h2,ground->h3,ground->h4},x%2,y%2);
        c->h1=z[0];c->h2=z[1];c->h3=z[2];c->h4=z[3];c->calcNormal();
    }
    {
        auto result=hro_scene::apply(map.get(),s.scene,s.plan.gat,unsigned(s.seed),s.decorationDensity,s.decorate,s.localLights,minimum,s.novelty,guide,s.brightness/100.0f,rockMask,s.linearModels?s.linearSample:-1,s.assemblies,structures,s.ambientSounds,s.learnedFinishes);
        s.report=std::string(tr("Layout mode: ","Modo: "))+(isFree(s)?tr("Free","Libre"):hro_unified::preserveMask(s.layoutMode)?tr("Exact","Exacto"):tr("Adaptive","Adaptativo"))+"\n"+
            tr("Style: ","Estilo: ")+(s.styleLabel.empty()?tr("Manual","Manual"):s.styleLabel)+"\n"+
            tr("Spatial profile: ","Perfil espacial: ")+(s.family==hro_plan::Family::Outdoor?tr("Outdoor","Exterior"):s.family==hro_plan::Family::Architecture?tr("Architecture","Arquitectonico"):tr("Cavern","Cueva"))+"\n"+
            tr("Rail-named source objects: ","Objetos ferroviarios en origen: ")+std::to_string(s.scene.railObjects)+"\n"+
            tr("Eligible linear variants: ","Variantes lineales aptas: ")+std::to_string(s.scene.linear.size())+"\n"+
            tr("Junction scenes learned / placed / models: ","Conexiones aprendidas / colocadas / modelos: ")+std::to_string(s.scene.junctions.size())+" / "+std::to_string(result.junctions)+" / "+std::to_string(result.junctionPieces)+"\n"+
            tr("Straight strips / pieces: ","Tramos rectos / piezas: ")+std::to_string(result.linear)+" / "+std::to_string(result.railPieces)+"\n"+
            tr("Rail variants tested / longest run: ","Variantes probadas / tramo maximo: ")+std::to_string(result.railVariants)+" / "+std::to_string(result.longestRail)+"\n"+
            tr("Measured rail meshes / verified variants / corrected pitch: ","Mallas ferroviarias medidas / variantes verificadas / pasos corregidos: ")+std::to_string(s.scene.measuredRails)+" / "+std::to_string(s.scene.verifiedVariants)+" / "+std::to_string(s.scene.adjustedPitch)+"\n"+
            tr("Neighbour / fallback rail variants: ","Variantes por vecinos / recuperadas: ")+std::to_string(s.scene.neighbourVariants)+" / "+std::to_string(s.scene.fallbackVariants)+"\n"+
            tr("Compacted rail variants / pieces: ","Variantes / piezas con paso ajustado: ")+std::to_string(s.scene.compactVariants)+" / "+std::to_string(result.compactPieces)+"\n"+
            tr("Verified / fallback rail pieces: ","Piezas verificadas / recuperadas: ")+std::to_string(result.verifiedPieces)+" / "+std::to_string(result.fallbackPieces)+"\n"+
            tr("Longest run before terrain: ","Tramo maximo antes del relieve: ")+std::to_string(structures.maxBeforeRelief)+"\n"+
            tr("Reserved rail / assembly pads: ","Plataformas reservadas vias / conjuntos: ")+std::to_string(structures.rails.size())+" / "+std::to_string(structures.groups.size())+"\n"+
            tr("Rejected checks space / relief / collision: ","Comprobaciones rechazadas espacio / relieve / colision: ")+std::to_string(structures.spaceReject)+" / "+std::to_string(structures.padReject)+" / "+std::to_string(structures.reserveReject)+"\n"+
            tr("Recognized source carts / supports: ","Vagonetas / soportes reconocidos en origen: ")+std::to_string(s.scene.sourceCarts)+" / "+std::to_string(s.scene.sourceSupports)+"\n"+
            tr("Eligible carts / supports: ","Vagonetas / soportes aptos: ")+std::to_string(s.scene.eligibleCarts)+" / "+std::to_string(s.scene.eligibleSupports)+"\n"+
            tr("Nearby source pair checks: ","Pares cercanos comprobados en origen: ")+std::to_string(s.scene.nearAttachments)+"\n"+
            tr("Rail accessory mesh samples / height rejects / blocking associations: ","Muestras de accesorios / rechazos altura origen / asociaciones bloqueantes: ")+std::to_string(s.scene.attachmentModels.size())+" / "+std::to_string(s.scene.attachmentHeightReject)+" / "+std::to_string(s.scene.attachmentBlocked)+"\n"+
            tr("Attachment placement rejects space / ground / collision: ","Rechazos accesorios espacio / suelo / colision: ")+std::to_string(result.attachmentSpaceReject)+" / "+std::to_string(result.attachmentGroundReject)+" / "+std::to_string(result.attachmentCollisionReject)+"\n"+
            tr("Learned rail associations: ","Asociaciones ferroviarias aprendidas: ")+std::to_string(result.learnedAttachments)+"\n"+
            tr("Rail carts / supports: ","Vagonetas / soportes asociados: ")+std::to_string(result.railCarts)+" / "+std::to_string(result.railSupports)+"\n"+
            tr("Assemblies placed / detected: ","Conjuntos colocados / detectados: ")+std::to_string(result.groups)+" / "+std::to_string(s.scene.groups.size())+"\n"+
            tr("Large assemblies placed (12+ models): ","Conjuntos grandes colocados (12+ modelos): ")+std::to_string(result.largeGroups)+"\n"+
            tr("Rock materials used: ","Materiales de roca utilizados: ")+std::to_string(usedRock.size())+"\n"+
            tr("Source wall faces / new walls: ","Caras de pared origen / nuevas: ")+std::to_string(s.sourceWallFaces)+" / "+std::to_string(wallFaces)+"\n"+
            tr("Visible rock faces: ","Superficies rocosas visibles: ")+std::to_string(rockFaces)+"\n"+
            tr("UV observations / learned tiles / atlas tiles: ","Muestras UV / piezas con acabado aprendido / atlas: ")+std::to_string(s.surfaces.observations)+" / "+std::to_string(learnedTiles)+" / "+std::to_string(atlasTiles)+"\n"+
            tr("Models / lights: ","Modelos / luces: ")+std::to_string(result.models)+" / "+std::to_string(result.lights)+"\n"+
            tr("Ambient sound samples / placed: ","Sonidos ambiente aprendidos / colocados: ")+std::to_string(s.scene.sounds.size())+" / "+std::to_string(result.sounds)+"\n"+
            tr("Wall faces with lightmaps: ","Caras de pared con lightmap: ")+std::to_string(result.wallLightmaps)+"\n"+
            tr("Source models / learned props: ","Modelos origen / accesorios aprendidos: ")+std::to_string(s.scene.sourceModels)+" / "+std::to_string(s.scene.models.size())+"\n"+
            tr("Props / walk-through props: ","Accesorios / transitables: ")+std::to_string(result.props)+" / "+std::to_string(result.walkableProps)+"\n"+
            tr("Edge props / shadow cells: ","Accesorios de borde / celdas de sombra: ")+std::to_string(result.edgeProps)+" / "+std::to_string(result.occlusionCells)+"\n"+
            tr("Learned / relocated scene lights: ","Luces de escenas aprendidas / colocadas: ")+std::to_string(s.scene.learnedGroupLights)+" / "+std::to_string(result.sceneLights)+"\n"+
            tr("Structure-associated lights: ","Luces cerca de estructuras: ")+std::to_string(result.anchoredLights)+"\n"+
            tr("Contextual placements (groups / props / lamps): ","Colocaciones contextuales (conjuntos / accesorios / luces): ")+std::to_string(structures.contextGroups)+" / "+std::to_string(result.contextProps)+" / "+std::to_string(result.contextLights)+"\n"+
            tr("Spatial signature difference (lower is closer): ","Diferencia de perfil espacial (menor = mas parecido): ")+std::to_string(hro_plan::spatialDifference(hro_plan::spatialSignature(guide),hro_plan::spatialSignature(s.plan.gat)))+"\n"+
            tr("Lightmaps: ","Lightmaps: ")+std::to_string(result.lightmaps)+"\n"+
            tr("Blocked decoration cells: ","Celdas bloqueadas por decoracion: ")+std::to_string(result.blocked);
        s.report+="\nModelos de solares aprendidos / colocados: "+std::to_string(s.scene.parcelModels.size())+" / "+std::to_string(result.parcels);
        if(s.linearModels&&s.linearSample>=0&&result.linear==0)s.report+="\n"+std::string(tr("No compatible level strip placed. Check model and relief.","No se coloco ningun tramo nivelado compatible. Revisa modelo y relieve."));
        s.showReport=true;
    }
    hro_minimap::Grid actual=s.plan.gat;
    for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x)
        actual.types[std::size_t(y)*gat->width+x]=hro_minimap::Byte(gat->cubes[x][y]->gatType);
    if(hro_plan::scan(actual).regions!=s.stats.regions)throw std::runtime_error("La decoracion altero las regiones transitables.");
    if((hro_unified::preserveMask(s.layoutMode)||s.stats.regions>1)&&!hro_unified::exactMatches(s.plan.gat,actual))
        throw std::runtime_error(tr("Protected layout changed; generation cancelled.","El GAT protegido cambio; generacion cancelada."));
    int semanticWater=0,semanticTrees=0,semanticBuildings=0;
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
        int role=hro_unified::protectedRole(s.plan,x,y);
        semanticWater+=role==hro_plan::Water;semanticTrees+=role==hro_plan::Tree;semanticBuildings+=role==hro_plan::Building;
    }
    s.report+="\nZonas GND (liquido / vegetacion / solares): "+std::to_string(semanticWater)+" / "+std::to_string(semanticTrees)+" / "+std::to_string(semanticBuildings);
    s.report+="\n"+std::string(tr("Cells changed by decoration: ","Celdas cambiadas por decoracion: "))+std::to_string(hro_unified::changedCells(s.plan.gat,actual));
    if(!isFree(s))s.report+="\n"+std::string(tr("Explicit repair cells: ","Celdas reparadas expresamente: "))+std::to_string(s.adaptedCells);
    g->recalculateNormals();map->changed=true;
    const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();

    s.report+="\n"+std::string(tr("Native generation time: ","Tiempo de generacion C++: "))+std::to_string(elapsed)+" ms";
    s.report+="\nPlanificacion semantica C++: "+std::to_string(s.planningMillis)+" ms";
    s.report+="\nLaderas: "+std::string(bankResult.python?"Python/SciPy (precalculo verificado contra C++)":"C++ nativo (sin espera)");
    if(bankResult.python)s.report+="; tiempo del precalculo: "+std::to_string(bankResult.millis)+" ms";
    s.showReport=true;
    s.auditReport.clear();s.auditId=0;
    try{
        // Copy values on the UI thread, not editor pointers. The audit
        // does not delay editing or interfere with undo/export.
        if(g->width!=s.w||g->height!=s.h||gat->width!=s.w*2||gat->height!=s.h*2)
            throw std::runtime_error("Dimensiones inesperadas");
        hro_hybrid::Bytes snapshot{'H','R','O','A','U','D','0','1'};
        snapshot.reserve(16+std::size_t(s.w)*s.h*85);
        hro_hybrid::append(snapshot,std::uint32_t(s.w));hro_hybrid::append(snapshot,std::uint32_t(s.h));
        for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
            auto c=g->cubes[x][y];
            for(float z:{c->h1,c->h2,c->h3,c->h4})hro_hybrid::append(snapshot,z);
            hro_hybrid::append(snapshot,std::uint8_t((c->tileSide>=0?1:0)|(c->tileFront>=0?2:0)));
        }
        for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x){
            auto c=gat->cubes[x][y];
            for(float z:{c->h1,c->h2,c->h3,c->h4})hro_hybrid::append(snapshot,z);
            hro_hybrid::append(snapshot,std::uint8_t(c->gatType>=0&&c->gatType<=6?c->gatType:255));
        }
        s.auditId=hro_hybrid::launch(std::move(snapshot));
        s.auditReport=s.auditId?"Auditoria Python local en segundo plano...":"Auditoria omitida (recursos insuficientes o trabajo anterior en curso); se conserva C++.";
    }catch(...){s.auditReport="Auditoria Python no disponible; se conserva el resultado C++.";}

    auto raw=map.get();
    editor->mapViews.push_back(MapView(raw,root+".rsw#0"));
    editor->mapViews.back().viewWater=false;
    editor->maps.push_back(map.release());
    editor->activeMapView=&editor->mapViews.back();
}
inline void draw(BrowEdit* editor){
    auto& s=state();
    if(s.auditId&&hro_hybrid::poll(s.auditId,s.auditReport))s.auditId=0;
    const char* reportId=tr("Generation report###HroPlanReport","Informe de generacion###HroPlanReport");
    if(s.showReport){ImGui::OpenPopup(reportId);s.showReport=false;}
    if(ImGui::BeginPopupModal(reportId,nullptr,ImGuiWindowFlags_AlwaysAutoResize)){
        ImGui::BeginChild("HroReportScroll",ImVec2(650,420),false);
        ImGui::TextWrapped("%s",s.report.c_str());
        ImGui::Separator();
        ImGui::TextWrapped("%s",s.auditReport.c_str());
        ImGui::EndChild();
        if(ImGui::Button(tr("Copy report","Copiar informe")))ImGui::SetClipboardText((s.report+"\n"+s.auditReport).c_str());
        ImGui::SameLine();if(ImGui::Button(tr("Close","Cerrar")))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    const char* id=tr("Generate new map###HroPlan","Generar mapa nuevo###HroPlan");
    if(s.pending){ImGui::OpenPopup(id);s.pending=false;}
    const auto display=ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowSizeConstraints(ImVec2(0,0),ImVec2(display.x*0.95f,display.y*0.94f));
    if(!ImGui::BeginPopupModal(id,nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    int mode=int(s.layoutMode);
    if(ImGui::Combo(tr("Layout mode","Modo de distribucion"),&mode,tr("Exact - image\0Adaptive - image\0Free - procedural\0","Exacto - minimapa\0Adaptativo - minimapa\0Libre - procedural\0"))){
        s.layoutMode=static_cast<hro_unified::Layout>(mode);s.dirty=true;s.plan={};s.stats={};
    }
    ImGui::TextWrapped("%s",isFree(s)?tr("Generate an original layout, optionally guided by open-map statistics.","Genera un plano original, opcionalmente guiado por las estadisticas del mapa abierto."):
        hro_unified::preserveMask(s.layoutMode)?tr("The interpreted GAT is preserved exactly, including manual edits.","Se conserva el GAT interpretado exactamente, incluidas tus correcciones manuales."):
        tr("Manual short-gap repair and bounded decoration collision are allowed.","Permite reparaciones cortas manuales y colisiones de decoracion acotadas."));
    if(ImGui::CollapsingHeader(tr("Local knowledge and style","Biblioteca local y estilo"),ImGuiTreeNodeFlags_DefaultOpen)){
        if(ImGui::Button(tr("Manual style","Estilo manual")))selectManual(s);
        if(s.active){ImGui::SameLine();if(ImGui::Button(tr("Open map style","Estilo del mapa abierto")))selectActive(s);}
        ImGui::Text("%s: %s",tr("Current style","Estilo actual"),s.styleLabel.empty()?tr("Manual","Manual"):s.styleLabel.c_str());
        if(ImGui::BeginCombo(tr("Saved knowledge","Conocimiento guardado"),s.knowledgeSelected.empty()?tr("Select profile","Seleccionar perfil"):s.knowledgeSelected.c_str())){
            for(auto& n:s.knowledgeNames)if(ImGui::Selectable(n.c_str(),s.knowledgeSelected==n))
                try{selectKnowledge(s,n);}catch(const std::exception& e){s.message=e.what();}
            ImGui::EndCombo();
        }
        if(s.styleChoice==1&&s.active){
            ImGui::InputText(tr("Profile name","Nombre del perfil"),s.knowledgeName,sizeof(s.knowledgeName));
            if(ImGui::Button(tr("Save local knowledge","Guardar conocimiento local")))try{saveKnowledge(s);}catch(const std::exception& e){s.message=e.what();}
        }
    }
    if(ImGui::InputInt(tr("Seed","Semilla"),&s.seed)&&isFree(s))s.dirty=true;
    ImGui::SameLine();if(ImGui::Button(tr("New seed","Otra semilla"))){s.seed=int((unsigned(s.seed)+0x9e3779b9u)&0x7fffffffu);if(isFree(s))s.dirty=true;}
    int family=int(s.family);
    const char* families[]={tr("Cavern","Cueva / mina"),tr("Architecture","Arquitectonico / interior"),tr("Outdoor","Exterior / campo")};
    if(ImGui::Combo(tr("Spatial profile","Perfil espacial"),&family,families,3)){
        s.family=static_cast<hro_plan::Family>(family);s.purpose=hro_semantic::Purpose::Auto;if(isFree(s))s.dirty=true;
        if(s.family==hro_plan::Family::Architecture)s.rockBanks=false;
    }
    if(isFree(s)){
        int purpose=int(s.purpose),biome=int(s.biome);
        if(ImGui::Combo(tr("Map purpose","Funcion del mapa"),&purpose,tr("Automatic\0Natural landscape\0Town / city\0Interior / castle\0Cavern\0Mine\0","Automatico\0Paisaje natural\0Pueblo / ciudad\0Interior / castillo\0Cueva\0Mina\0"))){
            s.purpose=static_cast<hro_semantic::Purpose>(purpose);s.dirty=true;
            if(purpose==1||purpose==2){s.family=hro_plan::Family::Outdoor;if(purpose==2){s.rockBanks=false;s.relief=0;}}
            else if(purpose==3){s.family=hro_plan::Family::Architecture;s.rockBanks=false;s.relief=0;}
            else if(purpose>=4)s.family=hro_plan::Family::Cavern;
        }
        if(ImGui::Combo(tr("Biome","Bioma"),&biome,tr("Temperate\0Volcanic\0Frozen\0Arid\0","Templado\0Volcanico\0Helado\0Arido\0"))){
            s.biome=static_cast<hro_semantic::Biome>(biome);s.dirty=true;
        }
        if(hro_minimap::valid(s.reference)&&ImGui::Checkbox(tr("Guide layout by open map","Guiar distribucion con el mapa abierto"),&s.useLayoutReference))s.dirty=true;
        if(!hro_minimap::valid(layoutReference(s))&&ImGui::SliderInt(tr("Target coverage","Cobertura transitable objetivo"),&s.coverage,20,90,"%d%%"))s.dirty=true;
        if(s.family!=hro_plan::Family::Outdoor){
            if(ImGui::SliderInt(tr("Room complexity","Complejidad de salas"),&s.rooms,2,5))s.dirty=true;
            if(s.family==hro_plan::Family::Cavern&&ImGui::Checkbox(tr("Organic caverns","Cavernas irregulares"),&s.organic))s.dirty=true;
            if(ImGui::SliderInt(tr("Passage width GND","Anchura pasillos GND"),&s.passage,1,4))s.dirty=true;
        }
        if(hro_minimap::valid(layoutReference(s))&&ImGui::SliderInt(tr("Minimum layout difference","Diferencia minima de distribucion"),&s.novelty,20,80,"%d%%"))s.dirty=true;
    }
    if(ImGui::CollapsingHeader(tr("Terrain and relief","Terreno y relieve"))){
        ImGui::SliderInt(tr("Terrain relief","Relieve del terreno"),&s.relief,0,30);
        ImGui::Checkbox(tr("Rock banks (non-walkable)","Laderas rocosas (no transitables)"),&s.rockBanks);
        if(s.rockBanks){
            ImGui::SliderInt(tr("Rock bank width GND","Anchura ladera GND"),&s.bankWidth,2,8);
            ImGui::SliderInt(tr("Rock bank rise","Altura ladera"),&s.bankRise,25,100);
            ImGui::Checkbox(tr("Stepped rock walls","Paredes rocosas escalonadas"),&s.cliffFinishes);
        }
        if(!s.rockBanks||s.cliffFinishes)ImGui::SliderInt(tr("Wall height / step","Altura pared / escalon"),&s.wallHeight,10,100);
    }
    if(!isFree(s)){
    ImGui::SetNextItemWidth(340);
    if(ImGui::InputText("##HroPlanImagePath",s.path,sizeof(s.path))){
        s.raster={};s.plan={};s.stats={};s.dirty=false;s.message.clear();
    }
    ImGui::SameLine();
    if(ImGui::Button(tr("Browse...","Examinar...")))try{
        const auto selected=hro_file_dialog::choose(false,
            L"Images (BMP, PNG, JPG, WebP)\0*.bmp;*.png;*.jpg;*.jpeg;*.webp\0BMP\0*.bmp\0PNG\0*.png\0JPEG\0*.jpg;*.jpeg\0WebP\0*.webp\0All files\0*.*\0",
            i18n::spanish?L"Seleccionar imagen del plano":L"Select plan image");
        if(!selected.empty()){
            const auto utf8=hro_minimap_path::toUtf8(selected);
            if(utf8.size()>=sizeof(s.path))throw std::runtime_error(tr("Selected path is too long.","La ruta seleccionada es demasiado larga."));
            hro_minimap_path::copyInput(s.path,utf8);
            load(s);
        }
    }catch(const std::exception& e){s.message=e.what();}
    ImGui::SameLine();
    if(ImGui::Button(tr("Load image","Cargar imagen")))try{load(s);}catch(const std::exception& e){s.message=e.what();}
    ImGui::TextUnformatted("BMP / PNG / JPG / WebP");
    if(ImGui::Combo(tr("Interpretation","Interpretacion"),&s.mode,tr("Classic minimap (dark floor)\0Light floor / dark walls\0Technical GAT colors\0Illustrated (color samples)\0","Minimapa clasico (suelo oscuro)\0Suelo claro / paredes oscuras\0Colores tecnicos GAT\0Ilustrado (muestras de color)\0")))s.dirty=true;
    }
    ImGui::InputText(tr("Map name","Nombre del mapa"),s.name,sizeof(s.name));
    if(ImGui::InputInt(tr("GND width","Anchura GND"),&s.w))s.dirty=true;
    if(ImGui::InputInt(tr("GND height","Altura GND"),&s.h))s.dirty=true;
    if(!isFree(s)&&s.mode<2&&ImGui::SliderInt(tr("Threshold","Umbral"),&s.threshold,1,254))s.dirty=true;
    if(!isFree(s)&&s.mode==3){
        if(ImGui::Button(tr("Snow preset","Paleta nieve (aprox.)"))){s.samples=hro_plan::snowSamples();s.dirty=true;}
        ImGui::SameLine();
        if(ImGui::Button(tr("Undo sample","Quitar ultima muestra"))&&s.samples.size()>1){s.samples.pop_back();s.dirty=true;}
        ImGui::Text("%s: %d",tr("Color samples","Muestras de color"),int(s.samples.size()));
    }
    if(isFree(s)||hro_plan::valid(s.raster)){
        if(!isFree(s)&&ImGui::Button(tr("Use native GAT size","Usar tamano GAT nativo"))){s.w=(s.raster.w+1)/2;s.h=(s.raster.h+1)/2;s.dirty=true;}
        if(s.dirty)try{rebuild(s);}catch(const std::exception& e){s.message=e.what();s.plan={};s.stats={};s.dirty=false;}
        if(hro_minimap::valid(s.plan.gat)){
        if(!isFree(s)){
            ImGui::Text("%s: %d x %d",tr("Image","Imagen"),s.raster.w,s.raster.h);
            if(s.mode==2&&(s.raster.w!=s.plan.gat.w||s.raster.h!=s.plan.gat.h))ImGui::TextWrapped("%s",tr("Technical plan is resampled at the selected dimensions. Exact preserves the preview, not source pixels.","Plano tecnico remuestreado. Exacto conserva la vista interpretada, no los pixeles originales."));
        }
        ImGui::Text("GAT: %d x %d",s.plan.gat.w,s.plan.gat.h);
        if(!isFree(s)&&s.mode==3)
            ImGui::TextWrapped("%s",tr("Pick a role, then click the original to add a color sample. Colors can be ambiguous.",
                "Elige un tipo y pulsa la imagen original para tomar una muestra. Los colores pueden ser ambiguos."));
        if(!isFree(s)&&s.mode!=2){
            ImGui::Combo(tr("Paint / sample role","Tipo de pincel / muestra"),&s.role,tr("Floor\0Cliff\0Water\0Tree\0Building\0Stairs\0","Suelo\0Acantilado\0Agua\0Arbol\0Edificio\0Escalera\0"));
            ImGui::SliderInt(tr("Brush radius GAT","Radio pincel GAT"),&s.brush,1,12);
        }
        auto roleColor=[](int r){
            switch(r){case hro_plan::Ground:return IM_COL32(229,233,236,255);
                case hro_plan::Water:return IM_COL32(81,155,192,255);
                case hro_plan::Tree:return IM_COL32(67,122,78,255);
                case hro_plan::Building:return IM_COL32(115,120,139,255);
                case hro_plan::Stairs:return IM_COL32(216,189,125,255);
                default:return IM_COL32(63,49,47,255);}
        };
        if(!isFree(s)){
            ImGui::BeginGroup();
            ImGui::TextUnformatted(tr("Original","Original"));
            const auto& r=s.raster;
            const float scale=260.0f/(std::max)(r.w,r.h);
            const float ww=r.w*scale,hh=r.h*scale;
            ImVec2 origin=ImGui::GetCursorScreenPos();auto dl=ImGui::GetWindowDrawList();
            const int pw=(std::min)(84,r.w),ph=(std::min)(84,r.h);
            for(int y=0;y<ph;++y)for(int x=0;x<pw;++x){
                auto c=r.pixels[std::size_t(y*r.h/ph)*r.w+x*r.w/pw];
                dl->AddRectFilled(ImVec2(origin.x+x*ww/pw,origin.y+y*hh/ph),ImVec2(origin.x+(x+1)*ww/pw,origin.y+(y+1)*hh/ph),IM_COL32(c[0],c[1],c[2],255));
            }
            ImGui::InvisibleButton("##originalPlan",ImVec2(ww,hh));
            if(s.mode==3&&ImGui::IsItemClicked()&&s.samples.size()<64){
                auto pos=ImGui::GetMousePos();
                int x=(std::min)(r.w-1,(std::max)(0,int((pos.x-origin.x)/scale)));
                int y=(std::min)(r.h-1,(std::max)(0,int((pos.y-origin.y)/scale)));
                s.samples.push_back({r.pixels[std::size_t(y)*r.w+x],s.role});rebuild(s);
            }
            ImGui::EndGroup();ImGui::SameLine();
        }
        ImGui::BeginGroup();ImGui::TextUnformatted(tr("Interpreted plan","Plano interpretado"));
        auto& g=s.plan.gat;
        float scale=260.0f/(std::max)(g.w,g.h);
        ImVec2 origin=ImGui::GetCursorScreenPos();auto dl=ImGui::GetWindowDrawList();
        const int pw=(std::min)(160,g.w),ph=(std::min)(160,g.h);
        const float dx=g.w*scale/pw,dy=g.h*scale/ph;
        for(int y=0;y<ph;++y){
            auto color=[&](int x){
                int gx=x*g.w/pw,gy=g.h-1-y*g.h/ph;
                return s.plan.roles.size()==g.types.size()?roleColor(s.plan.roles[std::size_t(gy)*g.w+gx]):
                    (hro_minimap::playable(g,gx,gy)?IM_COL32(224,205,158,255):IM_COL32(30,30,35,255));
            };
            // Merge identical horizontal pixels to avoid excessive ImGui vertices.
            for(int x=0;x<pw;){
                auto c=color(x);int end=x+1;while(end<pw&&color(end)==c)++end;
                dl->AddRectFilled(ImVec2(origin.x+x*dx,origin.y+y*dy),ImVec2(origin.x+end*dx,origin.y+(y+1)*dy),c);x=end;
            }
        }
        ImGui::InvisibleButton("##interpretedPlan",ImVec2(g.w*scale,g.h*scale));
        if(!isFree(s)&&s.mode!=2&&ImGui::IsItemActive()&&ImGui::IsMouseDown(0)&&ImGui::IsItemHovered()){
            auto pos=ImGui::GetMousePos();
            hro_plan::paint(s.plan,int((pos.x-origin.x)/scale),g.h-1-int((pos.y-origin.y)/scale),s.brush,s.role);
            s.stats=hro_plan::scan(g);
        }
        ImGui::EndGroup();
        if(!isFree(s)&&s.mode!=2){
            if(s.layoutMode==hro_unified::Layout::Adaptive&&ImGui::Button(tr("Remove regions <= 16 cells","Eliminar regiones de hasta 16 celdas"))){
                int removed=hro_plan::removeSmallRegions(s.plan,16);s.stats=hro_plan::scan(g);
                s.adaptedCells+=removed;s.message=std::string(tr("Removed isolated cells: ","Celdas aisladas eliminadas: "))+std::to_string(removed);
            }
            if(s.layoutMode==hro_unified::Layout::Adaptive)ImGui::SameLine();
            if(ImGui::Button(tr("Reset interpretation","Restablecer interpretacion")))rebuild(s);
            if(s.layoutMode==hro_unified::Layout::Adaptive&&s.mode==3){
                if(ImGui::Button(tr("Connect short gaps (review!)","Conectar cortes cortos (revisar!)"))){
                    int changed=hro_plan::bridgeShortGaps(s.plan);s.stats=hro_plan::scan(g);
                    s.adaptedCells+=changed;s.message=std::string(tr("New walkable cells: ","Nuevas celdas transitables: "))+std::to_string(changed);
                }
                ImGui::TextWrapped("%s",tr("Optional repair can open cliff cuts; review before creating. Water, buildings and trees are protected by their detected roles.",
                    "La reparacion opcional puede abrir cortes de acantilado; revisa antes de crear. Protege agua, edificios y arboles segun su clase detectada."));
            }
            ImGui::TextWrapped("%s",tr("Paint on the interpreted plan. Changing image, samples or dimensions resets manual edits.",
                "Pinta sobre el plano interpretado. Cambiar imagen, muestras o dimensiones restablece las correcciones manuales."));
        }
        if(isFree(s)&&hro_minimap::valid(layoutReference(s))){
            int diff=hro_plan::layoutDifference(s.reference,g);
            int density=hro_plan::densityPercent(g),original=hro_plan::densityPercent(s.reference);
            ImGui::Text("%s: %d%% / %d%%",tr("Difference / minimum","Diferencia / minimo"),diff,s.novelty);
            ImGui::Text("%s: %d%% / %d%%",tr("Walkable area new / reference","Superficie transitable nueva / referencia"),density,original);
            if(s.referenceVisual>=0)ImGui::Text("%s: %d%%",tr("Reference visible ground","Terreno visible de referencia"),s.referenceVisual);
            int tolerance=hro_plan::coverageTolerance(s.family,s.organic);
            if(std::abs(density-original)>tolerance)
                ImGui::TextWrapped("%s (%d %%)",tr("Coverage outside tolerance","Superficie fuera de tolerancia"),tolerance);
            if(diff<s.novelty){
                ImGui::TextWrapped("%s",tr("Difference not reached. Try another seed or explicitly lower the minimum.","No se alcanza la diferencia. Prueba otra semilla o reduce el minimo de forma explicita."));
                int ceiling=hro_plan::maximumDifference(original,(std::max)(0,original-tolerance));
                if(s.novelty>ceiling+2)
                    ImGui::TextWrapped("%s: ~%d%%",tr("Approximate mathematical limit due to coverage","Limite matematico aproximado por cobertura"),ceiling);
            }
        }
        if(isFree(s)&&!hro_minimap::valid(layoutReference(s)))ImGui::Text("%s: %d%% / %d%%",tr("Actual / target coverage","Cobertura real / objetivo"),hro_plan::densityPercent(g),s.coverage);
        ImGui::Text("%s: %d | %s: %d | %s: %d",tr("Walkable","Transitables"),s.stats.cells,tr("Regions","Regiones"),s.stats.regions,tr("Unknown","Desconocidos"),s.plan.unknown);
    }
    }
    if(s.styleChoice!=0)ImGui::Checkbox(tr("Reuse reference materials and global lighting","Reutilizar materiales e iluminacion global de referencia"),&s.useMaterials);
    if(s.styleChoice!=0&&ImGui::CollapsingHeader(tr("Materials and finishes","Materiales y acabados"))){
        ImGui::Checkbox(tr("Mix secondary textures","Mezclar texturas secundarias"),&s.mixMaterials);
        ImGui::Checkbox(tr("Learn material UV and color by surface","Aprender UV y color por superficie"),&s.learnedFinishes);
    }
    if(ImGui::CollapsingHeader(tr("Scene and lighting","Escena e iluminacion"))){
        ImGui::Separator();
        if(!s.scene.models.empty()||!s.scene.parcelModels.empty())ImGui::Checkbox(tr("Place verified models","Colocar modelos verificados"),&s.decorate);
        if(!s.scene.groups.empty()){
            ImGui::Checkbox(tr("Reuse local model assemblies","Reutilizar conjuntos de modelos"),&s.assemblies);
            ImGui::Text("%s: %d",tr("Detected local assemblies","Conjuntos locales detectados"),int(s.scene.groups.size()));
        }
        if(!s.scene.linear.empty())ImGui::Text("%s: %d | %s: %d",tr("Rail-named source objects","Objetos ferroviarios en origen"),s.scene.railObjects,
            tr("Eligible linear variants","Variantes lineales aptas"),int(s.scene.linear.size()));
        if(!s.scene.linear.empty()&&ImGui::CollapsingHeader(tr("Linear structures (experimental)","Estructuras lineales (experimental)"))){
            ImGui::Checkbox(tr("Place straight strips","Colocar tramos rectos"),&s.linearModels);
            auto display=[&](int i){return i>=0&&i<int(s.scene.linear.size())?
                s.scene.linear[i].name+" | "+(s.scene.linear[i].alongX?"X":"Y")+" | "+
                std::to_string(int(s.scene.linear[i].pitch*10)/10.0f)+" | n="+std::to_string(s.scene.linear[i].evidence):
                std::string(tr("None","Ninguno"));};
            if(ImGui::BeginCombo(tr("Reference model","Modelo de referencia"),display(s.linearSample).c_str())){
                if(ImGui::Selectable(tr("None","Ninguno"),s.linearSample<0))s.linearSample=-1;
                for(int i=0;i<int(s.scene.linear.size());++i){
                    ImGui::PushID(i);
                    if(ImGui::Selectable(display(i).c_str(),s.linearSample==i))s.linearSample=i;
                    ImGui::PopID();
                }
                ImGui::EndCombo();
            }
            ImGui::TextWrapped("%s",tr("Choose a straight low rail/floor model. Source junction scenes are attempted on level clear ground; no bridges.",
                "Elige un modelo recto de via/suelo bajo. Solo tramos despejados y nivelados; sin curvas, puentes ni cruces."));
        }
        ImGui::Checkbox(tr("Generate local lights and lightmaps","Generar luces locales y lightmaps"),&s.localLights);
        if(!s.scene.sounds.empty())ImGui::Checkbox(tr("Place ambient sounds","Colocar sonidos ambientales"),&s.ambientSounds);
        ImGui::SliderInt(tr("Decoration / lighting density","Densidad decoracion / luces"),&s.decorationDensity,0,100,"%d%%");
        if(s.localLights)ImGui::SliderInt(tr("Lightmap brightness","Brillo lightmaps"),&s.brightness,75,180,"%d%%");
        ImGui::Text("Modelos para solares / vegetacion: %d",int(s.scene.parcelModels.size()));
        ImGui::Text("%s: %d | %s: %d",tr("Eligible model samples","Muestras de modelos aptos"),int(s.scene.models.size()),
            tr("Point light samples","Muestras de luces puntuales"),int(s.scene.lights.size()));
        if(s.decorate&&s.scene.models.empty()&&s.scene.parcelModels.empty())ImGui::TextWrapped("%s",tr("No verified model samples in current style.","No hay muestras de modelos verificadas en el estilo actual."));
        ImGui::TextWrapped("%s",tr("Props reserve collision with a walkable detour. Initial lightmaps are approximate, not a full shadow bake.",
            "La decoracion reserva colision con un rodeo transitable. Lightmaps iniciales aproximados, no un calculo completo de sombras."));
        if(hro_unified::preserveMask(s.layoutMode))ImGui::TextWrapped("%s",tr("Exact: only models that do not alter GAT are accepted.","Exacto: solo se aceptan modelos que no cambian GAT."));
    }
    if(ImGui::Button(tr("Refresh game textures","Actualizar texturas del juego")))try{loadTextures(s);}catch(const std::exception& e){s.message=e.what();}
    ImGui::InputText(tr("Texture filter","Filtro de texturas"),s.filter,sizeof(s.filter));
    textureCombo(s,tr("Floor texture","Textura suelo"),s.floorTex);
    if(s.wallTex.empty()&&!s.floorTex.empty())s.wallTex=s.floorTex;
    textureCombo(s,tr("Wall texture","Textura pared"),s.wallTex);
    if(!isFree(s))ImGui::Checkbox(tr("Allow independent regions (warps not generated)","Permitir regiones independientes (sin crear warps)"),&s.allowIslands);
    if(isFree(s)||s.mode==3){
        {
            auto previous=s.liquidTex;
            textureCombo(s,tr("Liquid texture (optional)","Textura de agua / lava (opcional)"),s.liquidTex);
            if(!s.liquidTex.empty()){ImGui::SameLine();if(ImGui::Button(tr("No liquid","Sin liquido")))s.liquidTex.clear();}
            if(previous!=s.liquidTex&&isFree(s))s.dirty=true;
        }
        textureCombo(s,tr("Protected surface texture (optional)","Textura zonas protegidas (opcional)"),s.protectedTex);
        ImGui::TextWrapped("%s",tr("Liquid surfaces are static; buildings and vegetation require compatible measured models.","Liquido estatico; edificios y vegetacion requieren modelos medidos compatibles."));
    }
    if(s.rockBanks)textureCombo(s,tr("Rock texture","Textura roca"),s.rockTex);
    if(ImGui::Button(tr("Create new map","Crear mapa nuevo"))){
        try{
            if(s.dirty)rebuild(s);
            if(!hro_minimap::valid(s.plan.gat))throw std::runtime_error(tr("Prepare a valid plan first.","Prepara primero un plano valido."));
            create(editor,s);ImGui::CloseCurrentPopup();
        }catch(const std::exception& e){s.message=e.what();}
    }
    ImGui::SameLine();if(ImGui::Button(tr("Cancel","Cancelar")))ImGui::CloseCurrentPopup();
    if(!s.message.empty())ImGui::TextWrapped("%s",s.message.c_str());
    ImGui::EndPopup();
}
}
