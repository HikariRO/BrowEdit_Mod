#include "../overlay/HroSearchCore.h"
#include <cassert>
// Windows headers define near and far as legacy memory-model macros.
#define near
#define far
using namespace hro_search;
int main() {
    std::vector<int> weights(20,10);std::vector<Link> links;
    for(int i=0;i<19;++i)links.push_back({i,i+1,100,false});
    auto p=partition(weights,links,6);
    assert(p.groups.size()>=4 && p.maxNovelty>=55);
    int seen=0;for(auto& g:p.groups){assert(g.size()<=9);seen+=int(g.size());}assert(seen==20);
    for(int i=0;i<18;++i)links[i].fixed=true;
    p=partition(weights,links,6);assert(p.maxNovelty==5);
    Budget b{3};assert(b.take(2));assert(!b.take(2));assert(!b.take());
    auto f=fit({1,0,0,0,0,0},{0,0,0,1,0,0},{1,1,1},{1,1,1});
    assert(f.ground==3&&f.open==0&&f.nearbyMatches==1);
    f=fit({1,0},{1,0},{1},{1});assert(f.open==1&&f.score<0);
}
