#pragma once
// Local, versioned observations. No map coordinates, meshes, textures,
// scripts or arbitrary serialized Node components are stored.
#include "HroPlanUnified.h"
#include "HroPlanSurface.h"
#include "HroPlanContext.h"
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <locale>
#include <sstream>
#include <cstdint>
namespace hro_knowledge {
namespace fs=std::filesystem;
constexpr std::size_t MaxBytes=4*1024*1024,MaxProfiles=512,MaxModels=96;
inline bool identifier(const std::string& s){
    return !s.empty()&&s.size()<=40&&s.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")==std::string::npos;
}
inline bool asset(const std::string& s,bool model=false){
    if(s.empty()||s.size()>(model?240u:39u)||s.front()=='/'||s.front()=='\\'||s.find(':')!=std::string::npos||
        s.find("..")!=std::string::npos||s.find('"')!=std::string::npos)return false;
    for(unsigned char c:s)if(c<32||c==127||c=='?'||c=='*'||c=='<'||c=='>'||c=='|')return false;
    auto p=s.find_last_of('.');if(p==std::string::npos)return false;
    auto ext=s.substr(p);
    for(char& c:ext)if(c>='A'&&c<='Z')c=char(c+32);
    if(model)return ext==".rsm"||ext==".rsm2";
    auto slash=s.find_last_of("/\\");auto leaf=s.substr(slash==std::string::npos?0:slash+1);
    for(char& c:leaf)if(c>='A'&&c<='Z')c=char(c+32);
    return leaf!="backside.bmp"&&leaf!="black.bmp"&&(ext==".bmp"||ext==".tga"||ext==".png"||ext==".jpg");
}
struct Model {
    std::string file;
    std::uint64_t fingerprint=0;
    std::array<float,3> rotation{},scale{1,1,1};
    float halfX=0,halfY=0,offsetX=0,offsetY=0,bottomOffset=0;
    bool walkable=false;
    int siteRole=0; // 0 ordinary prop; Tree or Building for blocked lots
    hro_context::Profile context{};
};
inline bool validModel(const Model& m){
    auto bound=[](float f,float limit){return std::isfinite(f)&&std::abs(f)<=limit;};
    bool parcel=m.siteRole==hro_plan::Tree||m.siteRole==hro_plan::Building;
    if((m.siteRole!=0&&!parcel)||(parcel&&m.walkable))return false;
    if(!asset(m.file,true)||!m.fingerprint||!bound(m.halfX,parcel?90.f:17.5f)||!bound(m.halfY,parcel?90.f:17.5f)||
       m.halfX<=0||m.halfY<=0||!bound(m.offsetX,parcel?60.f:30.f)||!bound(m.offsetY,parcel?60.f:30.f)||!bound(m.bottomOffset,100))return false;
    for(float a:m.rotation)if(!bound(a,3600))return false;
    for(float a:m.scale)if(!bound(a,20)||std::abs(a)<0.001f)return false;
    for(int a:m.context.sides)if(a<0||a>100)return false;
    return m.context.openness>=0&&m.context.openness<=100;
}
struct Record {
    std::string name;
    hro_plan::Family family=hro_plan::Family::Cavern;
    std::vector<std::string> floors,walls,rocks;
    hro_surface::Library surfaces;
    std::vector<Model> models;
    int sourceFloor=0,sourceModels=0;
    hro_semantic::Purpose purpose=hro_semantic::Purpose::Auto;
    hro_semantic::Biome biome=hro_semantic::Biome::Temperate;
    std::string liquid;
};
inline void fail(){throw std::runtime_error("Biblioteca local: datos invalidos o version no compatible");}
inline void write(std::ostream& out,const Record& r){
    if(!identifier(r.name)||r.models.size()>MaxModels||int(r.family)<0||int(r.family)>2||
       r.sourceFloor<0||r.sourceFloor>16777216||r.sourceModels<0||r.sourceModels>1000000)fail();
    out.imbue(std::locale::classic());
    if(int(r.purpose)<0||int(r.purpose)>5||int(r.biome)<0||int(r.biome)>3||(!r.liquid.empty()&&!asset(r.liquid)))fail();
    out<<"HROKN2 "<<std::quoted(r.name)<<' '<<int(r.family)<<' '<<r.sourceFloor<<' '<<r.sourceModels<<' '
        <<int(r.purpose)<<' '<<int(r.biome)<<' '<<std::quoted(r.liquid)<<'\n';
    auto palette=[&](const std::vector<std::string>& p){
        std::vector<std::string> good;for(const auto& f:p)if(asset(f)&&good.size()<16)good.push_back(f);
        out<<good.size();for(const auto& f:good)out<<' '<<std::quoted(f);out<<'\n';
    };
    palette(r.floors);palette(r.walls);palette(r.rocks);
    std::size_t n=0;for(auto& it:r.surfaces.profiles)if(asset(it.first.first)&&it.second.count>0&&n<MaxProfiles)++n;
    out<<n<<'\n'<<std::setprecision(9);
    std::size_t written=0;
    for(const auto& it:r.surfaces.profiles){
        if(!asset(it.first.first)||it.second.count<=0||written>=n)continue;
        ++written;const auto& p=it.second;
        out<<std::quoted(it.first.first)<<' '<<int(it.first.second)<<' '<<p.count;
        for(auto col:p.colors)out<<' '<<col;
        out<<' '<<p.patterns.size()<<'\n';
        for(const auto& v:p.patterns){out<<v.second.count;for(float u:v.second.uv)out<<' '<<u;out<<'\n';}
    }
    out<<r.models.size()<<'\n';
    for(const auto& m:r.models){
        if(!validModel(m))fail();
        out<<std::quoted(m.file)<<' '<<m.fingerprint;
        for(float a:m.rotation)out<<' '<<a;
        for(float a:m.scale)out<<' '<<a;
        out<<' '<<m.halfX<<' '<<m.halfY<<' '<<m.offsetX<<' '<<m.offsetY<<' '<<m.bottomOffset<<' '<<m.walkable
            <<' '<<m.context.valid<<' '<<m.context.openness;
        for(int a:m.context.sides)out<<' '<<a;
        out<<' '<<m.siteRole<<'\n';
    }
    if(!out)fail();
}
inline Record read(std::istream& in){
    in.imbue(std::locale::classic());Record r;std::string magic;int family;
    if(!(in>>magic>>std::quoted(r.name)>>family>>r.sourceFloor>>r.sourceModels)||(magic!="HROKN1"&&magic!="HROKN2")||!identifier(r.name)||
       family<0||family>2||r.sourceFloor<0||r.sourceFloor>16777216||r.sourceModels<0||r.sourceModels>1000000)fail();
    r.family=static_cast<hro_plan::Family>(family);
    const bool version2=magic=="HROKN2";
    if(version2){int purpose,biome;if(!(in>>purpose>>biome>>std::quoted(r.liquid))||purpose<0||purpose>5||biome<0||biome>3||(!r.liquid.empty()&&!asset(r.liquid)))fail();
        r.purpose=static_cast<hro_semantic::Purpose>(purpose);r.biome=static_cast<hro_semantic::Biome>(biome);}

    auto palette=[&](std::vector<std::string>& p){int n;if(!(in>>n)||n<0||n>16)fail();
        for(int i=0;i<n;++i){std::string f;if(!(in>>std::quoted(f))||!asset(f))fail();p.push_back(std::move(f));}};
    palette(r.floors);palette(r.walls);palette(r.rocks);
    int n;if(!(in>>n)||n<0||n>int(MaxProfiles))fail();
    for(int i=0;i<n;++i){
        std::string f;int role,count,k;hro_surface::Profile p;
        if(!(in>>std::quoted(f)>>role>>count>>p.colors[0]>>p.colors[1]>>p.colors[2]>>k)||
            !asset(f)||role<0||role>7||count<1||count>1048576||k<1||k>128)fail();
        for(long long c:p.colors)if(c<0||c>255LL*count)fail();
        p.count=count;long long sum=0;
        for(int j=0;j<k;++j){
            hro_surface::Variant v;
            if(!(in>>v.count)||v.count<1||v.count>count)fail();
            for(float& u:v.uv)if(!(in>>u))fail();
            if(!hro_surface::validUV(v.uv)||!p.patterns.emplace(hro_surface::key(v.uv),v).second)fail();
            sum+=v.count;
        }
        if(sum>count||!r.surfaces.profiles.emplace(std::make_pair(f,static_cast<hro_surface::Role>(role)),std::move(p)).second)fail();
        r.surfaces.observations+=count;
    }
    r.surfaces.finalize();
    if(!(in>>n)||n<0||n>int(MaxModels))fail();
    for(int i=0;i<n;++i){
        Model m;int walk,context;
        if(!(in>>std::quoted(m.file)>>m.fingerprint))fail();
        for(float& a:m.rotation)if(!(in>>a))fail();
        for(float& a:m.scale)if(!(in>>a))fail();
        if(!(in>>m.halfX>>m.halfY>>m.offsetX>>m.offsetY>>m.bottomOffset>>walk>>context>>m.context.openness)||
           walk<0||walk>1||context<0||context>1)fail();
        m.walkable=walk!=0;m.context.valid=context!=0;
        for(int& a:m.context.sides)if(!(in>>a))fail();
        if(version2&&!(in>>m.siteRole))fail();
        if(!validModel(m))fail();
        r.models.push_back(std::move(m));
    }
    in>>std::ws;if(!in.eof())fail();
    return r;
}
// Content fingerprint is a change detector only; not a security signature.
// Bound per-asset I/O and reject empty/nonseekable/truncated streams.
inline std::uint64_t fingerprint(std::istream& in){
    std::uint64_t hash=14695981039346656037ull;std::size_t total=0;char buf[8192];
    while(in.read(buf,sizeof(buf))||in.gcount()){
        auto n=in.gcount();total+=std::size_t(n);if(total>16*1024*1024)return 0;
        for(std::streamsize i=0;i<n;++i){hash^=static_cast<unsigned char>(buf[i]);hash*=1099511628211ull;}
    }
    return total&&in.eof()&&!in.bad()?hash:0;
}
inline Record load(const fs::path& path){
    if(!fs::is_regular_file(path)||fs::is_symlink(path)||fs::file_size(path)>MaxBytes)fail();
    std::ifstream in(path,std::ios::binary);if(!in)fail();return read(in);
}
// Never replace an existing profile silently. A new named snapshot is
// independent, so interruption cannot destroy an existing observation.
inline void saveNew(const fs::path& directory,const Record& r){
    if(!identifier(r.name))fail();
    fs::create_directories(directory);auto target=directory/(r.name+".hrok");
    if(fs::exists(target))throw std::runtime_error("Ya existe ese perfil; elige otro nombre");
    std::ostringstream data;write(data,r);auto bytes=data.str();if(bytes.size()>MaxBytes)fail();
    std::istringstream verification(bytes);(void)read(verification);
    auto temp=directory/(r.name+".tmp");
    if(fs::exists(temp))throw std::runtime_error("Existe un temporal previo; elige otro nombre");
    try{
        std::ofstream out(temp,std::ios::binary);out.write(bytes.data(),static_cast<std::streamsize>(bytes.size()));out.close();if(!out)fail();
        if(fs::exists(target))fail();
        fs::rename(temp,target);
    }catch(...){std::error_code e;fs::remove(temp,e);throw;}
}
inline std::vector<std::string> names(const fs::path& directory){
    std::vector<std::string> out;if(!fs::exists(directory))return out;
    for(const auto& e:fs::directory_iterator(directory)){
        if(out.size()>=256)break;
        if(!e.is_regular_file()||e.is_symlink()||e.path().extension()!=".hrok")continue;
        auto name=e.path().stem().string();if(identifier(name))out.push_back(name);
    }
    std::sort(out.begin(),out.end());return out;
}
}
