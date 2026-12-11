#include "../overlay/HroMinimapPath.h"
#include <cassert>
#include <fstream>
int main(){
    using namespace hro_minimap_path;
    const std::string name="minimapa_\xc3\xb1_\xe6\xb0\xb4.BMP";
    const auto p=fromUtf8(name);
    assert(toUtf8(p)==name&&isBmp(p));
    assert(!isBmp(fromUtf8("map.bmp.png")));
    assert(fromUtf8("").empty());
    char input[8]{};
    assert(copyInput(input,"map.bmp")&&std::string(input)=="map.bmp");
    assert(!copyInput(input,"long.bmp")&&input[0]=='\0');
    assert(copyInput(input,"a")&&std::string(input)=="a");
    const auto tmp=std::filesystem::temp_directory_path()/p;
    {std::ofstream out(tmp,std::ios::binary);assert(out);out<<"BM";out.close();assert(out);}
    assert(std::filesystem::exists(tmp));
    assert(std::filesystem::remove(tmp));
}
