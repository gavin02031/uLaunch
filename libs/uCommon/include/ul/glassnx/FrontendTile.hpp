#pragma once
#include <algorithm>
namespace ul::glassnx {
    // Keep the tile's hit rectangle stable during animation. Utility icons
    // are circular, while installed game art keeps its square aspect.
    struct FrontendTileLayout { int x,y,side,radius,label_y,label_width; };
    inline FrontendTileLayout LayoutFrontendTile(int w,int h,bool utility,float emphasis){
        emphasis=std::clamp(emphasis,0.f,1.f);
        const int reserve=utility?68:54;
        const int maximum=std::max(4,std::min(w-20,h-reserve));
        const int resting=utility?maximum*83/100:maximum*92/100;
        const int side=std::clamp(resting+static_cast<int>((maximum-resting)*emphasis),4,maximum);
        const int top=8+(maximum-side)/2;
        return {(w-side)/2,top,side,utility?side/2-1:std::max(1,side/7),h-39,std::max(1,w-18)};
    }
}
