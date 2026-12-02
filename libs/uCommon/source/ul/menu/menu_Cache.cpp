#include <ul/menu/menu_Cache.hpp>
#include <ul/ul_Result.hpp>
#include <ul/glassnx/NroAssets.hpp>
#include <sys/stat.h>

namespace ul::menu {

    namespace {

        bool ReadAssetHeader(FILE *file,struct stat &info,NroHeader &header,NroAssetHeader &assets){
            return fstat(fileno(file),&info)==0 && S_ISREG(info.st_mode) && info.st_size>0 &&
           fseek(file,sizeof(NroStart),SEEK_SET)==0 && fread(&header,sizeof(header),1,file)==1 &&
           header.magic==NROHEADER_MAGIC && header.size>=sizeof(NroStart)+sizeof(header) &&
           fseeko(file,header.size,SEEK_SET)==0 && fread(&assets,sizeof(assets),1,file)==1 &&
           assets.magic==NROASSETHEADER_MAGIC && assets.version==NROASSETHEADER_VERSION;
        }

        // Identify homebrews by hashing their path and file size (the latter to re-cache basically any NROs that get modified)

        struct HomebrewCacheHashContext {
            char nro_path[FS_MAX_PATH];
            size_t file_size;
        };

        std::string GetHomebrewCachePath(const std::string &nro_path, const std::string &ext) {
            HomebrewCacheHashContext cache_hash_ctx = {};

            util::CopyToStringBuffer(cache_hash_ctx.nro_path, nro_path);
            cache_hash_ctx.file_size = fs::GetFileSize(nro_path);

            u8 hash[SHA256_HASH_SIZE] = {};
            sha256CalculateHash(hash, &cache_hash_ctx, sizeof(cache_hash_ctx));

            return fs::JoinPath(HomebrewCachePath, util::FormatSha256Hash(hash, true) + "." + ext);
        }

        void CacheHomebrewEntries(const std::string &hb_base_path) {
            UL_FS_FOR(hb_base_path, name, path, is_dir, is_file, {
                if(dt->d_type & DT_DIR) {
                    CacheHomebrewEntries(path);
                }
                else if(util::StringEndsWith(name, ".nro")) {
                    CacheHomebrewEntry(path);
                }
            });
        }

        /*
        bool CacheApplicationEntry(const u64 app_id, NsApplicationControlData *tmp_control_data) {
            // (...)
            return true;
        }

        void CacheApplicationEntries(const std::vector<NsExtApplicationRecord> &records) {
            auto tmp_control_data = new NsApplicationControlData();
            for(const auto &record: records) {
                CacheApplicationEntry(record.application_id, tmp_control_data);
            }
            delete tmp_control_data;
        }
        */

    }

    void CacheHomebrew(const std::string &hb_base_path) {
        fs::CleanDirectory(HomebrewCachePath);
        CacheHomebrewEntry(HbmenuPath);
        CacheHomebrewEntries(hb_base_path);
    }

    void CacheHomebrewEntry(const std::string &nro_path) {
        const auto cache_nro_icon_path = GetHomebrewCacheIconPath(nro_path);
        const auto cache_nro_nacp_path = GetHomebrewCacheNacpPath(nro_path);
        if(fs::ExistsFile(cache_nro_icon_path) && fs::ExistsFile(cache_nro_nacp_path)) {
            // We know it's already cached
            return;
        }

        FILE *file=fopen(nro_path.c_str(),"rb");
        if(!file)return;
        struct stat info{};
        NroHeader header{};
        NroAssetHeader assets{};
        if(ReadAssetHeader(file,info,header,assets)){
            auto cache=[&](const NroAssetSection &section,const std::string &path,u64 limit){
                if(fs::ExistsFile(path) || !glassnx::NroAssetFits(info.st_size,header.size,
                    sizeof(assets),section.offset,section.size,limit))return;
                if(fseeko(file,header.size+section.offset,SEEK_SET)!=0)return;
                const auto temp=path+".tmp";
                auto output=fopen(temp.c_str(),"wb");
                if(!output)return;
                u8 buffer[4096];
                u64 left=section.size;
                while(left){
                    const size_t chunk=left<sizeof(buffer)?static_cast<size_t>(left):sizeof(buffer);
                    if(fread(buffer,1,chunk,file)!=chunk || fwrite(buffer,1,chunk,output)!=chunk)break;
                    left-=chunk;
                }
                const bool closed=fclose(output)==0;
                if(left || !closed || rename(temp.c_str(),path.c_str())!=0)remove(temp.c_str());
            };
            cache(assets.icon,cache_nro_icon_path,4*1024*1024);
            if(assets.nacp.size==sizeof(NacpStruct))cache(assets.nacp,cache_nro_nacp_path,sizeof(NacpStruct));
        }
        fclose(file);
    }

    bool ReadHomebrewVersion(const std::string &path,std::string &version){
        FILE *file=fopen(path.c_str(),"rb");
        if(!file)return false;
        struct stat info{};
        NroHeader header{};
        NroAssetHeader assets{};
        char value[sizeof(NacpStruct::display_version)]{};
        const bool found=ReadAssetHeader(file,info,header,assets) &&
            assets.nacp.size==sizeof(NacpStruct) &&
            glassnx::NroAssetFits(info.st_size,header.size,sizeof(assets),assets.nacp.offset,assets.nacp.size,sizeof(NacpStruct)) &&
            fseeko(file,header.size+assets.nacp.offset+offsetof(NacpStruct,display_version),SEEK_SET)==0 &&
            fread(value,1,sizeof(value),file)==sizeof(value);
        fclose(file);
        if(found)version.assign(value,strnlen(value,sizeof(value)));
        return found;
    }

    void CacheApplications(const std::vector<NsExtApplicationRecord> &records) {
        // Nothing to cache for now (previously we cached the icon, but unlike homebrew this is not really needed)

        /*
        fs::CleanDirectory(ApplicationCachePath);
        CacheApplicationEntries(records);
        */
    }

    bool CacheSingleApplication(const u64 app_id) {
        // Nothing to cache for now (previously we cached the icon, but unlike homebrew this is not really needed)
        
        /*
        auto tmp_control_data = new NsApplicationControlData();
        const auto ok = CacheApplicationEntry(app_id, tmp_control_data);
        delete tmp_control_data;
        return ok;
        */
        return true;
    }

    std::string GetHomebrewCacheIconPath(const std::string &nro_path) {
        return GetHomebrewCachePath(nro_path, "jpg");
    }

    std::string GetHomebrewCacheNacpPath(const std::string &nro_path) {
        return GetHomebrewCachePath(nro_path, "nacp");
    }
    
}
