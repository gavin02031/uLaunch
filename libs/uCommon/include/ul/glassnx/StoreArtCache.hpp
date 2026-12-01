#pragma once
#include <ul/glassnx/StoreCatalog.hpp>
namespace ul::glassnx {
    constexpr std::size_t StoreArtCacheLimit=3*1024*1024;
    // 16 fixed buckets, at most 48 MiB of committed compressed artwork.
    inline std::string StoreArtCacheFile(std::string digest){
        if(!StoreDigest(digest))return {};
        return std::string("queue-art-")+digest.front()+".cache";
    }
    inline std::string StoreArtCachePack(std::string digest,const std::string &image){
        if(!StoreDigest(digest)||image.empty()||image.size()>StoreArtCacheLimit)return {};
        return digest+image;
    }
    inline bool StoreArtCacheUnpack(const std::string &blob,std::string digest,std::string &image){
        if(!StoreDigest(digest)||blob.size()<=64||blob.size()>64+StoreArtCacheLimit||blob.compare(0,64,digest)!=0)return false;
        image=blob.substr(64);return true;
    }
}
