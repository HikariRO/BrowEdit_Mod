#include <windows.h>
#include <browedit/BrowEdit.h>
#include <misc/cpp/imgui_stdlib.h>
#include <browedit/util/FileIO.h>
#include <browedit/gl/Texture.h>
#include <browedit/util/ResourceManager.h>
#include <browedit/Localization.h>
#include <browedit/HroPreviewCore.h>
#include <memory>
#include <algorithm>
#include <chrono>
namespace {
const char* trp(const char* en,const char* es){return i18n::spanish?es:en;}
struct Preview {
    gl::Texture* official=nullptr;
    std::unique_ptr<gl::Texture> generated;
    std::string name;
    int gw=0,gh=0;
    void clear(){
        if(official)util::ResourceManager<gl::Texture>::unload(official);
        official=nullptr;generated.reset();name.clear();gw=gh=0;
    }
    void load(const std::string& path){
        clear();name=path;
        if(path.size()<4)return;
        auto base=path.substr(0,path.size()-4);
        auto slash=base.find_last_of("/\\");
        auto leaf=base.substr(slash==std::string::npos?0:slash+1);
        // FileIO uses the legacy GRF byte representation, not UTF-8.
        const std::string legacy="data\\texture\\\xc0\xaf\xc0\xfa\xc0\xce\xc5\xcd\xc6\xe4\xc0\xcc\xbd\xba\\map\\";
        for(auto prefix:{legacy,std::string("data\\texture\\유저인터페이스\\map\\"),std::string("data\\texture\\map\\")}){
            auto file=prefix+leaf+".bmp";
            if(!util::FileIO::exists(file))continue;
            official=util::ResourceManager<gl::Texture>::load(file);
            if(official&&official->id()&&official->width>0&&official->height>0)break;
            if(official)util::ResourceManager<gl::Texture>::unload(official);
            official=nullptr;
        }
        std::unique_ptr<std::istream> in(util::FileIO::open(base+".gat"));
        if(!in)return;
        auto image=hro_preview::gat(*in);gw=image.gw;gh=image.gh;
        if(!official&&!image.rgba.empty()){
            generated=std::make_unique<gl::Texture>(image.w,image.h);
            generated->setSubImage(reinterpret_cast<char*>(image.rgba.data()),0,0,image.w,image.h);
        }
    }
    void draw(){
        auto t=official?official:generated.get();
        if(t&&t->id()){
            float scale=220.0f/float((std::max)(t->width,t->height));
            ImGui::Image((ImTextureID)(long long)t->id(),ImVec2(t->width*scale,t->height*scale));
            ImGui::TextWrapped("%s",official?trp("Client minimap","Minimapa del cliente"):trp("GAT layout (not a 3D render)","Plano GAT (no es un render 3D)"));
        }else ImGui::TextWrapped("%s",trp("No preview available","Vista previa no disponible"));
        if(gw&&gh)ImGui::Text("GAT: %d x %d",gw,gh);
    }
};
}
void BrowEdit::openWindow(){
    static Preview preview;
    static std::string selected,lastFilter;
    static auto changed=std::chrono::steady_clock::now();
    if(windowData.openJustVisible)ImGui::OpenPopup("Open Map");
    auto center=ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center,ImGuiCond_Appearing,ImVec2(0.5f,0.5f));
    ImGui::SetNextWindowSize(ImVec2(860,560),ImGuiCond_Appearing);
    if(ImGui::BeginPopupModal("Open Map",0,ImGuiWindowFlags_NoDocking)){
        auto select=[&](const std::string& m){
            if(selected!=m){selected=m;changed=std::chrono::steady_clock::now();}
        };
        auto first=[&](){
            selected.clear();
            for(const auto& m:windowData.openFiles)if(m.find(windowData.openFilter)!=std::string::npos){selected=m;break;}
            changed=std::chrono::steady_clock::now();
        };
        if(windowData.openJustVisible){preview.clear();first();ImGui::SetKeyboardFocusHere();}
        windowData.openJustVisible=false;
        ImGui::Text("%s",trp("Filter","Filtro"));
        ImGui::SetNextItemWidth(-1);
        bool enter=ImGui::InputText("##filter",&windowData.openFilter,ImGuiInputTextFlags_EnterReturnsTrue);
        if(lastFilter!=windowData.openFilter){lastFilter=windowData.openFilter;first();}
        std::string open;
        ImGui::Text("%s",trp("Recent files","Archivos recientes"));
        if(ImGui::BeginListBox("##Recent",ImVec2(-1,85))){
            for(const auto& m:config.recentFiles){
                if(ImGui::Selectable(m.c_str(),selected==m))select(m);
                if(ImGui::IsItemClicked(0)&&ImGui::IsMouseDoubleClicked(0))open=m;
            }
            ImGui::EndListBox();
        }
        float height=(std::max)(120.0f,ImGui::GetContentRegionAvail().y-42);
        if(ImGui::BeginListBox("##Files",ImVec2((std::max)(150.0f,ImGui::GetContentRegionAvail().x-250),height))){
            for(std::size_t i=0;i<windowData.openFiles.size();++i){
                const auto& m=windowData.openFiles[i];
                if(m.find(windowData.openFilter)==std::string::npos)continue;
                if(ImGui::Selectable(m.c_str(),selected==m)){select(m);windowData.openFileSelected=i;}
                if(ImGui::IsItemClicked(0)&&ImGui::IsMouseDoubleClicked(0))open=m;
            }
            ImGui::EndListBox();
        }
        ImGui::SameLine();
        ImGui::BeginGroup();
        ImGui::Text("%s",trp("Preview","Vista previa"));
        if(selected.empty())ImGui::TextWrapped("%s",trp("Select a map","Selecciona un mapa"));
        else if(preview.name!=selected&&std::chrono::steady_clock::now()-changed<std::chrono::milliseconds(180))
            ImGui::TextUnformatted("...");
        else {
            if(preview.name!=selected)preview.load(selected);
            preview.draw();
        }
        ImGui::EndGroup();
        if(ImGui::Button(trp("Open","Abrir"))||enter)open=selected;
        ImGui::SameLine();
        bool cancel=ImGui::Button(trp("Cancel","Cancelar"));
        if(!open.empty()&&util::FileIO::exists(open)){
            preview.clear();loadMap(open);ImGui::CloseCurrentPopup();
        }else if(cancel){preview.clear();ImGui::CloseCurrentPopup();}
        ImGui::EndPopup();
    }
}
void BrowEdit::showOpenWindow(){
    windowData.openFiles=util::FileIO::listAllFiles();
    auto& files=windowData.openFiles;
    files.erase(std::remove_if(files.begin(),files.end(),[](const std::string& m){
        return m.size()<4||m.substr(m.size()-4)!=".rsw";
    }),files.end());
    std::sort(files.begin(),files.end());files.erase(std::unique(files.begin(),files.end()),files.end());
    windowData.openFileSelected=0;windowData.openJustVisible=true;
    ImGui::OpenPopup("Open Map");
}
