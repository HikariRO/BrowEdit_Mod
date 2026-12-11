#include "../overlay/HroPlanWebp.h"
#include <cassert>
int main(){
    using namespace hro_plan_webp;
    using hro_minimap::RGB;
    // 3x2 original lossless RGBA fixture. Rows and transparency verified.
    const std::vector<std::uint8_t> bytes={82,73,70,70,66,0,0,0,87,69,66,80,86,80,56,76,53,0,0,0,47,2,64,0,16,47,64,144,109,51,141,77,240,254,4,215,32,200,182,25,199,204,71,120,140,19,100,219,140,99,232,3,188,198,231,63,0,156,231,82,219,88,64,32,64,153,42,60,20,209,255,184,11,0};
    hro_plan::Raster r;
    int w=0,h=0;
    assert(isWebp(bytes));
    assert(decode(bytes,r,w,h)==Status::Ok&&w==3&&h==2);
    assert(hro_plan::valid(r));
    assert((r.pixels==std::vector<RGB>{{25,25,25},{153,153,153},{255,0,0},{0,128,255},{255,0,255},{255,255,255}}));
    auto plan=hro_plan::convert(r,6,4,hro_plan::Mode::Classic,90);
    assert(hro_plan::scan(plan.gat).cells>0);
    auto truncated=bytes;truncated.resize(12);
    assert(decode(truncated,r,w,h)!=Status::Ok&&!hro_plan::valid(r));
    assert(!isWebp({0,1,2})&&decode({},r,w,h)==Status::Invalid);
}
