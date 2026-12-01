#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
namespace ul::glassnx {
    constexpr std::size_t StoreArtworkLimit=2*1024*1024;
    // Limit decoded memory before invoking the platform image decoder.
    inline bool StorePngDimensions(const std::string &b,unsigned &w,unsigned &h){
        if(b.size()<33||b.size()>StoreArtworkLimit||std::memcmp(b.data(),"\x89PNG\r\n\x1a\n",8)!=0||
            std::memcmp(b.data()+12,"IHDR",4)!=0)return false;
        const auto be=[&](std::size_t i){
            return (std::uint32_t(std::uint8_t(b[i]))<<24)|(std::uint32_t(std::uint8_t(b[i+1]))<<16)|
                (std::uint32_t(std::uint8_t(b[i+2]))<<8)|std::uint32_t(std::uint8_t(b[i+3]));
        };
        if(be(8)!=13)return false;
        w=be(16);h=be(20);
        return w>0&&h>0&&w<=1280&&h<=720;
    }
    // Split at UTF-8 codepoint boundaries; prefer word breaks.
    inline std::vector<std::string> StoreDescriptionLines(const std::string &s,std::size_t width=53,std::size_t max=5){
        std::vector<std::string> lines;
        if(!width||!max)return lines;
        std::size_t start=0;
        while(start<s.size()&&lines.size()<max){
            std::size_t end=start,last_space=std::string::npos,count=0;
            while(end<s.size()&&count<width){
                if(s[end]==' ')last_space=end;
                ++end;++count;
                while(end<s.size()&&(static_cast<unsigned char>(s[end])&0xc0)==0x80)++end;
            }
            if(end<s.size()&&s[end]!=' '&&last_space!=std::string::npos&&last_space>start)end=last_space;
            lines.push_back(s.substr(start,end-start));start=end;
            while(start<s.size()&&s[start]==' ')++start;
        }
        if(start<s.size()&&!lines.empty())lines.back()+="...";
        return lines;
    }
}
