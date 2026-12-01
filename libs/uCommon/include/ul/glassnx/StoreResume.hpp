#pragma once
#include <ul/glassnx/StoreParts.hpp>
namespace ul::glassnx {
    // Only a contiguous prefix is valid: a short part can only be the last present part.
    inline bool StoreResumePrefix(std::uint64_t total,const std::vector<std::uint64_t>& sizes,std::uint64_t &offset){
        const auto count=StorePartCount(total);
        if(!count||sizes.size()>count)return false;
        std::uint64_t n=0;
        for(std::size_t i=0;i<sizes.size();++i){
            const auto expected=StorePartLength(total,i);
            if(sizes[i]>expected||(i+1<sizes.size()&&sizes[i]!=expected))return false;
            n+=sizes[i];
        }
        offset=n;return true;
    }
    inline bool StoreExactRange(std::string value,std::uint64_t offset,std::uint64_t total){
        if(!offset||offset>=total)return false;
        while(!value.empty()&&(value.back()=='\r'||value.back()=='\n'||value.back()==' '||value.back()=='\t'))value.pop_back();
        const auto first=value.find_first_not_of(" \t");
        if(first==std::string::npos)return false;
        return value.substr(first)=="bytes "+std::to_string(offset)+"-"+std::to_string(total-1)+"/"+std::to_string(total);
    }
}
