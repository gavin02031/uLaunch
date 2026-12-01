#include <ul/man/man_OnlineUpdate.hpp>
#include <ul/man/man_Manager.hpp>
#include <ul/glassnx/Brand.hpp>
#include <ul/glassnx/ReleaseVersion.hpp>
#include <ul/fs/fs_Stdio.hpp>
#include <switch/crypto/sha256.h>
#include <curl/curl.h>
#include <json.hpp>
#include <algorithm>
#include <cstdio>
namespace ul::man {
    namespace {
        using Json=nlohmann::json;
        constexpr const char *CA="sdmc:/glassnx/cacert.pem";
        constexpr const char *Package="sdmc:/glassnx/update.zip";
        constexpr const char *Partial="sdmc:/glassnx/update.zip.part";
        constexpr const char *Repo="https://github.com/gavin02031/uLaunch/releases/download/";
        constexpr u64 MaxZip=128ULL*1024*1024;
        struct Transfer {
            std::string body;
            FILE *fp=nullptr;
            u64 bytes=0,limit=0;
            Sha256Context hash{};
            const UpdateProgress *progress=nullptr;
        };
        size_t Write(char *data,size_t size,size_t count,void *opaque){
            auto &t=*static_cast<Transfer*>(opaque);
            if(size&&count>SIZE_MAX/size)return 0;
            const auto n=size*count;
            if(n>t.limit-t.bytes)return 0;
            if(t.fp){
                if(fwrite(data,1,n,t.fp)!=n)return 0;
                sha256ContextUpdate(&t.hash,data,n);
            }else t.body.append(data,n);
            t.bytes+=n;return n;
        }
        int Progress(void *opaque,curl_off_t total,curl_off_t done,curl_off_t,curl_off_t){
            auto &t=*static_cast<Transfer*>(opaque);
            if(!t.progress)return 0;
            return (*t.progress)(done>0?static_cast<u64>(done):0,total>0?static_cast<u64>(total):t.limit)?0:1;
        }
        bool Request(const std::string &url,Transfer &t,bool redirects,std::string &message){
            if(!fs::ExistsFile(CA)){message="Trusted CA bundle missing. Reinstall the full GlassNX package.";return false;}
            if(R_FAILED(socketInitializeDefault())){message="Network unavailable. Check Wi-Fi.";return false;}
            auto curl=curl_easy_init();
            if(!curl){socketExit();message="Could not initialize HTTPS.";return false;}
            curl_easy_setopt(curl,CURLOPT_URL,url.c_str());
            curl_easy_setopt(curl,CURLOPT_USERAGENT,"GlassNX-Update/0.43");
            curl_easy_setopt(curl,CURLOPT_CAINFO,CA);
            curl_easy_setopt(curl,CURLOPT_SSL_VERIFYPEER,1L);
            curl_easy_setopt(curl,CURLOPT_SSL_VERIFYHOST,2L);
            curl_easy_setopt(curl,CURLOPT_FOLLOWLOCATION,redirects?1L:0L);
            curl_easy_setopt(curl,CURLOPT_MAXREDIRS,5L);
            #if LIBCURL_VERSION_NUM >= 0x075500
            curl_easy_setopt(curl,CURLOPT_PROTOCOLS_STR,"https");
            curl_easy_setopt(curl,CURLOPT_REDIR_PROTOCOLS_STR,"https");
            #else
            curl_easy_setopt(curl,CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);
            curl_easy_setopt(curl,CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
            #endif
            curl_easy_setopt(curl,CURLOPT_CONNECTTIMEOUT,15L);
            curl_easy_setopt(curl,CURLOPT_TIMEOUT,redirects?300L:30L);
            curl_easy_setopt(curl,CURLOPT_LOW_SPEED_LIMIT,256L);
            curl_easy_setopt(curl,CURLOPT_LOW_SPEED_TIME,30L);
            curl_easy_setopt(curl,CURLOPT_FAILONERROR,1L);
            curl_easy_setopt(curl,CURLOPT_WRITEFUNCTION,Write);
            curl_easy_setopt(curl,CURLOPT_WRITEDATA,&t);
            if(t.progress){
                curl_easy_setopt(curl,CURLOPT_NOPROGRESS,0L);
                curl_easy_setopt(curl,CURLOPT_XFERINFOFUNCTION,Progress);
                curl_easy_setopt(curl,CURLOPT_XFERINFODATA,&t);
            }
            const auto rc=curl_easy_perform(curl);long http=0;
            curl_easy_getinfo(curl,CURLINFO_RESPONSE_CODE,&http);
            curl_easy_cleanup(curl);socketExit();
            if(rc==CURLE_ABORTED_BY_CALLBACK){message="Download canceled. Installed files unchanged.";return false;}
            if(rc!=CURLE_OK||http!=200){message="HTTPS request failed ("+std::to_string(int(rc))+", HTTP "+std::to_string(http)+"). Check Wi-Fi, date/time and CA bundle.";return false;}
            return true;
        }
        ul::glassnx::ReleaseVersion InstalledVersion(){
            ul::glassnx::ReleaseVersion v{};
            ul::glassnx::ParseReleaseVersion(ul::glassnx::Version,v);
            auto fp=fopen("sdmc:/glassnx/BUILD.txt","rb");if(!fp)return v;
            char line[128]{};const bool read=fgets(line,sizeof(line),fp)!=nullptr;fclose(fp);
            if(!read)return v;
            std::string b=line;
            while(!b.empty()&&(b.back()=='\n'||b.back()=='\r'))b.pop_back();
            ul::glassnx::ReleaseVersion disk{};
            if(b.rfind("GlassNX v",0)==0&&ul::glassnx::ParseReleaseVersion(b.substr(9),disk))return std::max(v,disk);
            return v;
        }
    }
    bool FindGlassRelease(OnlineRelease &release,bool &newer,std::string &message){
        release={};newer=false;
        Transfer response;response.limit=2*1024*1024;
        if(!Request("https://api.github.com/repos/gavin02031/uLaunch/releases?per_page=30",response,false,message))return false;
        const auto list=Json::parse(response.body,nullptr,false);
        if(!list.is_array()){message="Invalid GitHub release response.";return false;}
        ul::glassnx::ReleaseVersion best{};
        bool found=false;
        for(const auto &r:list){
            if(!r.is_object()||!r.contains("draft")||r["draft"]!=false||!r.contains("prerelease")||!r["prerelease"].is_boolean()||!r.contains("tag_name")||!r["tag_name"].is_string()||!r.contains("assets")||!r["assets"].is_array())continue;
            const auto tag=r["tag_name"].get<std::string>();
            ul::glassnx::ReleaseVersion ver{};
            if(!ul::glassnx::ParseReleaseTag(tag,ver)||(found&&ver<=best))continue;
            const auto filename=tag+".zip";
            u64 bytes=0;bool checksum=false;
            for(const auto &a:r["assets"]){
                if(!a.is_object()||!a.contains("name")||!a["name"].is_string()||!a.contains("size")||!a["size"].is_number_unsigned()||!a.contains("state")||a["state"]!="uploaded")continue;
                const auto name=a["name"].get<std::string>();
                const auto size=a["size"].get<u64>();
                if(name==filename&&size&&size<=MaxZip)bytes=size;
                if(name==filename+".sha256"&&size&&size<=512)checksum=true;
            }
            if(!bytes||!checksum)continue;
            best=ver;found=true;release={tag,filename,bytes,r["prerelease"].get<bool>()};
        }
        if(!found){message="No complete GlassNX releases found in the latest 30 releases.";return false;}
        newer=best>InstalledVersion();return true;
    }
    bool DownloadGlassRelease(const OnlineRelease &release,const UpdateProgress &progress,std::string &message){
        ul::glassnx::ReleaseVersion ver{};
        if(!ul::glassnx::ParseReleaseTag(release.tag,ver)||release.filename!=release.tag+".zip"||!release.bytes||release.bytes>MaxZip||ver<=InstalledVersion()){message="Invalid or older release.";return false;}
        if(GlassUpdatePending()){message="Recover the interrupted update first.";return false;}
        if(fs::ExistsFile(Package)){message="An update ZIP is already staged. Install it or remove it before downloading another.";return false;}
        const auto url=std::string(Repo)+release.tag+"/"+release.filename;
        Transfer checksum;checksum.limit=512;
        if(!Request(url+".sha256",checksum,true,message))return false;
        std::string expected;
        if(!ul::glassnx::ParseReleaseChecksum(checksum.body,release.filename,expected)){message="Invalid release checksum file.";return false;}
        auto fp=fopen(Partial,"wb");if(!fp){message="Cannot create download file on SD card.";return false;}
        Transfer file;file.fp=fp;file.limit=release.bytes;file.progress=&progress;sha256ContextCreate(&file.hash);
        const bool ok=Request(url,file,true,message);const bool closed=fclose(fp)==0;
        if(!ok||!closed||file.bytes!=release.bytes){remove(Partial);if(ok)message="Incomplete download or SD write failed.";return false;}
        u8 digest[32]{};sha256ContextGetHash(&file.hash,digest);
        const char *digits="0123456789abcdef";std::string actual;
        for(auto b:digest){actual+=digits[b>>4];actual+=digits[b&15];}
        if(actual!=expected){remove(Partial);message="SHA-256 mismatch. Download discarded.";return false;}
        if(fs::ExistsFile(Package)||rename(Partial,Package)!=0){remove(Partial);message="Unable to stage verified package.";return false;}
        message="Download verified. Ready to install.";return true;
    }
}
