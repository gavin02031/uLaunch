#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <set>
#include <utility>
namespace ul::glassnx {
    constexpr unsigned TrailerWidth=480,TrailerHeight=270,TrailerFps=10;
    constexpr unsigned TrailerMaxFrames=300,TrailerMaxFrameBytes=128*1024;
    constexpr std::uint64_t TrailerIdleMs=10000,TrailerFrameMs=100;
    // Only opt-outs are persisted. No file (including on upgraded
    // installations) means autoplay defaults to on for every title.
    using TrailerOptOuts=std::set<std::uint64_t>;
    constexpr unsigned TrailerOptOutLimit=512;
    inline bool TrailerAutoplay(const TrailerOptOuts &optOuts,std::uint64_t id){
        return optOuts.count(id)==0;
    }
    inline bool ReadTrailerOptOuts(std::FILE *fp,TrailerOptOuts &out){
        char line[32]{};
        if(!fp||!std::fgets(line,sizeof(line),fp)||std::strcmp(line,"GNXTRAILERS 1\n"))return false;
        TrailerOptOuts parsed;
        while(std::fgets(line,sizeof(line),fp)){
            if(std::strlen(line)!=17||line[16]!='\n'||parsed.size()>=TrailerOptOutLimit)return false;
            std::uint64_t id=0;
            for(unsigned i=0;i<16;++i){
                const char c=line[i];
                if((c<'0'||c>'9')&&(c<'a'||c>'f'))return false;
                id=(id<<4)|unsigned(c<='9'?c-'0':c-'a'+10);
            }
            if(!id||!parsed.insert(id).second)return false;
        }
        if(std::ferror(fp))return false;
        out=std::move(parsed);
        return true;
    }
    inline bool WriteTrailerOptOuts(std::FILE *fp,const TrailerOptOuts &optOuts){
        if(!fp||optOuts.size()>TrailerOptOutLimit||optOuts.count(0)||std::fputs("GNXTRAILERS 1\n",fp)==EOF)return false;
        for(auto id:optOuts)if(std::fprintf(fp,"%016llx\n",static_cast<unsigned long long>(id))!=17)return false;
        return true;
    }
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
