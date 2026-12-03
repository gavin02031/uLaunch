#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
namespace ul::glassnx {
    constexpr unsigned TrailerWidth=480,TrailerHeight=270,TrailerFps=10;
    constexpr unsigned TrailerMaxFrames=300,TrailerMaxFrameBytes=128*1024;
    constexpr std::uint64_t TrailerIdleMs=10000,TrailerFrameMs=100;
    inline std::uint32_t TrailerLE(const unsigned char *p){
        return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
    }
    inline unsigned TrailerHeader(const unsigned char *p,std::size_t size){
        if(!p||size!=12||std::memcmp(p,"GNXTR1\r\n",8)!=0)return 0;
        const auto n=TrailerLE(p+8);
        return n&&n<=TrailerMaxFrames?n:0;
    }
    inline bool TrailerReady(std::uint64_t idleMs,bool eligible,bool available,bool attempted){
        return eligible&&available&&!attempted&&idleMs>=TrailerIdleMs;
    }
    inline bool TrailerJpeg(const unsigned char *p,std::size_t n){
        // Reject non-baseline, wrong dimensions, and truncated headers before
        // allowing SDL_image to allocate a decoded surface.
        if(!p||n<8||n>TrailerMaxFrameBytes||p[0]!=0xff||p[1]!=0xd8||p[n-2]!=0xff||p[n-1]!=0xd9)return false;
        std::size_t i=2;
        while(i+4<=n){
            if(p[i++]!=0xff)return false;
            while(i<n&&p[i]==0xff)++i;
            if(i>=n)return false;
            const auto marker=p[i++];
            if(marker==0xd9||marker==0xda||marker==0||i+2>n)return false;
            const std::size_t len=(std::size_t(p[i])<<8)|p[i+1];
            if(len<2||len>n-i)return false;
            if(marker==0xc0){
                return len>=8&&p[i+2]==8&&((unsigned(p[i+3])<<8)|p[i+4])==TrailerHeight&&
                    ((unsigned(p[i+5])<<8)|p[i+6])==TrailerWidth&&p[i+7]==3&&len==17;
            }
            if((marker>=0xc1&&marker<=0xcf)&&marker!=0xc4&&marker!=0xc8&&marker!=0xcc)return false;
            i+=len;
        }
        return false;
    }
}
