#pragma once
#include <ul/glassnx/StoreCatalog.hpp>
#include <algorithm>
namespace ul::glassnx {
    constexpr std::uint64_t StorePartBytes=1ULL<<30;
    constexpr std::uint64_t StoreSingleLimit=0x7fffffffULL;
    inline bool StoreSplit(std::uint64_t size){return size>StoreSingleLimit;}
    inline std::uint64_t StorePartCount(std::uint64_t size){
        if(!size||size>StoreMaxFileBytes)return 0;
        return StoreSplit(size)?1+(size-1)/StorePartBytes:1;
    }
    inline std::uint64_t StorePartLength(std::uint64_t size,std::uint64_t index){
        if(index>=StorePartCount(size))return 0;
        return StoreSplit(size)?std::min(StorePartBytes,size-index*StorePartBytes):size;
    }
    inline std::string StorePartName(std::uint64_t index){
        auto n=std::to_string(index);
        return "part-"+std::string(n.size()<3?3-n.size():0,'0')+n;
    }
    inline std::uint64_t StoreWriteSpan(std::uint64_t size,std::uint64_t offset,std::uint64_t requested){
        if(offset>=size||!StorePartCount(size))return 0;
        const auto remain=StoreSplit(size)?StorePartBytes-offset%StorePartBytes:size-offset;
        return std::min(requested,std::min(remain,size-offset));
    }
}
