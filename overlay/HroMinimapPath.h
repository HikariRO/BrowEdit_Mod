#pragma once
#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
namespace hro_minimap_path {
// ImGui uses UTF-8 bytes. C++20 filesystem uses char8_t for UTF-8,
// so bridge the types explicitly without deprecated u8path or CRT macros.
inline std::filesystem::path fromUtf8(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(),text.end()));
}
inline std::string toUtf8(const std::filesystem::path& path) {
    const auto text=path.u8string();
    return std::string(reinterpret_cast<const char*>(text.data()),text.size());
}
inline bool isBmp(const std::filesystem::path& path) {
    auto ext=toUtf8(path.extension());
    std::transform(ext.begin(),ext.end(),ext.begin(),[](char c){return c>='A'&&c<='Z'?char(c+32):c;});
    return ext==".bmp";
}
template<std::size_t N>
bool copyInput(char (&out)[N],std::string_view text) {
    static_assert(N>0);
    out[0]='\0';
    if(text.size()>=N)return false;
    std::copy(text.begin(),text.end(),out);
    out[text.size()]='\0';
    return true;
}
}
