#pragma once
#include <ul/glassnx/StoreCatalog.hpp>
namespace ul::glassnx {
    constexpr int BrowserSlots=4;
    inline bool BrowserUrl(const std::string &s){return s.size()<500&&StoreHttpsUrl(s);}
    inline std::string BrowserHost(const std::string &s){
        if(!BrowserUrl(s))return {};
        const auto end=s.find_first_of("/?",8);
        return s.substr(8,end==std::string::npos?end:end-8);
    }
    inline std::string BrowserBookmarkFile(int slot){
        if(slot<0||slot>=BrowserSlots)return {};
        return "browser-"+std::to_string(slot)+".txt";
    }
}
