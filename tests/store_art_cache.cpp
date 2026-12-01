#include <ul/glassnx/StoreArtCache.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    const std::string a(64,'a'),b="a"+std::string(63,'b');
    std::string image;
    assert(StoreArtCacheFile(a)==StoreArtCacheFile(b));
    assert(StoreArtCacheFile("../bad").empty());
    auto blob=StoreArtCachePack(a,"image");
    assert(StoreArtCacheUnpack(blob,a,image)&&image=="image");
    assert(!StoreArtCacheUnpack(blob,b,image));
    assert(!StoreArtCacheUnpack(a,a,image));
    assert(StoreArtCachePack(a,std::string(StoreArtCacheLimit+1,'x')).empty());
    assert(StoreArtCachePack(std::string(64,'A'),"image")==blob);
}
