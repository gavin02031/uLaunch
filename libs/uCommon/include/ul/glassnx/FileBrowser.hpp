#pragma once
#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdint>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <vector>
#include <utility>

namespace ul::glassnx {
    inline constexpr const char *SdRoot="sdmc:/";
    inline constexpr std::size_t DirectoryLimit=512;
    inline bool ValidComponent(const std::string &name){
        if(name.empty()||name=="."||name==".."||name.size()>255)return false;
        for(unsigned char c:name)if(c<32||c==127||c=='/'||c=='\\'||c==':')return false;
        return true;
    }
    inline bool ValidSdPath(const std::string &path){
        if(path.size()>1024||path.compare(0,6,SdRoot)!=0)return false;
        if(path.size()==6)return true;
        std::size_t pos=6;
        while(pos<path.size()){
            const auto slash=path.find('/',pos);
            const auto end=slash==std::string::npos?path.size():slash;
            if(!ValidComponent(path.substr(pos,end-pos)))return false;
            if(end==path.size())return true;
            pos=end+1;
        }
        return false;
    }
    inline std::string JoinSdPath(const std::string &parent,const std::string &name){
        if(!ValidSdPath(parent)||!ValidComponent(name))return {};
        const auto result=parent+(parent==SdRoot?"":"/")+name;
        return ValidSdPath(result)?result:std::string{};
    }
    inline std::string ParentSdPath(const std::string &path){
        if(!ValidSdPath(path)||path==SdRoot)return SdRoot;
        const auto slash=path.find_last_of('/');
        return slash<=5?std::string(SdRoot):path.substr(0,slash);
    }
    struct FileEntry {
        std::string name;
        bool directory=false,regular=false;
    };
    struct DirectorySnapshot {
        std::vector<FileEntry> entries;
        bool truncated=false;
        int error=0;
    };
    // Horizon SD volumes are FAT/exFAT, not symlink-capable. On host use
    // lstat to reject symlinks rather than traversing them.
    inline int FileStatus(const std::string &path,struct stat &st){
        #ifdef __SWITCH__
        return stat(path.c_str(),&st);
        #else
        return lstat(path.c_str(),&st);
        #endif
    }
    inline DirectorySnapshot ScanDirectory(const std::string &path){
        DirectorySnapshot out;
        auto *dir=opendir(path.c_str());
        if(!dir){out.error=errno;return out;}
        std::size_t examined=0;
        for(;;){
            errno=0;
            const auto *entry=readdir(dir);
            if(!entry){out.error=errno;break;}
            if(examined++>=DirectoryLimit+2){out.truncated=true;break;}
            const std::string name=entry->d_name;
            if(!ValidComponent(name))continue;
            FileEntry item{name,false,false};
            #if defined(DT_DIR) && defined(DT_REG) && defined(DT_UNKNOWN)
            if(entry->d_type==DT_DIR)item.directory=true;
            else if(entry->d_type==DT_REG)item.regular=true;
            else if(entry->d_type==DT_UNKNOWN)
            #endif
            {
                struct stat st{};
                const auto child=path+(path.back()=='/'?"":"/")+name;
                if(FileStatus(child,st)==0){
                    item.directory=S_ISDIR(st.st_mode);
                    item.regular=S_ISREG(st.st_mode);
                }
            }
            if(out.entries.size()>=DirectoryLimit){out.truncated=true;break;}
            out.entries.push_back(std::move(item));
        }
        closedir(dir);
        if(out.error){out.entries.clear();return out;}
        std::sort(out.entries.begin(),out.entries.end(),[](const FileEntry &a,const FileEntry &b){
            if(a.directory!=b.directory)return a.directory>b.directory;
            return a.name<b.name;
        });
        return out;
    }
}
