#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ul::glassnx {
    // Merge adjacent rows with the same pixel-center circle boundary.
    template<typename Draw>
    inline void RoundedBands(int height,int radius,Draw draw){
        int start=0,previous=-1;
        for(int y=0;y<radius;++y){
            const float dy=radius-y-.5f;
            const int inset=static_cast<int>(std::ceil(radius-.5f-
                std::sqrt(static_cast<float>(radius)*radius-dy*dy)));
            if(inset==previous)continue;
            if(y>start){
                draw(start,y,previous);
                draw(height-y,height-start,previous);
            }
            start=y;previous=inset;
        }
        if(previous>0){
            draw(start,radius,previous);
            draw(height-radius,height-start,previous);
            start=radius;
        }
        if(height-start>start)draw(start,height-start,0);
    }

    // CPU rasterization performed only on cache misses. Straight-alpha RGBA.
    inline std::vector<std::uint8_t> RasterShape(int tw,int th,float w,float h,float radius,
        std::uint8_t r,std::uint8_t g,std::uint8_t b,std::uint8_t a,bool outline){
        if(tw<=0||th<=0||w<=0||h<=0)return {};
        const float rad=std::clamp(radius,0.f,std::min(w,h)*.5f);
        const float dx=w/tw,dy=h/th,aa=std::max(dx,dy);
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(tw)*th*4);
        for(int y=0;y<th;++y)for(int x=0;x<tw;++x){
            const float qx=std::abs((x+.5f)*dx-w*.5f)-(w*.5f-rad);
            const float qy=std::abs((y+.5f)*dy-h*.5f)-(h*.5f-rad);
            const float ox=std::max(0.f,qx),oy=std::max(0.f,qy);
            const float d=std::sqrt(ox*ox+oy*oy)+std::min(0.f,std::max(qx,qy))-rad;
            const float outer=std::clamp(.5f-d/aa,0.f,1.f);
            const float inner=std::clamp(.5f-(d+2.f)/aa,0.f,1.f);
            const auto p=(static_cast<std::size_t>(y)*tw+x)*4;
            pixels[p]=r;pixels[p+1]=g;pixels[p+2]=b;
            pixels[p+3]=static_cast<std::uint8_t>(std::clamp(outline?outer-inner:outer,0.f,1.f)*a+.5f);
        }
        return pixels;
    }
}
