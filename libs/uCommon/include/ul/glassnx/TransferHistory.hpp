#pragma once
#include <array>
#include <cstdint>
#include <algorithm>
#include <cmath>
namespace ul::glassnx {
    class TransferHistory {
        std::array<double,30> samples{};
        std::size_t count=0;
        std::uint64_t last_bytes=0,last_ms=0;
        bool initialized=false;
    public:
        void Reset(){samples.fill(0);count=0;last_bytes=last_ms=0;initialized=false;}
        void Update(std::uint64_t bytes,std::uint64_t ms){
            if(!initialized||bytes<last_bytes||ms<last_ms){
                Reset();initialized=true;last_bytes=bytes;last_ms=ms;return;
            }
            if(ms-last_ms<1000)return;
            const double rate=double(bytes-last_bytes)*1000.0/double(ms-last_ms);
            if(count==samples.size()){
                std::move(samples.begin()+1,samples.end(),samples.begin());samples.back()=rate;
            }else samples[count++]=rate;
            last_bytes=bytes;last_ms=ms;
        }
        std::size_t Count()const{return count;}
        double Sample(std::size_t i)const{return i<count?samples[i]:0;}
        double Peak()const{return *std::max_element(samples.begin(),samples.end());}
        double RecentRate()const{
            const auto n=std::min<std::size_t>(count,5);if(!n)return 0;
            double sum=0;for(std::size_t i=count-n;i<count;++i)sum+=samples[i];
            return sum/double(n);
        }
        std::uint64_t Eta(std::uint64_t done,std::uint64_t total)const{
            const auto rate=RecentRate();
            if(done>=total||rate<1||!std::isfinite(rate))return 0;
            return static_cast<std::uint64_t>(std::min(31536000.0,std::ceil(double(total-done)/rate)));
        }
    };
}
