#include <ul/menu/ui/ui_StoreClient.hpp>
#include <ul/menu/menu_Cache.hpp>
#include <ul/menu/ui/ui_ArtworkClient.hpp>
#include <ul/glassnx/StoreParts.hpp>
#include <ul/glassnx/StoreResume.hpp>
#include <dirent.h>
#include <cctype>
#include <ul/glassnx/StoreArtwork.hpp>
#include <ul/glassnx/StoreArtCache.hpp>
#include <unistd.h>
#include <switch/crypto/sha256.h>
#include <curl/curl.h>
#include <json.hpp>
#include <cstdio>
#include <cerrno>
#include <sys/stat.h>
#include <ul/glassnx/Brand.hpp>
#include <sys/statvfs.h>
namespace ul::menu::store {
    using namespace ul::glassnx;
    namespace {
        using Json=nlohmann::json;
        using namespace ul::glassnx;
        constexpr const char *CA="sdmc:/glassnx/cacert.pem";
        constexpr const char *Root="sdmc:/glassnx/store";
        constexpr u64 Reserve=16ULL*1024*1024;
        std::string Path(const char *name){return std::string(Root)+"/"+name;}
        bool Regular(const std::string &path){struct stat st{};return stat(path.c_str(),&st)==0&&S_ISREG(st.st_mode);}
        bool MakeRoot(){return (mkdir(Root,0777)==0||errno==EEXIST)&&(mkdir(Path("downloads").c_str(),0777)==0||errno==EEXIST);}
        bool Read(const std::string &path,size_t limit,std::string &out){
            auto fp=fopen(path.c_str(),"rb");if(!fp)return false;
            std::string data;char buf[4096];bool ok=true;
            for(;;){
                const size_t n=fread(buf,1,sizeof(buf),fp);
                if(n>limit-data.size()){ok=false;break;}
                data.append(buf,n);
                if(n<sizeof(buf)){ok=!ferror(fp);break;}
            }
            fclose(fp);if(ok)out=std::move(data);return ok;
        }
        bool Save(const std::string &path,const std::string &body){
            const auto tmp=path+".tmp",old=path+".old";
            auto fp=fopen(tmp.c_str(),"wb");if(!fp)return false;
            const bool wrote=fwrite(body.data(),1,body.size(),fp)==body.size(),closed=fclose(fp)==0;
            if(!wrote||!closed){remove(tmp.c_str());return false;}
            if(Regular(path)){
                if(Regular(old)&&remove(old.c_str())!=0){remove(tmp.c_str());return false;}
                if(rename(path.c_str(),old.c_str())!=0){remove(tmp.c_str());return false;}
            }
            if(rename(tmp.c_str(),path.c_str())!=0){
                if(Regular(old)&&!Regular(path))rename(old.c_str(),path.c_str());
                remove(tmp.c_str());return false;
            }
            remove(old.c_str());return true;
        }
        bool Exists(const std::string &path){struct stat st{};return stat(path.c_str(),&st)==0;}
        bool Directory(const std::string &path){struct stat st{};return stat(path.c_str(),&st)==0&&S_ISDIR(st.st_mode);}
        std::string PartPath(const std::string &dir,u64 i){return dir+"/"+StorePartName(i);}
        std::string DigestHex(Sha256Context &hash){
            u8 digest[32]{};sha256ContextGetHash(&hash,digest);
            const char *hex="0123456789abcdef";std::string actual;
            for(auto b:digest){actual+=hex[b>>4];actual+=hex[b&15];}
            return actual;
        }
        struct Transfer {
            Job &job;
            std::string body,stage;
            FILE *file=nullptr;
            Sha256Context hash{};
            u64 count=0,limit=0,opened=0;
            bool disk=false,split=false,append_tail=false;
            u64 resume=0;
            int http=0;
            bool range_ok=false,identity=true;
            bool Close(){
                if(!file)return true;
                const bool ok=fclose(file)==0;file=nullptr;return ok;
            }
            bool Open(){
                const auto path=split?PartPath(stage,opened):stage;
                if(append_tail){
                    if(!Regular(path))return false;
                    file=fopen(path.c_str(),"ab");
                    if(file)append_tail=false;
                }else{
                    if(Exists(path))return false;
                    file=fopen(path.c_str(),"wb");
                }
                if(file)++opened;
                return file!=nullptr;
            }
            void Cleanup(){
                Close();
                if(split){
                    for(u64 i=0;i<opened;++i)remove(PartPath(stage,i).c_str());
                    remove((stage+"/manifest.json").c_str());
                    rmdir(stage.c_str());
                }else if(opened)remove(stage.c_str());
            }
        };
        size_t Header(char *data,size_t size,size_t count,void *opaque){
            auto &t=*static_cast<Transfer*>(opaque);
            if(size&&count>SIZE_MAX/size)return 0;
            const auto n=size*count;
            if(n>16384)return 0;
            const std::string line(data,n);
            if(line.rfind("HTTP/",0)==0){
                const auto pos=line.find(' ');
                t.http=0;t.range_ok=false;t.identity=true;
                if(pos!=std::string::npos&&pos+3<line.size()){
                    const auto code=line.substr(pos+1,3);
                    if(std::all_of(code.begin(),code.end(),[](unsigned char c){return c>='0'&&c<='9';}))
                        t.http=(code[0]-'0')*100+(code[1]-'0')*10+code[2]-'0';
                }
            }else{
                const auto colon=line.find(':');
                if(colon!=std::string::npos){
                    auto name=line.substr(0,colon);
                    for(char &c:name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                    if(name=="content-range")t.range_ok=StoreExactRange(line.substr(colon+1),t.resume,t.limit);
                    if(name=="content-encoding"){
                        auto value=line.substr(colon+1);
                        const auto first=value.find_first_not_of(" \t\r\n"),last=value.find_last_not_of(" \t\r\n");
                        t.identity=first!=std::string::npos&&value.substr(first,last-first+1)=="identity";
                    }
                }
            }
            return n;
        }
        size_t Write(char *data,size_t size,size_t count,void *opaque){
            auto &t=*static_cast<Transfer*>(opaque);
            if(t.job.cancel.load()||(size&&count>SIZE_MAX/size))return 0;
            const size_t n=size*count;
            if(t.http>=300&&t.http<400)return n; // Redirect bodies are never saved.
            if(!t.identity||(t.resume?(t.http!=206||!t.range_ok):t.http!=200))return 0;
            if(n>t.limit-t.count)return 0;
            if(t.disk){
                size_t offset=0;
                while(offset<n){
                    if(t.job.cancel.load())return 0;
                    if(!t.file&&!t.Open())return 0;
                    const auto span=static_cast<size_t>(StoreWriteSpan(t.limit,t.count,n-offset));
                    if(!span||fwrite(data+offset,1,span,t.file)!=span)return 0;
                    sha256ContextUpdate(&t.hash,data+offset,span);
                    t.count+=span;offset+=span;
                    if(t.split&&t.count%StorePartBytes==0&&!t.Close())return 0;
                }
            }else{t.body.append(data,n);t.count+=n;}
            t.job.received.store(t.count);
            if(t.disk)t.job.network_received.store(t.count-t.resume);
            return n;
        }
        int Progress(void *opaque,curl_off_t total,curl_off_t,curl_off_t,curl_off_t){
            auto &t=*static_cast<Transfer*>(opaque);
            if(!t.disk&&total>0)t.job.total.store(static_cast<u64>(total));
            return t.job.cancel.load()?1:0;
        }
        bool Request(const std::string &url,Transfer &t,std::string &message){
            if(!StoreHttpsUrl(url)||!Regular(CA)){message="Invalid HTTPS source or missing trusted CA bundle";return false;}
            if(R_FAILED(socketInitializeDefault())){message="Network unavailable";return false;}
            auto c=curl_easy_init();
            if(!c){socketExit();message="HTTPS initialization failed";return false;}
            curl_easy_setopt(c,CURLOPT_URL,url.c_str());
            curl_easy_setopt(c,CURLOPT_USERAGENT,"GlassNX-Store/" GLASSNX_VERSION_STRING);
            curl_easy_setopt(c,CURLOPT_CAINFO,CA);
            curl_easy_setopt(c,CURLOPT_SSL_VERIFYPEER,1L);
            curl_easy_setopt(c,CURLOPT_SSL_VERIFYHOST,2L);
            curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);
            curl_easy_setopt(c,CURLOPT_MAXREDIRS,4L);
#if LIBCURL_VERSION_NUM >= 0x075500
            curl_easy_setopt(c,CURLOPT_PROTOCOLS_STR,"https");
            curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS_STR,"https");
#else
            curl_easy_setopt(c,CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);
            curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
#endif
            curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,8L);
            // Disk transfers may take hours; retain connect and low-speed timeouts.
            curl_easy_setopt(c,CURLOPT_TIMEOUT,t.disk?0L:25L);
            curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,128L);
            curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,12L);
            curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);
            curl_easy_setopt(c,CURLOPT_FAILONERROR,1L);
            curl_easy_setopt(c,CURLOPT_HEADERFUNCTION,Header);
            curl_easy_setopt(c,CURLOPT_HEADERDATA,&t);
            curl_easy_setopt(c,CURLOPT_HTTP_CONTENT_DECODING,0L);
            if(t.resume)curl_easy_setopt(c,CURLOPT_RESUME_FROM_LARGE,static_cast<curl_off_t>(t.resume));
            curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,Write);
            curl_easy_setopt(c,CURLOPT_WRITEDATA,&t);
            curl_easy_setopt(c,CURLOPT_NOPROGRESS,0L);
            curl_easy_setopt(c,CURLOPT_XFERINFOFUNCTION,Progress);
            curl_easy_setopt(c,CURLOPT_XFERINFODATA,&t);
            const auto rc=curl_easy_perform(c);long http=0;
            curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&http);
            curl_easy_cleanup(c);socketExit();
            if(t.job.cancel.load()){message="Canceled";return false;}
            if(t.resume&&(http!=206||!t.range_ok)){message="Server did not accept the exact resume range; saved bytes kept";return false;}
            if(rc!=CURLE_OK||http!=(t.resume?206:200)||!t.identity){message="Transfer failed ("+std::to_string(int(rc))+", HTTP "+std::to_string(http)+")";return false;}
            return true;
        }
    }
    bool LoadCatalog(StoreCatalog &out,std::string &error,int slot){
        const auto file=StoreSlotFile(slot,"catalog.json");
        if(file.empty()){error="Invalid source slot";return false;}
        const auto path=Path(file.c_str());
        std::string body;
        if(Read(path,StoreMaxCatalogBytes,body)&&ParseStoreCatalog<Json>(body,out,error))return true;
        if(Read(path+".old",StoreMaxCatalogBytes,body)&&ParseStoreCatalog<Json>(body,out,error))return true;
        error="Add a valid JSON catalog in Sources";return false;
    }
    std::string SavedSource(int slot){
        const auto file=StoreSlotFile(slot,"source.txt");
        if(file.empty())return {};
        const auto path=Path(file.c_str());
        std::string source;
        if(Read(path,2048,source)&&StoreHttpsUrl(source))return source;
        if(Read(path+".old",2048,source)&&StoreHttpsUrl(source))return source;
        return {};
    }
    std::string BrowserBookmark(int slot){
        const auto name=BrowserBookmarkFile(slot);
        if(name.empty())return {};
        std::string url;
        const auto path=Path(name.c_str());
        if(Read(path,499,url))return BrowserUrl(url)?url:std::string{};
        if(Read(path+".old",499,url)&&BrowserUrl(url))return url;
        return {};
    }
    bool SaveBrowserBookmark(int slot,const std::string &url){
        const auto name=BrowserBookmarkFile(slot);
        return !name.empty()&&(url.empty()||BrowserUrl(url))&&MakeRoot()&&Save(Path(name.c_str()),url);
    }
    std::vector<std::string> BrowserHistory(){
        std::string data;
        if(!Read(Path("browser-history"),4000,data))Read(Path("browser-history.old"),4000,data);
        return BrowserHistoryDecode(data);
    }
    bool SaveBrowserHistory(const std::vector<std::string> &history){
        return MakeRoot()&&Save(Path("browser-history"),BrowserHistoryEncode(history));
    }
    unsigned BrowserFilters(){
        std::string value;
        if(!Read(Path("browser-filters"),2,value)||value.size()!=2||
           value.find_first_not_of("01")!=std::string::npos)return 3;
        return (value[0]=='1'?1u:0u)|(value[1]=='1'?2u:0u);
    }
    bool SaveBrowserFilters(unsigned flags){
        const std::string value={flags&1?'1':'0',flags&2?'1':'0'};
        return flags<4&&MakeRoot()&&Save(Path("browser-filters"),value);
    }
    bool BrowserStrict(){
        std::string s;
        return !Read(Path("browser-policy"),15,s)||s!="balanced";
    }
    bool SaveBrowserStrict(bool strict){
        return MakeRoot()&&Save(Path("browser-policy"),strict?"strict":"balanced");
    }
    bool SaveBrowserSite(int slot,const std::string &url,int mode){
        if(slot<0||slot>=BrowserSlots||mode<0||mode>2)return false;
        const auto host=BrowserHost(url);
        if(host.empty())return false;
        const auto name="browser-site-"+std::to_string(slot);
        const auto record=mode==2?std::string{}:host+(mode==0?" strict":" balanced");
        return MakeRoot()&&Save(Path(name.c_str()),record);
    }
    bool BrowserRequest(std::string &url){
        const auto path=Path("browser-request");
        url.clear();
        if(!Regular(path))return false;
        Read(path,499,url);
        return true;
    }
    bool ClearBrowserRequest(){
        return remove(Path("browser-request").c_str())==0;
    }
    int ActiveSource(){
        std::string s;
        if(!Read(Path("active-source"),16,s))Read(Path("active-source.old"),16,s);
        return StoreDecodeSlot(s);
    }
    bool SaveActiveSource(int slot){
        return StoreValidSlot(slot)&&MakeRoot()&&Save(Path("active-source"),std::to_string(slot));
    }
    std::string SourceLabel(int slot){
        // Do not read and parse every cached catalog while rendering the UI.
        return SavedSource(slot).empty()?"Local / empty":"HTTPS configured";
    }
    std::string DownloadPath(const StoreItem &item){
        return Path("downloads/")+item.id+"-"+item.sha256.substr(0,16)+".download"+(StoreSplit(item.bytes)?".parts":"");
    }
    bool LoadQueue(std::vector<StoreQueueRow> &out){
        const auto exists=[](const StoreItem &item){return StoreSplit(item.bytes)?Directory(DownloadPath(item)):Regular(DownloadPath(item));};
        std::string body;
        for(const auto *name:{"queue.json","queue.json.old"}){
            if(Read(Path(name),StoreMaxCatalogBytes,body)&&DecodeStoreQueue<Json>(body,out,exists))return true;
        }
        return !Regular(Path("queue.json"))&&!Regular(Path("queue.json.old"));
    }
    bool SaveQueue(const std::vector<StoreQueueRow> &queue){
        if(!MakeRoot())return false;
        const auto body=EncodeStoreQueue<Json>(queue);
        return !body.empty()&&body.size()<=StoreMaxCatalogBytes&&Save(Path("queue.json"),body);
    }
    void Job::Run(void *arg){auto &job=*static_cast<Job*>(arg);job.Execute();job.done.store(true,std::memory_order_release);}
    bool Job::Start(){
        if(started)return false;
        received=0;network_received=0;done=false;cancel=false;rehashing=false;resumable=false;
        if(R_FAILED(threadCreate(&thread,Run,this,nullptr,0x20000,0x2c,-2)))return false;
        if(R_FAILED(threadStart(&thread))){threadClose(&thread);return false;}
        started=true;return true;
    }
    bool Job::StartUpdateScan(const StoreCatalog &source){
        if(started)return false;
        for(const auto &entry:source.items)
            if(entry.type=="homebrew"&&StoreSafeId(entry.id))scan_items.emplace_back(entry.id,entry.version);
        if(scan_items.empty())return false;
        update_scan=true;total=scan_items.size();return Start();
    }
    bool Job::StartCatalog(const std::string &source,int slot){
        if(started||!StoreHttpsUrl(source)||!StoreValidSlot(slot))return false;
        catalog=true;artwork=false;url=source;source_slot=slot;total=0;return Start();
    }
    bool Job::StartArtwork(const std::string &source){
        if(started||!StoreHttpsUrl(source))return false;
        catalog=false;artwork=true;url=source;total=0;return Start();
    }
    bool Job::StartQueueArtwork(const StoreItem &entry,bool local_only){
        if(started||entry.name.empty()||entry.name.size()>128)return false;
        catalog=false;artwork=true;queue_artwork=true;cache_only=local_only;item=entry;total=0;return Start();
    }
    bool Job::StartDownload(const StoreItem &entry){
        if(started||!StoreSafeId(entry.id)||!StoreHttpsUrl(entry.url))return false;
        catalog=false;artwork=false;item=entry;url=entry.url;total=entry.bytes;return Start();
    }
    void Job::Join(){if(started){threadWaitForExit(&thread);threadClose(&thread);started=false;}}
    void Job::Stop(){cancel=true;Join();}
    void Job::Execute(){
        if(update_scan){
            for(const auto &entry:scan_items){
                if(cancel.load()){message="Update scan canceled";return;}
                const auto base="sdmc:/switch/"+entry.first;
                std::string a,b;
                const bool flat=ul::menu::ReadHomebrewVersion(base+".nro",a);
                const bool nested=ul::menu::ReadHomebrewVersion(base+"/"+entry.first+".nro",b);
                updates.emplace(entry.first,StoreCompareInstalled(flat,a,nested,b,entry.second));
                ++received;
            }
            if(cancel.load()){message="Update scan canceled";return;}
            success=true;message="Local homebrew versions checked";return;
        }
        if(!MakeRoot()){message="Cannot create Store folder";return;}
        if(queue_artwork){
            const auto file=StoreArtCacheFile(item.sha256);
            const auto path=Path(file.c_str());
            std::string blob;
            if(!file.empty()&&Read(path,StoreArtCacheLimit+64,blob)&&StoreArtCacheUnpack(blob,item.sha256,artwork_data)&&art::ValidatePicture(artwork_data,false)){
                success=true;message="Cached artwork loaded";return;
            }
            artwork_data.clear();
            if(cache_only||cancel.load()){message="No cached artwork";return;}
            std::vector<art::ArtworkGame> games;
            if(!art::FindArtworkGames(item.name,games,message)||cancel.load())return;
            auto folded=[](std::string name){for(char &c:name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return name;};
            const auto title=folded(item.name);
            const auto match=std::find_if(games.begin(),games.end(),[&](const auto &g){return folded(g.name)==title;});
            if(match==games.end()){message="No exact SteamGridDB title match";return;}
            std::vector<art::ArtworkHero> pics;
            if(!art::FindPictures(match->id,false,pics,message)||cancel.load())return;
            if(!art::DownloadPicture(pics.front(),false,artwork_data,message)||cancel.load())return;
            const auto packed=StoreArtCachePack(item.sha256,artwork_data);
            struct statvfs sv{};
            const bool space=statvfs("sdmc:/",&sv)==0&&sv.f_frsize&&static_cast<u64>(sv.f_bavail)*sv.f_frsize>=packed.size()+Reserve;
            const bool cached=!file.empty()&&!packed.empty()&&space&&Save(path,packed);
            success=true;message=cached?"Artwork saved to SD cache":"Artwork loaded (cache unavailable)";return;
        }
        if(artwork){
            Transfer t{*this};t.limit=StoreArtworkLimit;
            if(!Request(url,t,message))return;
            unsigned w=0,h=0;
            if(!StorePngDimensions(t.body,w,h)){message="Unsupported artwork (PNG up to 1280 x 720)";return;}
            artwork_data=std::move(t.body);success=true;message="Artwork loaded";return;
        }
        if(catalog){
            Transfer t{*this};t.limit=StoreMaxCatalogBytes;
            if(!Request(url,t,message))return;
            StoreCatalog parsed;if(!ParseStoreCatalog<Json>(t.body,parsed,message))return;
            if(cancel.load()){message="Canceled";return;}
            const auto catalog_file=StoreSlotFile(source_slot,"catalog.json"),source_file=StoreSlotFile(source_slot,"source.txt");
            if(catalog_file.empty()||source_file.empty()){message="Invalid source slot";return;}
            if(!Save(Path(catalog_file.c_str()),t.body)){message="Cannot save catalog";return;}
            if(!Save(Path(source_file.c_str()),url)){message="Catalog saved; source URL could not be saved";success=true;return;}
            success=true;message="Catalog refreshed";return;
        }
        if(!StorePartCount(item.bytes)){message="File exceeds the supported 64 GiB catalog limit";return;}
        const bool split=StoreSplit(item.bytes);
        const auto dest=DownloadPath(item),part=dest+".part";
        if(Exists(dest)){
            if(split?!Directory(dest):!Regular(dest)){message="Unexpected destination type; not overwritten";return;}
            Sha256Context hash{};sha256ContextCreate(&hash);unsigned char buf[16384];u64 count=0;
            bool good=true;rehashing=true;
            for(u64 i=0;i<StorePartCount(item.bytes)&&good&&!cancel.load();++i){
                const auto path=split?PartPath(dest,i):dest;
                const auto length=StorePartLength(item.bytes,i);
                struct stat st{};
                if(stat(path.c_str(),&st)!=0||!S_ISREG(st.st_mode)||static_cast<u64>(st.st_size)!=length){good=false;break;}
                auto fp=fopen(path.c_str(),"rb");if(!fp){good=false;break;}
                u64 read=0;
                while(!cancel.load()){
                    const size_t n=fread(buf,1,sizeof(buf),fp);
                    if(n>length-read){good=false;break;}
                    if(n){sha256ContextUpdate(&hash,buf,n);read+=n;count+=n;received.store(count);}
                    if(n<sizeof(buf)){good=!ferror(fp);break;}
                }
                if(fclose(fp)!=0||read!=length)good=false;
            }
            rehashing=false;
            if(cancel.load()){message="Canceled";return;}
            success=good&&count==item.bytes&&DigestHex(hash)==item.sha256;
            message=success?"Existing download verified":"Existing download failed verification; not overwritten";
            return;
        }
        const auto marker=part+".resume";
        const auto identity=Json{{"version",1},{"id",item.id},{"bytes",item.bytes},{"sha256",item.sha256}}.dump();
        if(Exists(marker)){
            std::string saved;
            if(!Read(marker,1024,saved)||saved!=identity){message="Resume marker mismatch; staging preserved";return;}
        }else{
            if(Exists(part)){message="Unrecognized partial download; move it out of Store before retry";return;}
            if(!Save(marker,identity)){message="Cannot write resume marker";return;}
        }
        if(split&& !Exists(part)&&mkdir(part.c_str(),0777)!=0){message="Cannot create multipart staging folder";return;}
        if(Exists(part)&&(split?!Directory(part):!Regular(part))){message="Unexpected staging type; preserved";return;}
        Transfer t{*this};t.disk=true;t.split=split;t.stage=part;t.limit=item.bytes;sha256ContextCreate(&t.hash);
        std::vector<u64> sizes;
        bool missing=false;
        for(u64 i=0;i<StorePartCount(item.bytes);++i){
            const auto path=split?PartPath(part,i):part;
            struct stat st{};
            if(stat(path.c_str(),&st)!=0){
                if(errno!=ENOENT){message="Cannot inspect saved download";return;}
                missing=true;continue;
            }
            if(missing||!S_ISREG(st.st_mode)||st.st_size<0){message="Invalid partial layout; preserved";return;}
            sizes.push_back(static_cast<u64>(st.st_size));
        }
        std::uint64_t offset=0;
        if(!StoreResumePrefix(item.bytes,sizes,offset)){message="Invalid partial lengths; preserved";return;}
        if(split){
            auto dir=opendir(part.c_str());
            if(!dir){message="Cannot inspect multipart folder";return;}
            bool valid=true;
            while(auto entry=readdir(dir)){
                const std::string name=entry->d_name;
                if(name=="."||name=="..")continue;
                if(name=="manifest.json"&&offset==item.bytes)continue;
                bool known=false;
                for(size_t i=0;i<sizes.size();++i)if(name==StorePartName(i)){known=true;break;}
                if(!known){valid=false;break;}
            }
            closedir(dir);
            if(!valid){message="Unexpected staging files; preserved";return;}
        }
        resumable=true;
        struct statvfs sv{};
        if(statvfs("sdmc:/",&sv)!=0||!sv.f_frsize||static_cast<u64>(sv.f_bavail)*sv.f_frsize<item.bytes-offset+Reserve){message="Not enough SD free space for remaining bytes";return;}
        rehashing=true;
        unsigned char buffer[16384];
        for(size_t i=0;i<sizes.size();++i){
            const auto path=split?PartPath(part,i):part;
            auto fp=fopen(path.c_str(),"rb");
            if(!fp){rehashing=false;message="Cannot read partial file";return;}
            u64 remaining=sizes[i];bool good=true;
            while(remaining&&!cancel.load()){
                const auto n=static_cast<size_t>(std::min<u64>(remaining,sizeof(buffer)));
                if(fread(buffer,1,n,fp)!=n){good=false;break;}
                sha256ContextUpdate(&t.hash,buffer,n);remaining-=n;
            }
            if(fclose(fp)!=0)good=false;
            if(cancel.load()||!good||remaining){rehashing=false;message=cancel.load()?"Paused; saved bytes kept":"Partial read failed; preserved";return;}
        }
        rehashing=false;t.count=offset;t.resume=offset;t.opened=sizes.size();
        if(!sizes.empty()&&sizes.back()<StorePartLength(item.bytes,sizes.size()-1)){t.append_tail=true;--t.opened;}
        received.store(offset);
        const bool ok=offset==item.bytes||Request(url,t,message),closed=t.Close();
        if(!ok||!closed||t.count!=item.bytes||cancel.load()){
            if(cancel.load())message="Paused; saved bytes kept";
            else if(ok)message="Incomplete transfer; saved bytes kept";
            return;
        }
        if(DigestHex(t.hash)!=item.sha256){
            const auto bad=part+".bad";
            if(!Exists(bad)&&rename(part.c_str(),bad.c_str())==0){remove(marker.c_str());resumable=false;message="SHA-256 mismatch; quarantined partial. Retry from zero.";}
            else message="SHA-256 mismatch; partial preserved for inspection";
            return;
        }
        if(split){
            const auto manifest=Json{{"version",1},{"bytes",item.bytes},{"sha256",item.sha256},{"part_bytes",StorePartBytes},{"parts",StorePartCount(item.bytes)}}.dump();
            if(!Save(part+"/manifest.json",manifest)){message="Cannot write multipart manifest; verified data kept";return;}
        }
        if(Exists(dest)||rename(part.c_str(),dest.c_str())!=0){
            message="Cannot finalize download; verified data kept";return;
        }
        remove(marker.c_str());resumable=false;
        success=true;message=split?"Verified and saved as ordered 1 GiB parts":"Verified and saved";
    }
}
