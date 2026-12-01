#include <json.hpp>
#include <ul/glassnx/StoreCatalog.hpp>
#include <cassert>
using namespace ul::glassnx;
using Json=nlohmann::json;
int main(){
    StoreCatalog c;std::string e;
    Json item={{"id","demo"},{"name","Demo"},{"type","homebrew"},{"version","1.0"},{"bytes",1024u},{"sha256",std::string(64,'A')},{"url","https://example.org/demo.nro"}};
    Json j={{"version",1},{"name","Local test catalog"},{"items",Json::array({item})}};
    assert(ParseStoreCatalog<Json>(j.dump(),c,e)&&c.items.size()==1&&c.items[0].sha256==std::string(64,'a'));
    for(const auto *url:{"http://example.org/a","https://user@example.org/a","https://example.org/a#x","https:///x","https://example.org/a b"}){
        j["items"][0]["url"]=url;assert(!ParseStoreCatalog<Json>(j.dump(),c,e));
    }
    j["items"][0]=item;j["items"].push_back(item);assert(!ParseStoreCatalog<Json>(j.dump(),c,e));
    j["items"]=Json::array({item});j["items"][0]["bytes"]=-1;assert(!ParseStoreCatalog<Json>(j.dump(),c,e));
    j["items"][0]=item;j["items"][0]["id"]="../x";assert(!ParseStoreCatalog<Json>(j.dump(),c,e));
    j["items"]=Json::array();assert(ParseStoreCatalog<Json>(j.dump(),c,e)&&c.items.empty());
    assert(!ParseStoreCatalog<Json>(std::string(13,'[')+std::string(13,']'),c,e));
    assert(!ParseStoreCatalog<Json>("{broken",c,e));
    assert(!ParseStoreCatalog<Json>(std::string(StoreMaxCatalogBytes+1,' '),c,e));
}
