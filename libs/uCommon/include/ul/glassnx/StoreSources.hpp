#pragma once
#include <string>
namespace ul::glassnx {
    inline constexpr int StoreSourceCount=4;
    inline bool StoreValidSlot(int slot){return slot>=0&&slot<StoreSourceCount;}
    inline std::string StoreSlotFile(int slot,const std::string &file){
        if(!StoreValidSlot(slot)||(file!="catalog.json"&&file!="source.txt"))return {};
        return slot==0?file:"slot-"+std::to_string(slot)+"-"+file;
    }
    inline int StoreDecodeSlot(const std::string &s){
        return s.size()==1&&s[0]>='0'&&s[0]<'0'+StoreSourceCount?s[0]-'0':0;
    }
}
