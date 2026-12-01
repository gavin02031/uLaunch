#pragma once
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace ul::glassnx {
    struct StorageSoftware {
        std::uint64_t id;
        std::string name;
        unsigned location;
    };
    inline void SortStorage(std::vector<StorageSoftware> &items){
        std::sort(items.begin(),items.end(),[](const auto &a,const auto &b){
            return a.name==b.name?a.id<b.id:a.name<b.name;
        });
    }
    inline std::vector<StorageSoftware> FilterStorage(const std::vector<StorageSoftware> &items,bool sd){
        std::vector<StorageSoftware> result;
        const unsigned mask=sd?2u:1u;
        for(const auto &item:items)if(item.location&mask)result.push_back(item);
        return result;
    }
    inline int StorageSelection(const std::vector<StorageSoftware> &items,std::uint64_t previous,int fallback){
        if(previous)for(std::size_t i=0;i<items.size();++i)
            if(items[i].id==previous)return static_cast<int>(i);
        return std::clamp(fallback,0,std::max(0,static_cast<int>(items.size())-1));
    }
    inline bool CanArchiveStorage(unsigned location,bool sd){
        return (location&(sd?2u:1u))!=0&&(location&~3u)==0;
    }
}
