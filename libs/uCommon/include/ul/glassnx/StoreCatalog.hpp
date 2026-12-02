#pragma once
#include <cstdint>
#include <set>
#include <string>
#include <vector>
#include <utility>

namespace ul::glassnx {
    constexpr std::size_t StoreMaxCatalogBytes=512*1024;
    constexpr std::size_t StoreMaxItems=512;
    constexpr std::uint64_t StoreMaxFileBytes=64ULL*1024*1024*1024;
    struct StoreItem {
        std::string id,name,type,version,description,sha256,url,artwork;
        std::uint64_t bytes=0;
    };
    struct StoreCatalog {
        std::string name;
        std::vector<StoreItem> items;
    };
    inline bool StoreHttpsUrl(const std::string &s){
        if(s.size()>2048||s.rfind("https://",0)!=0)return false;
        const auto end=s.find_first_of("/?",8);
        const auto host=s.substr(8,end==std::string::npos?end:end-8);
        if(host.empty()||host.front()=='.'||host.back()=='.')return false;
        for(unsigned char c:host)if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'))return false;
        for(unsigned char c:s)if(c<=32||c>=127||c=='\\'||c=='#')return false;
        return true;
    }
    inline bool StoreSafeId(const std::string &s){
        if(s.empty()||s.size()>64)return false;
        for(unsigned char c:s)if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return false;
        return true;
    }
    inline bool StoreDigest(std::string &s){
        if(s.size()!=64)return false;
        for(char &c:s){
            if(c>='A'&&c<='F')c=char(c-'A'+'a');
            if(!((c>='0'&&c<='9')||(c>='a'&&c<='f')))return false;
        }
        return true;
    }
    inline bool StoreBoundedJson(const std::string &s){
        if(s.empty()||s.size()>StoreMaxCatalogBytes)return false;
        unsigned depth=0;bool quoted=false,escaped=false;
        for(char c:s){
            if(quoted){
                if(escaped)escaped=false;
                else if(c=='\\')escaped=true;
                else if(c=='"')quoted=false;
            }else if(c=='"')quoted=true;
            else if(c=='{'||c=='['){if(++depth>12)return false;}
            else if(c=='}'||c==']'){if(!depth)return false;--depth;}
        }
        return depth==0&&!quoted&&!escaped;
    }
    // Json is the repository's pinned nlohmann type; parse without exceptions.
    // Never log catalog URLs or include them in error messages.
    template<class Json>
    bool ParseStoreCatalog(const std::string &body,StoreCatalog &out,std::string &error){
        error="Invalid catalog";
        if(!StoreBoundedJson(body))return false;
        const auto j=Json::parse(body,nullptr,false);
        if(!j.is_object()||!j.contains("version")||!j["version"].is_number_integer()||j["version"]!=1||
            !j.contains("items")||!j["items"].is_array()||j["items"].size()>StoreMaxItems)return false;
        auto field=[](const Json &o,const char *key,std::string &dest,std::size_t max,bool optional=false){
            if(!o.contains(key))return optional;
            if(!o[key].is_string())return false;
            dest=o[key].template get<std::string>();
            if(dest.size()>max||(!optional&&dest.empty()))return false;
            for(unsigned char c:dest)if(c<32||c==127)return false;
            return true;
        };
        StoreCatalog result;
        if(!field(j,"name",result.name,96))return false;
        std::set<std::string> ids;
        for(const auto &entry:j["items"]){
            StoreItem item;
            if(!entry.is_object()||!field(entry,"id",item.id,64)||!StoreSafeId(item.id)||!ids.insert(item.id).second||
               !field(entry,"name",item.name,128)||!field(entry,"type",item.type,24)||
               (item.type!="homebrew"&&item.type!="backup"&&item.type!="media"&&item.type!="file")||
               !field(entry,"version",item.version,48)||!field(entry,"description",item.description,512,true)||
               !field(entry,"sha256",item.sha256,64)||!StoreDigest(item.sha256)||
               !field(entry,"url",item.url,2048)||!StoreHttpsUrl(item.url)||
               !field(entry,"artwork",item.artwork,2048,true)||(!item.artwork.empty()&&!StoreHttpsUrl(item.artwork))||
               !entry.contains("bytes")||!entry["bytes"].is_number_unsigned()){
                error="Invalid or duplicate catalog item";return false;
            }
            item.bytes=entry["bytes"].template get<std::uint64_t>();
            if(!item.bytes||item.bytes>StoreMaxFileBytes){error="Invalid item size";return false;}
            result.items.push_back(std::move(item));
        }
        out=std::move(result);error.clear();return true;
    }
}
