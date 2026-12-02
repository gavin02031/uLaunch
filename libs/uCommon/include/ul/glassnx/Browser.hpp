#pragma once
#include <ul/glassnx/StoreCatalog.hpp>
#include <algorithm>
namespace ul::glassnx {
    constexpr int BrowserSlots=4;
    inline bool BrowserUrl(const std::string &s){return s.size()<500&&s.find_first_of("\"'")==std::string::npos&&StoreHttpsUrl(s);}
    inline std::string BrowserNormalize(std::string s){
        const auto first=s.find_first_not_of(" \t\r\n");
        if(first==std::string::npos)return {};
        s=s.substr(first,s.find_last_not_of(" \t\r\n")-first+1);
        if(s.find("://")==std::string::npos)s="https://"+s;
        return BrowserUrl(s)?s:std::string{};
    }
    inline bool BrowserTransfer(const std::string &url,const std::string &size,std::string digest,StoreItem &out){
        if(!BrowserUrl(url)||size.empty()||size.size()>11||!StoreDigest(digest))return false;
        std::uint64_t bytes=0;
        for(char c:size){
            if(c<'0'||c>'9')return false;
            bytes=bytes*10+static_cast<unsigned>(c-'0');
        }
        if(bytes==0||bytes>StoreMaxFileBytes)return false;
        StoreItem item{};
        item.id="web-"+digest.substr(0,32);
        item.name="File from "+url.substr(8,url.find_first_of("/?",8)-8);
        item.name.resize(std::min<std::size_t>(128,item.name.size()));
        item.url=url;
        item.type="file";
        item.version="Unversioned";
        item.sha256=digest;
        item.bytes=bytes;
        out=std::move(item);
        return true;
    }
    constexpr std::size_t BrowserHistoryLimit=8;
    inline std::string BrowserHost(const std::string &s){
        if(!BrowserUrl(s))return {};
        const auto end=s.find_first_of("/?",8);
        return s.substr(8,end==std::string::npos?end:end-8);
    }
    // Keep only origins, never query strings, paths, or session tokens.
    inline void BrowserRemember(std::vector<std::string> &history,const std::string &url){
        auto host=BrowserHost(url);
        if(host.empty())return;
        for(auto &c:host)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        if(!host.empty()&&host.back()=='.')host.pop_back();
        if(host.empty())return;
        history.erase(std::remove(history.begin(),history.end(),host),history.end());
        history.insert(history.begin(),host);
        if(history.size()>BrowserHistoryLimit)history.resize(BrowserHistoryLimit);
    }
    inline std::string BrowserHistoryEncode(const std::vector<std::string> &history){
        std::string out;
        for(std::size_t i=0;i<history.size()&&i<BrowserHistoryLimit;++i){
            const auto &host=history[i];
            if(BrowserHost("https://"+host)==host&&!host.empty())out+=host+"\n";
        }
        return out;
    }
    inline std::vector<std::string> BrowserHistoryDecode(const std::string &data){
        std::vector<std::string> out;
        if(data.size()>4000)return out;
        std::size_t pos=0;
        while(pos<data.size()&&out.size()<BrowserHistoryLimit){
            const auto end=data.find('\n',pos);
            const auto host=data.substr(pos,end==std::string::npos?end:end-pos);
            if(!host.empty()&&BrowserHost("https://"+host)==host&&std::find(out.begin(),out.end(),host)==out.end())out.push_back(host);
            if(end==std::string::npos)break;
            pos=end+1;
        }
        return out;
    }
    inline std::string BrowserBookmarkFile(int slot){
        if(slot<0||slot>=BrowserSlots)return {};
        return "browser-"+std::to_string(slot)+".txt";
    }
}
