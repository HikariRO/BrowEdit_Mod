#include "../overlay/HroPlanKnowledge.h"
#include <cassert>
#include <sstream>
#include <filesystem>
#include <chrono>
int main(){
    using namespace hro_unified;
    using hro_plan::Family;
    // Technical source with special GAT values and reserved border.
    hro_minimap::Grid g{16,16,std::vector<hro_minimap::Byte>(256,1)};
    for(int y=1;y<15;++y)for(int x=1;x<15;++x)g.types[y*16+x]=0;
    g.types[3*16+3]=3;g.types[4*16+4]=2;
    auto bmp=hro_minimap::technical(g);hro_plan::Raster raster{16,16,{}};
    for(auto i:bmp.pixels)raster.pixels.push_back(bmp.palette[i]);
    auto plan=interpret(raster,8,8,hro_plan::Mode::Technical,90,{});
    assert(exactMatches(g,plan.gat)&&plan.unknown==0);
    assert(collisionBudget(Layout::Exact,20)==0&&collisionBudget(Layout::Adaptive,20)==20);
    assert(imageRequired(Layout::Exact)&&imageRequired(Layout::Adaptive)&&!imageRequired(Layout::Free));
    auto other=g;other.types[20]=1;assert(changedCells(g,other)==1&&!exactMatches(g,other));
    auto art=plan;art.roles.assign(256,hro_plan::Ground);
    for(int y=8;y<10;++y)for(int x=8;x<10;++x){art.gat.types[y*16+x]=1;art.roles[y*16+x]=hro_plan::Water;}
    assert(protectedRole(art,4,4)==hro_plan::Water);
    assert(protectedRole(art,2,2)==-1);
    for(auto family:{Family::Cavern,Family::Architecture,Family::Outdoor}){
        auto a=freePlan({},80,80,5,4,3,65,true,family,56);
        auto b=freePlan({},80,80,5,4,3,65,true,family,56);
        assert(exactMatches(a.gat,b.gat)&&hro_plan::scan(a.gat).regions==1);
    }
    using namespace hro_knowledge;
    Record r;r.name="forest_01";r.family=Family::Outdoor;r.floors={"grass.bmp"};r.walls={"stone.bmp"};
    r.sourceFloor=100;r.sourceModels=20;
    auto uv=hro_surface::full();r.surfaces.add("grass.bmp",hro_surface::Floor,uv,{200,210,220});
    r.surfaces.finalize();
    Model m;m.file="tree.rsm";m.fingerprint=123;m.halfX=5;m.halfY=5;m.context.valid=true;m.context.openness=80;
    r.models.push_back(m);
    std::stringstream stream;write(stream,r);auto copy=read(stream);
    assert(copy.name==r.name&&copy.family==r.family&&copy.floors==r.floors&&copy.models.size()==1);
    assert(copy.models[0].fingerprint==123&&copy.surfaces.finish("grass.bmp",hro_surface::Floor,0,0).color[0]==200);
    assert(!asset("../test.bmp")&&!asset("C:\\bad.rsm",true)&&!asset("backside.bmp")&&!identifier("../bad"));
    std::ostringstream bytes;write(bytes,r);
    for(const std::string& bad:{std::string("HROKN2"),bytes.str()+"garbage",bytes.str().substr(0,bytes.str().size()/2)}){
        bool failed=false;try{std::istringstream input(bad);read(input);}catch(...){failed=true;}assert(failed);
    }
    std::istringstream a("asset bits"),b("asset bits"),d("asset changed");
    auto fa=fingerprint(a),fb=fingerprint(b),fd=fingerprint(d);assert(fa&&fa==fb&&fd&&fa!=fd);
    auto dir=std::filesystem::temp_directory_path()/("hro_knowledge_test_"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    saveNew(dir,r);assert(names(dir)==std::vector<std::string>{"forest_01"});
    assert(load(dir/"forest_01.hrok").models.size()==1);
    bool refused=false;try{saveNew(dir,r);}catch(...){refused=true;}assert(refused);
    std::filesystem::remove_all(dir);
}
