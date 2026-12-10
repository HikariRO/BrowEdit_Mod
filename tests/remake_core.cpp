#include "../overlay/HroRemakeCore.h"
#include <cassert>
#include <numeric>
using namespace hro_remake;
int main() {
    std::vector<int> layout(36), weights(36);
    std::iota(layout.begin(),layout.end(),0);
    weights[7]=30;weights[8]=30;weights[13]=30;weights[14]=10;
    assert(novelty(layout,weights,6)==0);
    std::swap(layout[7],layout[9]);std::swap(layout[8],layout[10]);
    std::swap(layout[13],layout[15]);std::swap(layout[14],layout[16]);
    assert(novelty(layout,weights,6)==0); // whole map translated
    std::swap(layout[16],layout[22]);
    assert(novelty(layout,weights,6)==10); // tiny moved region
    std::swap(layout[15],layout[21]);
    assert(novelty(layout,weights,6)==40);
    auto key=terrainKey(layout,weights);
    std::swap(layout[0],layout[1]);
    assert(terrainKey(layout,weights)==key);
    assert(minimumNovelty(10)<minimumNovelty(100));
    assert(minimumPreRepairConnectivity(10)>minimumPreRepairConnectivity(100));
    assert(edgeScore({1,1,0},{1,1,0})<edgeScore({1,1,0},{0,0,1}));
    layout[0]=layout[1];assert(novelty(layout,weights,6)==0);
}
