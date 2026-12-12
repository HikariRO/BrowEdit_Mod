#pragma once
#include <array>
#include <cmath>
#include <algorithm>
namespace hro_relief {
using Heights=std::array<float,4>;
// A continuous, seed-dependent height field. Each GND vertex is shared;
// max requested amplitude 30 and max derivative < 2.4 units/GND cell.
inline float elevation(float x,float y,unsigned seed,float amplitude){
    amplitude=(std::max)(0.0f,(std::min)(30.0f,amplitude));
    float a=float(seed%997)/997*6.2831853f;
    float b=float((seed/997)%991)/991*6.2831853f;
    return amplitude*(0.6f*std::sin(x*0.085f+y*0.025f+a)+
        0.4f*std::sin(y*0.075f-x*0.032f+b));
}
inline Heights cell(int x,int y,unsigned seed,float amplitude,float offset=0){
    return {elevation(float(x),float(y),seed,amplitude)+offset,
        elevation(float(x+1),float(y),seed,amplitude)+offset,
        elevation(float(x),float(y+1),seed,amplitude)+offset,
        elevation(float(x+1),float(y+1),seed,amplitude)+offset};
}
// Sample the GND plane at half-cell coordinates, matching GAT corners.
// GND's two triangles are split along the h2-h3 diagonal.
inline float sample(const Heights& h,float u,float v){
    if(u+v<=1)return h[0]+u*(h[1]-h[0])+v*(h[2]-h[0]);
    return h[3]+(1-u)*(h[2]-h[3])+(1-v)*(h[1]-h[3]);
}
inline Heights subcell(const Heights& h,int x,int y){
    float u=x*0.5f,v=y*0.5f;
    return {sample(h,u,v),sample(h,u+0.5f,v),sample(h,u,v+0.5f),sample(h,u+0.5f,v+0.5f)};
}
}
