#pragma once

#include <array>

namespace ul::glassnx {
    struct GameCenterRect {
        int x,y,w,h;
        constexpr int Right() const { return x+w; }
        constexpr int Bottom() const { return y+h; }
        constexpr bool Intersects(const GameCenterRect &b) const {
            return x<b.Right()&&b.x<Right()&&y<b.Bottom()&&b.y<Bottom();
        }
    };

    // 1920x1080 logical coordinates, scaled by the HOME renderer for handheld.
    // Numeric action IDs match GlassShell::HubAction. Touch uses these same
    // rectangles; all actions remain reachable without touching the screen.
    inline constexpr GameCenterRect GameCenterBack{76,38,258,62};
    inline constexpr GameCenterRect GameCenterHero{1020,44,824,482};
    inline constexpr GameCenterRect GameCenterStats{76,554,1768,105};
    inline constexpr GameCenterRect GameCenterFooter{76,1008,1768,58};
    inline constexpr std::array<GameCenterRect,6> GameCenterActions{{
        {76,407,342,98}, {438,407,321,98}, {76,920,870,70},
        {974,920,870,70}, {76,680,870,222}, {974,680,870,222}
    }};

    enum class GameCenterDirection { Left, Right, Up, Down };

    constexpr int MoveGameCenterFocus(int index,GameCenterDirection direction) {
        constexpr int routes[6][4]={{0,1,0,4},{0,1,1,5},{2,3,4,2},{2,3,5,3},{4,5,0,2},{4,5,1,3}};
        if(index<0||index>=static_cast<int>(GameCenterActions.size()))index=0;
        return routes[index][static_cast<int>(direction)];
    }
}
