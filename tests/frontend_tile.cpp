#include <ul/glassnx/FrontendTile.hpp>
#include <ul/glassnx/GameCenterLayout.hpp>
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

    const auto inside=[](GameCenterRect r){return r.x>=0&&r.y>=0&&r.Right()<=1920&&r.Bottom()<=1080;};
    assert(inside(GameCenterBack)&&inside(GameCenterHero)&&inside(GameCenterStats)&&inside(GameCenterFooter));
    for(unsigned i=0;i<GameCenterActions.size();++i){
        const auto a=GameCenterActions[i];
        assert(inside(a)&&a.w>=70&&a.h>=70);
        assert(!a.Intersects(GameCenterHero)&&!a.Intersects(GameCenterFooter));
        assert(!a.Intersects(GameCenterBack)&&!a.Intersects(GameCenterStats));
        for(unsigned j=i+1;j<GameCenterActions.size();++j)assert(!a.Intersects(GameCenterActions[j]));
    }
    using Dir=GameCenterDirection;
    constexpr Dir dirs[]={Dir::Left,Dir::Right,Dir::Up,Dir::Down};
    for(int start=0;start<6;++start){
        unsigned reachable=1u<<start;
        for(int round=0;round<6;++round)for(int i=0;i<6;++i)if(reachable&(1u<<i))
            for(auto dir:dirs){const int n=MoveGameCenterFocus(i,dir);assert(n>=0&&n<6);reachable|=1u<<n;}
        assert(reachable==0x3f);
    }
    assert(MoveGameCenterFocus(-1,Dir::Left)==0);
    assert(MoveGameCenterFocus(9,Dir::Right)==1);
}
