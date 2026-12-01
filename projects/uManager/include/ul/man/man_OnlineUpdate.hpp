#pragma once
#include <ul/ul_Include.hpp>
#include <functional>
namespace ul::man {
    struct OnlineRelease {std::string tag,filename;u64 bytes=0;bool preview=false;};
    using UpdateProgress=std::function<bool(u64,u64)>;
    bool FindGlassRelease(OnlineRelease &release,bool &newer,std::string &message);
    bool DownloadGlassRelease(const OnlineRelease &release,const UpdateProgress &progress,std::string &message);
}
