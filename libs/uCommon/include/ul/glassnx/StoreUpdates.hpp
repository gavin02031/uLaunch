#pragma once
#include <ul/glassnx/ReleaseVersion.hpp>
#include <string>
namespace ul::glassnx {
    enum class StoreUpdateState { NotFound, Conflict, Unknown, Current, Available, Newer };
    inline StoreUpdateState StoreCompareInstalled(bool flat,const std::string &a,bool nested,const std::string &b,const std::string &remote){
        if(!flat&&!nested)return StoreUpdateState::NotFound;
        if(flat&&nested&&a!=b)return StoreUpdateState::Conflict;
        ReleaseVersion local{},catalog{};
        if(!ParseReleaseVersion(flat?a:b,local)||!ParseReleaseVersion(remote,catalog))return StoreUpdateState::Unknown;
        if(catalog>local)return StoreUpdateState::Available;
        if(catalog==local)return StoreUpdateState::Current;
        return StoreUpdateState::Newer;
    }
}
