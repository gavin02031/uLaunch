#pragma once
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <limits>
#include <cstdio>
#include <string>
#include <vector>

namespace ul::glassnx {
    struct StorageBreakdown {
        std::int64_t application=-1,patch=-1,addon=-1;
        std::int64_t Total() const {
            constexpr auto max=std::numeric_limits<std::int64_t>::max();
            if(application<0||patch<0||addon<0||application>max-patch||application+patch>max-addon)return -1;
            return application+patch+addon;
        }
    };
    struct StorageSoftware {
        std::uint64_t id;
        std::string name;
        unsigned location;
        std::int64_t internal_bytes=-1,sd_bytes=-1;
        bool named=true;
        StorageBreakdown internal_parts{},sd_parts{};
    };
    inline void SortStorage(std::vector<StorageSoftware> &items){
        std::sort(items.begin(),items.end(),[](const auto &a,const auto &b){
            return a.name==b.name?a.id<b.id:a.name<b.name;
        });
    }
    // Switchbrew documents four 0x20-byte occupied-size entities: storage ID,
    // then signed 64-bit application, patch and add-on sizes at 8/16/24.
    // Read little-endian explicitly, reject malformed/duplicate records and overflow.
    inline StorageBreakdown DecodeStorageBreakdown(const std::uint8_t *data,std::size_t len,unsigned storage){
        if(!data||len!=0x80||(storage!=4&&storage!=5))return {};
        StorageBreakdown result{};
        bool found=false;
        for(std::size_t i=0;i<len;i+=0x20){
            if(data[i]!=storage)continue;
            if(found)return {};
            found=true;
            std::int64_t values[3]{};
            constexpr auto max=static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            for(unsigned k=0;k<3;++k){
                std::uint64_t n=0;
                for(unsigned b=0;b<8;++b)n|=static_cast<std::uint64_t>(data[i+8+8*k+b])<<(8*b);
                if(n>max)return {};
                values[k]=static_cast<std::int64_t>(n);
            }
            result={values[0],values[1],values[2]};
            if(result.Total()<0)return {};
        }
        return result;
    }
    inline std::int64_t DecodeOccupiedSize(const std::uint8_t *data,std::size_t len,unsigned storage){
        return DecodeStorageBreakdown(data,len,storage).Total();
    }
    inline const StorageBreakdown &DriveParts(const StorageSoftware &item,bool sd){
        return sd?item.sd_parts:item.internal_parts;
    }
    struct StorageUsage {
        StorageBreakdown known{0,0,0};
        std::size_t unknown=0;
        bool overflow=false;
    };
    inline StorageUsage SummarizeStorage(const std::vector<StorageSoftware> &items,bool sd){
        StorageUsage usage;
        constexpr auto max=std::numeric_limits<std::int64_t>::max();
        for(const auto &item:items){
            if(!(item.location&(sd?2u:1u)))continue;
            const auto &p=DriveParts(item,sd);
            if(p.Total()<0){++usage.unknown;continue;}
            if(p.application>max-usage.known.application||p.patch>max-usage.known.patch||
                p.addon>max-usage.known.addon){usage.overflow=true;break;}
            usage.known.application+=p.application;
            usage.known.patch+=p.patch;
            usage.known.addon+=p.addon;
            if(usage.known.Total()<0){usage.overflow=true;break;}
        }
        return usage;
    }
    inline std::int64_t UnclassifiedBytes(const StorageUsage &usage,std::int64_t total,std::int64_t free){
        if(usage.overflow||total<=0||free<0||free>total)return -1;
        const auto known=usage.known.Total();
        return known<0||known>total-free?-1:total-free-known;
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
