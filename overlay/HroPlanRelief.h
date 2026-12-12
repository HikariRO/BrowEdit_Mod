#pragma once
#include <array>
#include <cmath>
#include <algorithm>
#include <vector>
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
// Reserve flat structural pads on the shared GND vertex lattice.
// All adjacent tiles see the same correction. Rock rise / wall offsets
// remain independent of the base elevation correction.
struct Pads {
    int w,h;unsigned seed;float amplitude;
    std::vector<unsigned char> locked;
    std::vector<float> correction,weight;
    Pads(int w_,int h_,unsigned seed_,float a):w(w_),h(h_),seed(seed_),amplitude(a),
        locked(std::size_t(w+1)*(h+1),0),correction(locked.size(),0),weight(locked.size(),0){}
    bool add(int x0,int y0,int x1,int y1,float& level){
        if(x0<0||y0<0||x1>w||y1>h||x0>=x1||y0>=y1)return false;
        level=elevation((x0+x1)*0.5f,(y0+y1)*0.5f,seed,amplitude);
        for(int y=y0;y<=y1;++y)for(int x=x0;x<=x1;++x){
            auto i=std::size_t(y)*(w+1)+x;
            if(locked[i]||std::abs(level-elevation(float(x),float(y),seed,amplitude))>14)return false;
        }
        // Keep separate cores disjoint; blending is deterministic and
        // does not change already locked vertices.
        for(int y=(std::max)(0,y0-8);y<=(std::min)(h,y1+8);++y)
            for(int x=(std::max)(0,x0-8);x<=(std::min)(w,x1+8);++x){
                auto i=std::size_t(y)*(w+1)+x;if(locked[i])continue;
                int dx=(std::max)({0,x0-x,x-x1}),dy=(std::max)({0,y0-y,y-y1});
                int d=(std::max)(dx,dy);
                float t=1.0f-float(d)/8.0f;
                float a=t*t*(3-2*t);
                if(d==0||a>weight[i]){
                    correction[i]=a*(level-elevation(float(x),float(y),seed,amplitude));weight[i]=a;
                }
                if(d==0)locked[i]=1;
            }
        return true;
    }
    Heights apply(int x,int y,Heights z)const{
        for(int k=0;k<4;++k)z[k]+=correction[std::size_t(y+k/2)*(w+1)+x+k%2];
        return z;
    }
};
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
