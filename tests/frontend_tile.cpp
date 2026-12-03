#include <ul/glassnx/FrontendTile.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    for(const int w:{275,340})for(const int h:{250,270,292})for(bool utility:{false,true}){
        auto rest=LayoutFrontendTile(w,h,utility,0.f),focus=LayoutFrontendTile(w,h,utility,1.f);
        assert(rest.side<focus.side);
        assert(focus.radius<focus.side/2||focus.side%2);
        for(float t:{-1.f,0.f,.2f,.5f,1.f,2.f}){
            auto p=LayoutFrontendTile(w,h,utility,t);
            assert(p.x>=10&&p.x+p.side<=w-10);
            assert(p.y>=0&&p.y+p.side<p.label_y);
            assert(p.label_y+30<=h&&p.label_width<=w);
            assert(p.radius>0&&p.radius<p.side/2);
        }
    }
}
