#pragma once
#include "HroMinimapCore.h"
#include "HroMinimapPath.h"
#include "HroMinimapDialog.h"
#include "HroMapValidation.h"
#include <filesystem>
#include <fstream>
#include <exception>
namespace hro_minimap_ui {
inline const char* tr(const char* en,const char* es){return i18n::spanish?es:en;}
struct State {
    hro_minimap::Grid grid;
    std::string name,base,message;
    char path[2048]{};
    bool pending=false,plan=false,water=false,overwrite=false;
    int resolution=2,coords[2]{0,0};
    std::vector<hro_minimap::Point> markers;
};
inline State& state(){static State s;return s;}
inline void open(Map* map,bool plan){
    auto& s=state();s=State{};s.plan=plan;s.pending=true;
    if(!map||!map->rootNode)return;
    s.name=map->name;s.base=s.name;
    auto slash=s.base.find_last_of("/\\");if(slash!=std::string::npos)s.base.erase(0,slash+1);
    auto dot=s.base.find_last_of('.');if(dot!=std::string::npos)s.base.erase(dot);
    if(s.base.empty())s.base="map";
    const std::string file=s.base+(plan?"_plan.bmp":".bmp");
    if(!hro_minimap_path::copyInput(s.path,file))
        s.message=tr("Default filename too long. Enter a path.","Nombre demasiado largo. Introduce una ruta.");
    auto g=map->rootNode->getComponent<Gat>();
    if(!hro_validation::complete(g)||g->width<2||g->height<2||g->width>4096||g->height>4096)return;
    s.grid.w=g->width;s.grid.h=g->height;s.grid.types.resize(std::size_t(g->width)*g->height);
    for(int y=0;y<g->height;++y)for(int x=0;x<g->width;++x){
        int t=g->cubes[x][y]->gatType;
        s.grid.types[std::size_t(y)*g->width+x]=t>=0&&t<=6?static_cast<hro_minimap::Byte>(t):255;
    }
}
inline void menu(Map* map){
    if(ImGui::MenuItem(tr("Generate BMP minimap...","Generar minimapa BMP..."),nullptr,false,map!=nullptr))open(map,false);
    if(ImGui::MenuItem(tr("Export technical plan...","Exportar plano tecnico..."),nullptr,false,map!=nullptr))open(map,true);
}
inline void draw(){
    auto& s=state();
    const char* popup=tr("Map export###hro_minimap_export","Exportar mapa###hro_minimap_export");
    if(s.pending){ImGui::OpenPopup(popup);s.pending=false;}
    if(!ImGui::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_AlwaysAutoResize))return;
    if(!hro_minimap::valid(s.grid)){
        ImGui::TextUnformatted(tr("Invalid or missing GAT grid.","Rejilla GAT ausente o invalida."));
        if(ImGui::Button(tr("Close","Cerrar")))ImGui::CloseCurrentPopup();
        ImGui::EndPopup();return;
    }
    ImGui::Text("%s: %s",tr("Map","Mapa"),s.name.c_str());
    ImGui::Text("GAT: %d x %d",s.grid.w,s.grid.h);
    const int sizes[]={128,256,512};
    if(s.plan){
        ImGui::TextWrapped("%s",tr("Technical BMP: one pixel per GAT cell, exact types 0-6, Y flipped. Not a complete 3D backup.",
            "BMP tecnico: un pixel por celda GAT, tipos 0-6 exactos, eje Y invertido. No es una copia 3D completa."));
    }else{
        ImGui::Combo(tr("Resolution","Resolucion"),&s.resolution,"128 x 128\0""256 x 256\0""512 x 512\0");
        ImGui::Checkbox(tr("Show water","Representar agua"),&s.water);
        ImGui::TextWrapped("%s",tr("Manual portal markers (GAT coordinates, Y=0 at bottom). No scripts are read.",
            "Marcadores manuales de portal (coordenadas GAT, Y=0 abajo). No se leen scripts."));
        ImGui::InputInt2("X / Y",s.coords);
        if(ImGui::Button(tr("Add marker","Anadir marcador"))){
            if(!hro_minimap::playable(s.grid,s.coords[0],s.coords[1]))
                s.message=tr("Marker must be on a walkable cell.","El marcador debe estar en una celda transitable.");
            else if(s.markers.size()<256){
                s.markers.push_back({s.coords[0],s.coords[1]});s.message.clear();
            }
        }
        ImGui::SameLine();
        if(ImGui::Button(tr("Clear markers","Limpiar marcadores")))s.markers.clear();
        ImGui::Text("%s: %d",tr("Markers","Marcadores"),int(s.markers.size()));
    }
    ImGui::SetNextItemWidth(480);
    if(ImGui::InputText("##HroMinimapOutputPath",s.path,sizeof(s.path)))s.overwrite=false;
    ImGui::SameLine();
    if(ImGui::Button(tr("Browse...","Examinar...")))try{
        const auto chosen=hro_file_dialog::choose(true,L"BMP (*.bmp)\0*.bmp\0",
            i18n::spanish?L"Guardar BMP":L"Save BMP",
            hro_minimap_path::fromUtf8(hro_minimap_path::cleanInput(s.path)));
        if(!chosen.empty()){
            const auto utf8=hro_minimap_path::toUtf8(chosen);
            if(utf8.size()>=sizeof(s.path))throw std::runtime_error(tr("Selected path is too long.","La ruta seleccionada es demasiado larga."));
            hro_minimap_path::copyInput(s.path,utf8);
            s.overwrite=false;s.message.clear();
        }
    }catch(const std::exception& e){s.message=e.what();}
    ImGui::TextWrapped("%s",tr("Relative paths are saved in the current working folder. Existing folders only.",
        "Las rutas relativas se guardan en la carpeta de trabajo actual. Usa una carpeta existente."));
    ImGui::Checkbox(tr("Allow replacing existing BMP","Permitir sustituir BMP existente"),&s.overwrite);
    if(ImGui::Button(tr("Export BMP","Exportar BMP"))){
        try {
            auto path=hro_minimap_path::fromUtf8(hro_minimap_path::cleanInput(s.path));
            if(path.empty())throw std::runtime_error(tr("Empty path.","Ruta vacia."));
            if(!hro_minimap_path::isBmp(path))throw std::runtime_error(tr("Use a .bmp extension.","Usa la extension .bmp."));
            if(std::filesystem::exists(path)&&!s.overwrite)
                throw std::runtime_error(tr("File exists. Confirm replacement first.","El archivo existe. Confirma la sustitucion."));
            const auto image=s.plan?hro_minimap::technical(s.grid):hro_minimap::classic(s.grid,sizes[s.resolution],s.water,s.markers);
            std::ofstream out(path,std::ios::binary|std::ios::trunc);
            if(!out||!hro_minimap::writeBmp(out,image))throw std::runtime_error(tr("Cannot write BMP.","No se puede escribir el BMP."));
            out.close();
            if(!out)throw std::runtime_error(tr("Cannot finish writing BMP.","No se puede finalizar el BMP."));
            s.message=std::string(tr("Saved: ","Guardado: "))+hro_minimap_path::toUtf8(std::filesystem::absolute(path));
        }catch(const std::exception& e){s.message=e.what();}
    }
    ImGui::SameLine();
    if(ImGui::Button(tr("Close","Cerrar")))ImGui::CloseCurrentPopup();
    if(!s.message.empty())ImGui::TextWrapped("%s",s.message.c_str());
    ImGui::EndPopup();
}
}
