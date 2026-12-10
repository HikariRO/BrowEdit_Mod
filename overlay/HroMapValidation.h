#pragma once
#include "HroMapValidationCore.h"
#include "Localization.h"
#include "Map.h"
#include "Node.h"
#include "components/Gnd.h"
#include "components/Gat.h"
#include "components/Rsw.h"
#include "util/FileIO.h"
#include <imgui.h>
#include <sstream>
#include <cstdint>
#include <string>
#include <unordered_set>

namespace hro_validation {
inline const char* tr(const char* en,const char* es) { return i18n::spanish ? es : en; }
struct Issue {
    const char* en;
    const char* es;
    bool error;
    Count count;
};
struct Report {
    std::string name;
    int gw=0,gh=0,aw=0,ah=0;
    Scan navigation;
    std::vector<Issue> issues;
    std::vector<std::string> missing;
    void add(const char* en,const char* es,bool error,const Count& count) {
        if(count.total) issues.push_back({en,es,error,count});
    }
};
inline Count one() { Count c; c.add(); return c; }
template<class Grid> inline bool complete(Grid* g) {
    if(!g || g->width<=0 || g->height<=0 ||
       g->cubes.size()!=std::size_t(g->width)) return false;
    for(const auto& col:g->cubes) {
        if(col.size()!=std::size_t(g->height)) return false;
        for(auto c:col) if(!c) return false;
    }
    return true;
}
inline bool finite4(const float* h) {
    for(int i=0;i<4;++i) if(!std::isfinite(h[i])) return false;
    return true;
}
inline float mean4(const float* h) { return h[0]/4+h[1]/4+h[2]/4+h[3]/4; }
inline bool validTile(Gnd* g,int i) {
    return i>=0 && std::size_t(i)<g->tiles.size() && g->tiles[i];
}
inline Report validate(Map* map) {
    Report r;
    if(!map || !map->rootNode) return r;
    r.name=map->name;
    auto g=map->rootNode->getComponent<Gnd>();
    auto a=map->rootNode->getComponent<Gat>();
    auto rsw=map->rootNode->getComponent<Rsw>();
    if(!rsw) r.add("Missing RSW component","Falta el componente RSW",true,one());
    if(!complete(g)) r.add("Missing or incomplete GND grid","Rejilla GND ausente o incompleta",true,one());
    if(!complete(a)) r.add("Missing or incomplete GAT grid","Rejilla GAT ausente o incompleta",true,one());
    if(!complete(g) || !complete(a)) return r;
    r.gw=g->width; r.gh=g->height; r.aw=a->width; r.ah=a->height;
    if(std::int64_t(a->width)!=std::int64_t(g->width)*2 ||
       std::int64_t(a->height)!=std::int64_t(g->height)*2) {
        r.add("GAT dimensions must be twice GND","GAT debe medir el doble que GND",true,one());
        return r;
    }
    if(std::uint64_t(a->width)*a->height>16000000) {
        r.add("Grid exceeds validator safety limit (16M cells)","Rejilla supera el limite del validador (16M celdas)",true,one()); return r;
    }
    Count invalidTile,invalidTexture,invalidLightmap,invalidGndHeight,holes,wallPass,heightMismatch;
    Count missingResources,objectBounds,objectVoid,objectHeight,objectInvalid;
    std::unordered_set<std::string> checked;
    auto resource=[&](const std::string& path) {
        if(!checked.insert(path).second) return;
        if(!util::FileIO::exists(path)) {
            missingResources.add();
            if(r.missing.size()<40) r.missing.push_back(util::iso_8859_1_to_utf8(path));
        }
    };
    auto ground=[&](int x,int y) { return validTile(g,g->cubes[x][y]->tileUp); };
    for(int y=0;y<g->height;++y) for(int x=0;x<g->width;++x) {
        auto c=g->cubes[x][y];
        if(!finite4(c->heights)) invalidGndHeight.add(x*2,y*2);
        for(int id:c->tileIds) {
            if(id==-1) continue;
            if(!validTile(g,id)) { invalidTile.add(x*2,y*2); continue; }
            auto t=g->tiles[id];
            if(t->textureIndex<0 || std::size_t(t->textureIndex)>=g->textures.size() || !g->textures[t->textureIndex])
                invalidTexture.add(x*2,y*2);
            else resource("data\\texture\\"+g->textures[t->textureIndex]->file);
            if(t->lightmapIndex<-1 || (t->lightmapIndex>=0 &&
               (std::size_t(t->lightmapIndex)>=g->lightmaps.size() || !g->lightmaps[t->lightmapIndex])))
                invalidLightmap.add(x*2,y*2);
        }
        if(c->tileUp==-1 && x>0 && y>0 && x+1<g->width && y+1<g->height &&
           ground(x-1,y) && ground(x+1,y) && ground(x,y-1) && ground(x,y+1)) holes.add(x*2,y*2);
        // GND wall faces are visual; report only when both GAT sides are passable
        // and the wall has a real vertical height.
        if(x+1<g->width && validTile(g,c->tileSide)) {
            auto n=g->cubes[x+1][y];
            if(std::abs(c->h2-n->h1)>2 || std::abs(c->h4-n->h3)>2)
                for(int k=0;k<2;++k) if(walkable(a->cubes[x*2+1][y*2+k]->gatType) &&
                    walkable(a->cubes[x*2+2][y*2+k]->gatType)) wallPass.add(x*2+1,y*2+k);
        }
        if(y+1<g->height && validTile(g,c->tileFront)) {
            auto n=g->cubes[x][y+1];
            if(std::abs(c->h3-n->h1)>2 || std::abs(c->h4-n->h2)>2)
                for(int k=0;k<2;++k) if(walkable(a->cubes[x*2+k][y*2+1]->gatType) &&
                    walkable(a->cubes[x*2+k][y*2+2]->gatType)) wallPass.add(x*2+k,y*2+1);
        }
    }
    std::vector<Cell> cells(std::size_t(a->width)*a->height);
    for(int y=0;y<a->height;++y) for(int x=0;x<a->width;++x) {
        auto gc=a->cubes[x][y]; auto terrain=g->cubes[x/2][y/2];
        auto& c=cells[std::size_t(y)*a->width+x];
        c.type=gc->gatType; c.ground=ground(x/2,y/2);
        c.finite=finite4(gc->heights); c.height=mean4(gc->heights);
        if(c.ground && c.finite && finite4(terrain->heights) && walkable(c.type)) {
            // Compare against the terrain's range rather than assuming a flat tile.
            float lo=terrain->h1,hi=lo;
            for(float v:terrain->heights) { lo=(std::min)(lo,v); hi=(std::max)(hi,v); }
            if(c.height<lo-10 || c.height>hi+10) heightMismatch.add(x,y);
        }
    }
    r.navigation=scan(a->width,a->height,cells);
    map->rootNode->traverse([&](Node* n) {
        auto model=n->getComponent<RswModel>();
        auto obj=n->getComponent<RswObject>();
        if(!model || !obj) return;
        resource("data\\model\\"+util::utf8_to_iso_8859_1(model->fileName));
        auto p=obj->position;
        if(!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) {objectInvalid.add();return;}
        float fx=(p.x+g->width*5.0f)/10.0f, fy=(p.z+g->height*5.0f)/10.0f;
        if(fx<0 || fy<0 || fx>=g->width || fy>=g->height) {objectBounds.add();return;}
        int x=int(fx),y=int(fy);
        auto c=g->cubes[x][y];
        if(!ground(x,y)) {objectVoid.add(x*2,y*2);return;}
        if(finite4(c->heights) && std::abs(p.y-mean4(c->heights))>30)
            objectHeight.add(x*2,y*2);
    });
    r.add("Invalid GND tile references","Referencias de baldosas GND invalidas",true,invalidTile);
    r.add("Invalid texture references","Referencias de texturas invalidas",true,invalidTexture);
    r.add("Invalid lightmap references","Referencias de lightmaps invalidas",true,invalidLightmap);
    r.add("Invalid GND heights","Alturas GND invalidas",true,invalidGndHeight);
    r.add("Unknown GAT types","Tipos GAT desconocidos",true,r.navigation.invalidType);
    r.add("Invalid GAT heights","Alturas GAT invalidas",true,r.navigation.invalidHeight);
    if(!r.navigation.walk) r.add("No playable GAT cells","No hay celdas GAT transitables",true,one());
    r.add("Walkable GAT without visible GND (check model bridges)","GAT transitable sin GND visible (revisar puentes de modelos)",false,r.navigation.noGround);
    if(r.navigation.regions>1) {
        Count c;c.total=r.navigation.regions;c.samples=r.navigation.regionSamples;
        r.add("Separate visible walkable regions","Regiones transitables visibles separadas",false,c);
    }
    r.add("Single-cell isolated regions","Regiones aisladas de una celda",false,r.navigation.isolated);
    r.add("Large GAT height steps","Desniveles GAT pronunciados",false,r.navigation.steep);
    r.add("GAT height outside GND range","Altura GAT fuera del rango GND",false,heightMismatch);
    r.add("Visible walls with open GAT on both sides","Paredes visibles con GAT abierto a ambos lados",false,wallPass);
    r.add("Small enclosed ground holes","Huecos de suelo rodeados de terreno",false,holes);
    r.add("Missing texture/model files in loaded resources","Texturas/modelos no encontrados en recursos cargados",false,missingResources);
    r.add("Invalid model position","Posicion de modelo invalida",true,objectInvalid);
    r.add("Model origin outside map","Origen de modelo fuera del mapa",false,objectBounds);
    r.add("Model origin above empty terrain","Origen de modelo sobre terreno vacio",false,objectVoid);
    r.add("Model origin far from ground height","Origen de modelo alejado de la altura del suelo",false,objectHeight);
    return r;
}
inline Report& report() { static Report r;return r; }
inline bool& pending() { static bool p=false;return p; }
inline void menu(Map* map) {
    if(ImGui::MenuItem(tr("Validate map...","Validar mapa..."),nullptr,false,map!=nullptr)) {
        report()=validate(map);pending()=true;
    }
}
inline std::string asText(const Report& r) {
    std::ostringstream s;
    s<<tr("Map validation: ","Validacion de mapa: ")<<r.name<<"\nGND "<<r.gw<<" x "<<r.gh<<" | GAT "<<r.aw<<" x "<<r.ah<<"\n";
    s<<tr("Walkable / visible: ","Transitables / visibles: ")<<r.navigation.walk<<" / "<<r.navigation.visibleWalk<<"\n";
    s<<tr("Regions / largest: ","Regiones / mayor: ")<<r.navigation.regions<<" / "<<r.navigation.largest<<"\n";
    for(const auto& i:r.issues) {
        s<<(i.error?"[ERROR] ":tr("[WARNING] ","[AVISO] "))<<tr(i.en,i.es)<<": "<<i.count.total;
        for(const auto& p:i.count.samples) s<<" ("<<p.x<<","<<p.y<<")";
        s<<"\n";
    }
    for(const auto& m:r.missing) s<<m<<"\n";
    return s.str();
}
inline void draw() {
    const char* popup=tr("Map validation###hro_map_validation","Validacion del mapa###hro_map_validation");
    if(pending()) {ImGui::OpenPopup(popup);pending()=false;}
    if(!ImGui::IsPopupOpen(popup)) return;
    ImGui::SetNextWindowSize(ImVec2(720,580),ImGuiCond_FirstUseEver);
    if(ImGui::BeginPopupModal(popup,nullptr,ImGuiWindowFlags_NoSavedSettings)) {
        const auto& r=report();
        ImGui::TextUnformatted(r.name.c_str());
        ImGui::Text("GND %d x %d   |   GAT %d x %d",r.gw,r.gh,r.aw,r.ah);
        ImGui::Text("%s: %zu / %zu",tr("Walkable / visible","Transitables / visibles"),r.navigation.walk,r.navigation.visibleWalk);
        double percent=r.navigation.visibleWalk?100.0*r.navigation.largest/r.navigation.visibleWalk:0.0;
        ImGui::Text("%s: %zu   |   %s: %.1f%%",tr("Regions","Regiones"),r.navigation.regions,tr("Largest region","Region mayor"),percent);
        std::size_t errors=0,warnings=0;
        for(const auto& i:r.issues) {if(i.error)++errors;else ++warnings;}
        ImGui::Text("%s: %zu   |   %s: %zu",tr("Error categories","Categorias de error"),errors,tr("Warning categories","Categorias de aviso"),warnings);
        ImGui::TextWrapped("%s",tr("Read-only snapshot. Warnings can be intentional (bridges, cliffs, elevated models). Coordinates use the editor GAT grid, not server coordinates. Reopen to rescan.",
            "Analisis de solo lectura. Los avisos pueden ser intencionados (puentes, desniveles, modelos elevados). Coordenadas GAT del editor, no del servidor. Reabrir para actualizar."));
        ImGui::Separator();
        ImGui::BeginChild("##validation_results",ImVec2(0,-ImGui::GetFrameHeightWithSpacing()*2),true);
        if(r.issues.empty()) ImGui::TextUnformatted(tr("No issues detected by the available checks.","No se han detectado incidencias en las comprobaciones disponibles."));
        for(const auto& i:r.issues) {
            ImGui::TextColored(i.error?ImVec4(1,.35f,.35f,1):ImVec4(1,.75f,.25f,1),"%s: %zu",i.error?"ERROR":tr("WARNING","AVISO"),i.count.total);
            ImGui::TextWrapped("%s",tr(i.en,i.es));
            if(!i.count.samples.empty()) {
                std::ostringstream s; for(const auto& p:i.count.samples) s<<"("<<p.x<<","<<p.y<<") ";
                ImGui::TextWrapped("%s",s.str().c_str());
            }
            ImGui::Separator();
        }
        if(!r.missing.empty()) {
            ImGui::TextUnformatted(tr("Missing resources (first 40)","Recursos no encontrados (primeros 40)"));
            for(const auto& m:r.missing) ImGui::TextWrapped("%s",m.c_str());
        }
        ImGui::EndChild();
        if(ImGui::Button(tr("Copy report","Copiar informe"))) { auto s=asText(r); ImGui::SetClipboardText(s.c_str()); }
        ImGui::SameLine();
        if(ImGui::Button(tr("Close","Cerrar"))) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}
}
