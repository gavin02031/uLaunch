#pragma once
#include <ul/glassnx/ReleaseVersion.hpp>
#include <cstdint>
#include <string>

namespace ul::glassnx {
    // Require the release build marker emitted by the official packaging job.
    inline bool ParseBuildIdentifier(const std::string &version,const std::string &commit,ReleaseVersion &out){
        auto trim=[](std::string s){
            if(!s.empty()&&s.back()=='\n')s.pop_back();
            if(!s.empty()&&s.back()=='\r')s.pop_back();
            return s;
        };
        const auto v=trim(version),c=trim(commit);
        if(v.rfind("GlassNX v",0)!=0||c.rfind("Commit: ",0)!=0||c.size()!=48)return false;
        for(std::size_t i=8;i<c.size();++i)
            if(!((c[i]>='0'&&c[i]<='9')||(c[i]>='a'&&c[i]<='f')))return false;
        return ParseReleaseVersion(v.substr(9),out);
    }
    inline constexpr bool CanParkHomeOverride(bool regularActive,bool backupAbsent){
        return regularActive&&backupAbsent;
    }
    // A completed transaction must match every staged file, retain every
    // required backup and preserve its original HOME activation state.
    inline bool CanFinishPendingUpdate(bool validJournal,bool installedMatch,bool backupsPresent,bool homeMatches,bool lastExists){
        return validJournal&&installedMatch&&backupsPresent&&homeMatches&&!lastExists;
    }
    // Conservative bound for one update: the previous install backup and the
    // largest temporary replacement, plus reserve for FAT metadata.
    inline constexpr std::uint64_t UpdateReserve=8ULL*1024*1024;
    inline bool HasUpdateSpace(std::uint64_t free,std::uint64_t backup,std::uint64_t largest){
        return free>=UpdateReserve&&backup<=free-UpdateReserve&&largest<=free-UpdateReserve-backup;
    }
}
