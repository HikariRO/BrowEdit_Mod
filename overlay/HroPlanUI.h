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
    char path[2048]{},name[64]="hro_new_map",filter[128]{};
    int w=150,h=150,mode=0,threshold=90,wallHeight=40;
    hro_plan::Raster raster;
    hro_plan::Plan plan;
    hro_plan::Stats stats;
    std::vector<std::string> textures;
    std::string floorTex,wallTex,message;
};
inline State& state(){static State s;return s;}
inline void open(BrowEdit* editor){
    auto& s=state();s=State{};s.pending=true;
    if(editor->activeMapView){
        auto g=editor->activeMapView->map->rootNode->getComponent<Gnd>();
        if(g)for(auto t:g->textures)if(t){
            auto f=t->file;
            auto slash=f.find_last_of("/\\");
            auto leaf=f.substr(slash==std::string::npos?0:slash+1);
            std::transform(leaf.begin(),leaf.end(),leaf.begin(),[](char c){return c>='A'&&c<='Z'?char(c+32):c;});
            if(leaf!="black.bmp"&&!f.empty()){s.floorTex=s.wallTex=f;break;}
        }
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
        s.raster=std::move(raster);s.dirty=true;s.message.clear();return;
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
    s.raster=std::move(raster);s.dirty=true;s.message.clear();
}
inline void rebuild(State& s){
    s.w=(std::max)(4,(std::min)(512,s.w));s.h=(std::max)(4,(std::min)(512,s.h));
    s.plan=hro_plan::convert(s.raster,s.w,s.h,static_cast<hro_plan::Mode>(s.mode),s.threshold);
    s.stats=hro_plan::scan(s.plan.gat);s.dirty=false;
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
inline int tile(Gnd* g,short texture){
    auto t=new Gnd::Tile();t->textureIndex=texture;t->lightmapIndex=0;
    t->v1={0,0};t->v2={1,0};t->v3={0,1};t->v4={1,1};
    g->tiles.push_back(t);return int(g->tiles.size())-1;
}
inline void create(BrowEdit* editor,State& s){
    std::string name=s.name;
    if(name.empty()||name.size()>24||name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=std::string::npos)
        throw std::runtime_error(tr("Use 1-24 letters, numbers or underscores.","Usa 1-24 letras, numeros o guiones bajos."));
    if(s.stats.regions!=1||s.plan.unknown)throw std::runtime_error(tr("The plan must have one connected region and no unknown colors.","El plano debe tener una region conectada y ningun color desconocido."));
    if(s.floorTex.empty()||s.wallTex.empty()||!util::FileIO::exists("data\\texture\\"+s.floorTex)||!util::FileIO::exists("data\\texture\\"+s.wallTex))
        throw std::runtime_error(tr("Select two available game textures.","Selecciona dos texturas disponibles del juego."));
    const std::string root="data\\"+name;
    for(auto ext:{".rsw",".gnd",".gat"})if(util::FileIO::exists(root+ext)||std::filesystem::exists(root+ext))
        throw std::runtime_error(tr("Map already exists. Choose a new name.","El mapa existe. Elige otro nombre."));
    for(auto m:editor->maps)if(m&&m->name==root+".rsw")throw std::runtime_error("Map is already open.");
    auto map=std::make_unique<Map>(root+".rsw",s.w,s.h,editor);
    auto g=map->rootNode->getComponent<Gnd>();auto gat=map->rootNode->getComponent<Gat>();
    g->textures.push_back(new Gnd::Texture("",s.floorTex));g->textures.push_back(new Gnd::Texture("",s.wallTex));
    auto floor=[&](int x,int y){return hro_plan::floor(s.plan.gat,x,y);};
    for(int y=0;y<s.h;++y)for(int x=0;x<s.w;++x){
        auto c=g->cubes[x][y];bool f=floor(x,y);
        c->h1=c->h2=c->h3=c->h4=f?0.0f:-float(s.wallHeight);
        c->tileUp=f?tile(g,0):-1;
        c->tileSide=x+1<s.w&&f!=floor(x+1,y)?tile(g,1):-1;
        c->tileFront=y+1<s.h&&f!=floor(x,y+1)?tile(g,1):-1;
        c->calcNormal();
    }
    for(int y=0;y<gat->height;++y)for(int x=0;x<gat->width;++x){
        auto c=gat->cubes[x][y];c->gatType=s.plan.gat.types[std::size_t(y)*gat->width+x];
        c->h1=c->h2=c->h3=c->h4=floor(x/2,y/2)?0.0f:-float(s.wallHeight);c->calcNormal();
    }
    g->recalculateNormals();map->changed=true;
    auto raw=map.get();
    editor->mapViews.push_back(MapView(raw,root+".rsw#0"));
    editor->mapViews.back().viewWater=false;
    editor->maps.push_back(map.release());
    editor->activeMapView=&editor->mapViews.back();
}
inline void draw(BrowEdit* editor){
    auto& s=state();const char* id=tr("New map from minimap###HroPlan","Nuevo desde minimapa###HroPlan");
    if(s.pending){ImGui::OpenPopup(id);s.pending=false;}
    if(!ImGui::BeginPopupModal(id,nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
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
    ImGui::InputText(tr("Map name","Nombre del mapa"),s.name,sizeof(s.name));
    if(ImGui::Combo(tr("Interpretation","Interpretacion"),&s.mode,tr("Classic minimap (dark floor)\0Light floor / dark walls\0Technical GAT colors\0","Minimapa clasico (suelo oscuro)\0Suelo claro / paredes oscuras\0Colores tecnicos GAT\0")))s.dirty=true;
    if(ImGui::InputInt(tr("GND width","Anchura GND"),&s.w))s.dirty=true;
    if(ImGui::InputInt(tr("GND height","Altura GND"),&s.h))s.dirty=true;
    if(s.mode!=2&&ImGui::SliderInt(tr("Threshold","Umbral"),&s.threshold,1,254))s.dirty=true;
    if(hro_plan::valid(s.raster)){
        if(ImGui::Button(tr("Use native GAT size","Usar tamano GAT nativo"))){s.w=(s.raster.w+1)/2;s.h=(s.raster.h+1)/2;s.dirty=true;}
        if(s.dirty)rebuild(s);
        ImGui::Text("%s: %d x %d | GAT: %d x %d",tr("Image","Imagen"),s.raster.w,s.raster.h,s.plan.gat.w,s.plan.gat.h);
        const auto& g=s.plan.gat;
        float scale=240.0f/(std::max)(g.w,g.h);
        ImVec2 origin=ImGui::GetCursorScreenPos();auto dl=ImGui::GetWindowDrawList();
        const int pw=(std::min)(120,g.w),ph=(std::min)(120,g.h);
        const float dx=g.w*scale/pw,dy=g.h*scale/ph;
        for(int y=0;y<ph;++y)for(int x=0;x<pw;++x){
            int gx=x*g.w/pw,gy=g.h-1-y*g.h/ph;
            bool f=hro_minimap::playable(g,gx,gy);
            dl->AddRectFilled(ImVec2(origin.x+x*dx,origin.y+y*dy),ImVec2(origin.x+(x+1)*dx,origin.y+(y+1)*dy),f?IM_COL32(224,205,158,255):IM_COL32(30,30,35,255));
        }
        ImGui::Dummy(ImVec2(g.w*scale,g.h*scale));
        ImGui::Text("%s: %d | %s: %d | %s: %d",tr("Walkable","Transitables"),s.stats.cells,tr("Regions","Regiones"),s.stats.regions,tr("Unknown","Desconocidos"),s.plan.unknown);
    }
    ImGui::SliderInt(tr("Wall height","Altura pared"),&s.wallHeight,10,100);
    if(ImGui::Button(tr("List game textures","Listar texturas del juego")))try{loadTextures(s);}catch(const std::exception& e){s.message=e.what();}
    ImGui::InputText(tr("Texture filter","Filtro de texturas"),s.filter,sizeof(s.filter));
    textureCombo(s,tr("Floor texture","Textura suelo"),s.floorTex);
    textureCombo(s,tr("Wall texture","Textura pared"),s.wallTex);
    if(ImGui::Button(tr("Create new map","Crear mapa nuevo"))){
        try{
            if(!hro_plan::valid(s.raster))throw std::runtime_error("Load an image first / Carga una imagen primero.");
            create(editor,s);ImGui::CloseCurrentPopup();
        }catch(const std::exception& e){s.message=e.what();}
    }
    ImGui::SameLine();if(ImGui::Button(tr("Cancel","Cancelar")))ImGui::CloseCurrentPopup();
    if(!s.message.empty())ImGui::TextWrapped("%s",s.message.c_str());
    ImGui::EndPopup();
}
}
