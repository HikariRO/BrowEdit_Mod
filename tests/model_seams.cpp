#include "../overlay/HroModelSeams.h"
#include <cassert>
#include <numeric>
using namespace hro_model;
int main() {
    // Triangle entirely on one side, touching a boundary: not a crossing.
    assert(crossings({1,1},{4,1},{4,3},3,3,4).empty());
    auto c=crossings({3,1},{5,1},{5,2},3,3,4);
    assert(c.size()==1&&c[0].a==0&&c[0].b==1);
    // A diagonal mesh must not glue every block inside its bounding rectangle.
    c=crossings({1,1},{10,10},{10,9},3,3,4);
    for(auto e:c)assert(!(e.a==2&&e.b==5)&&!(e.a==3&&e.b==6));
    std::vector<int> p(9);std::iota(p.begin(),p.end(),0);
    std::set<std::pair<int,int>> seams{{0,1},{4,7}};
    assert(brokenPenalty(p,3,seams)==0);
    std::swap(p[1],p[2]);assert(brokenPenalty(p,3,seams)==250000);
}
