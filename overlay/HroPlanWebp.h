#pragma once
#include "HroPlanCore.h"
#include <webp/decode.h>
#include <algorithm>
#include <cstdint>
#include <vector>
#ifdef _MSC_VER
#pragma comment(lib, "lib/webp/webpdecoder.lib")
#endif

namespace hro_plan_webp {
enum class Status { Ok, Invalid, Dimensions, Animated, Decode };
inline bool isWebp(const std::vector<std::uint8_t>& bytes) {
    return bytes.size()>=12&&std::equal(bytes.begin(),bytes.begin()+4,"RIFF")&&
        std::equal(bytes.begin()+8,bytes.begin()+12,"WEBP");
}
// A plan is a static raster. Reject animation rather than silently using
// a different frame. Check dimensions before allocating the decode buffer.
inline Status decode(const std::vector<std::uint8_t>& bytes,hro_plan::Raster& result,int& w,int& h) {
    result={};w=h=0;
    if(!isWebp(bytes))return Status::Invalid;
    WebPBitstreamFeatures features{};
    if(WebPGetFeatures(bytes.data(),bytes.size(),&features)!=VP8_STATUS_OK)return Status::Invalid;
    w=features.width;h=features.height;
    if(w<1||h<1||w>4096||h>4096)return Status::Dimensions;
    if(features.has_animation)return Status::Animated;
    const auto count=std::size_t(w)*h;
    std::vector<std::uint8_t> rgba(count*4);
    if(!WebPDecodeRGBAInto(bytes.data(),bytes.size(),rgba.data(),rgba.size(),w*4))
        return Status::Decode;
    hro_plan::Raster raster{w,h,std::vector<hro_minimap::RGB>(count)};
    for(std::size_t i=0;i<count;++i){
        const auto p=rgba.data()+4*i;
        raster.pixels[i]=p[3]<128?hro_minimap::RGB{255,0,255}:hro_minimap::RGB{p[0],p[1],p[2]};
    }
    result=std::move(raster);
    return Status::Ok;
}
}
