#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

namespace ul::glassnx {
    struct StorageSoftware {
        std::uint64_t id;
        std::string name;
        unsigned location;
        std::int64_t internal_bytes=-1,sd_bytes=-1;
        bool named=true;
    };
    inline void SortStorage(std::vector<StorageSoftware> &items){
        std::sort(items.begin(),items.end(),[](const auto &a,const auto &b){
            return a.name==b.name?a.id<b.id:a.name<b.name;
        });
    }
    // Switchbrew documents four 0x20-byte occupied-size entities: storage ID,
    // then signed 64-bit application, patch and add-on sizes at 8/16/24.
    // Read little-endian explicitly, reject malformed/duplicate records and overflow.
    inline std::int64_t DecodeOccupiedSize(const std::uint8_t *data,std::size_t len,unsigned storage){
        if(!data||len!=0x80||(storage!=4&&storage!=5))return -1;
        std::int64_t result=-1;
        for(std::size_t i=0;i<len;i+=0x20){
            if(data[i]!=storage)continue;
            if(result!=-1)return -1;
            std::uint64_t total=0;
            constexpr auto max=static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            for(std::size_t offset=8;offset<=24;offset+=8){
                std::uint64_t n=0;
                for(unsigned b=0;b<8;++b)n|=static_cast<std::uint64_t>(data[i+offset+b])<<(8*b);
                if(n>max-total)return -1;
                total+=n;
            }
            result=static_cast<std::int64_t>(total);
        }
        return result;
    }
    inline std::int64_t DriveBytes(const StorageSoftware &item,bool sd){
        return sd?item.sd_bytes:item.internal_bytes;
    }
    inline std::string FormatStorageBytes(std::int64_t bytes){
        if(bytes<0)return "Size unavailable";
        char text[48]{};
        if(bytes>=1073741824)std::snprintf(text,sizeof(text),"%.2f GiB",double(bytes)/1073741824.0);
        else if(bytes>=1048576)std::snprintf(text,sizeof(text),"%.1f MiB",double(bytes)/1048576.0);
        else if(bytes>=1024)std::snprintf(text,sizeof(text),"%.1f KiB",double(bytes)/1024.0);
        else std::snprintf(text,sizeof(text),"%lld B",static_cast<long long>(bytes));
        return text;
    }
    inline std::vector<StorageSoftware> FilterStorage(const std::vector<StorageSoftware> &items,bool sd){
        std::vector<StorageSoftware> result;
        const unsigned mask=sd?2u:1u;
        for(const auto &item:items)if(item.location&mask)result.push_back(item);
        std::stable_sort(result.begin(),result.end(),[sd](const auto &a,const auto &b){return DriveBytes(a,sd)>DriveBytes(b,sd);});
        return result;
    }
    inline int StorageSelection(const std::vector<StorageSoftware> &items,std::uint64_t previous,int fallback){
        if(previous)for(std::size_t i=0;i<items.size();++i)
            if(items[i].id==previous)return static_cast<int>(i);
        return std::clamp(fallback,0,std::max(0,static_cast<int>(items.size())-1));
    }
    inline std::int64_t FreedStorageBytes(std::int64_t before,std::int64_t after){
        return before<0||after<before?-1:after-before;
    }
    inline bool CanArchiveStorage(unsigned location,bool sd){
        return (location&(sd?2u:1u))!=0&&(location&~3u)==0;
    }
    inline bool CanRemoveSoftware(const StorageSoftware &item,bool sd){
        return item.named&&!item.name.empty()&&CanArchiveStorage(item.location,sd)&&DriveBytes(item,sd)>0;
    }
}
