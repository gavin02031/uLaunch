#pragma once
#include <algorithm>
#include <cstddef>
#include <numeric>
#include <random>
#include <vector>

namespace ul::glassnx {
    // A bounded, index-only queue. The shell owns files, decoding and playback.
    class MusicQueue {
        std::vector<int> order;
        std::size_t cursor=0;
    public:
        void Clear(){order.clear();cursor=0;}
        bool Matches(std::size_t count,int current) const{
            return order.size()==count&&cursor<order.size()&&order[cursor]==current;
        }
        template<class Random>
        void Reset(std::size_t count,int current,Random &rng){
            Clear();
            if(count==0||count>512||current<0||static_cast<std::size_t>(current)>=count)return;
            order.resize(count);
            std::iota(order.begin(),order.end(),0);
            std::swap(order.front(),order[static_cast<std::size_t>(current)]);
            std::shuffle(order.begin()+1,order.end(),rng);
        }
        int Next(){
            if(order.empty()||cursor+1>=order.size())return -1;
            return order[++cursor];
        }
        int Previous(){
            if(order.empty()||cursor==0)return -1;
            return order[--cursor];
        }
        int Current() const{return order.empty()?-1:order[cursor];}
        template<class Random>
        int Restart(Random &rng){
            if(order.empty())return -1;
            const auto last=order[cursor];
            std::shuffle(order.begin(),order.end(),rng);
            if(order.size()>1&&order.front()==last)std::swap(order[0],order[1]);
            cursor=0;return order[0];
        }
    };
}
