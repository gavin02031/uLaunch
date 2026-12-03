#include <ul/man/man_Manager.hpp>
#include <ul/fs/fs_Stdio.hpp>
#include <ul/util/util_Zip.hpp>
#include <zlib.h>
#include <cerrno>
#include <cstdio>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <ul/glassnx/UpdatePreflight.hpp>
#include <algorithm>

namespace ul::man {
    namespace {
        constexpr const char *Work="sdmc:/glassnx/update-work/";
        constexpr const char *Package="sdmc:/glassnx/update.zip";
        constexpr const char *Active="sdmc:/atmosphere/contents/0100000000001000/exefs.nsp";
        constexpr const char *Recovery="sdmc:/switch/GlassNXRecovery.nro";
        constexpr const char *Files[]={
            "glassnx/bin/uSystem/exefs.nsp",
            "glassnx/bin/uMenu/main",
            "glassnx/bin/uMenu/main.npdm",
            "glassnx/bin/uMenu/romfs.bin",
            "glassnx/bin/uLoader/applet/main",
            "glassnx/bin/uLoader/applet/main.npdm",
            "glassnx/bin/uLoader/application/main",
            "glassnx/bin/uLoader/application/main.npdm",
            "switch/GlassNXManager.nro",
            "glassnx/BUILD.txt"
        };
        constexpr size_t Count=sizeof(Files)/sizeof(Files[0]);
        constexpr size_t ManagerIndex=8;
        bool RecoveryMode=false;
        std::string Failure;
        constexpr unsigned All=(1u<<Count)-1;
        std::string W(const char *s){return std::string(Work)+s;}
        std::string W(const char *s,size_t i){return W(s)+std::to_string(i);}
        std::string Dest(size_t i){return std::string("sdmc:/")+Files[i];}
        bool Exists(const std::string &p){return fs::ExistsFile(p);}
        bool Remove(const std::string &p){return !Exists(p)||remove(p.c_str())==0;}
        bool Copy(const std::string &src,const std::string &dst){
            auto a=fopen(src.c_str(),"rb");if(!a)return false;
            auto b=fopen(dst.c_str(),"wb");if(!b){fclose(a);return false;}
            unsigned char buf[16384];bool ok=true;
            for(;;){
                size_t n=fread(buf,1,sizeof(buf),a);
                if(n && fwrite(buf,1,n,b)!=n){ok=false;break;}
                if(n<sizeof(buf)){if(ferror(a))ok=false;break;}
            }
            if(fclose(a)!=0)ok=false;
            if(fclose(b)!=0)ok=false;
            if(!ok)remove(dst.c_str());
            return ok;
        }
        bool Same(const std::string &a,const std::string &b){
            auto x=fopen(a.c_str(),"rb");if(!x)return false;
            auto y=fopen(b.c_str(),"rb");if(!y){fclose(x);return false;}
            unsigned char xx[8192],yy[8192];bool ok=true;
            for(;;){
                size_t n=fread(xx,1,sizeof(xx),x),m=fread(yy,1,sizeof(yy),y);
                if(n!=m||memcmp(xx,yy,n)!=0||ferror(x)||ferror(y)){ok=false;break;}
                if(n==0)break;
            }
            fclose(x);fclose(y);return ok;
        }
        bool NonemptyFile(const std::string &path){
            struct stat st{};
            return stat(path.c_str(),&st)==0&&S_ISREG(st.st_mode)&&st.st_size>0;
        }
        bool Absent(const std::string &path){
            struct stat st{};
            return stat(path.c_str(),&st)!=0&&errno==ENOENT;
        }
        void RecordFailure(const char *step,const std::string &dst,int code){
            Failure=std::string(step)+": "+dst+" (errno "+std::to_string(code)+")";
            // Keep diagnostics available even when the normal logging layer is unavailable.
            if(auto log=fopen("sdmc:/glassnx/update-errors.log","a")){
                fprintf(log,"%s\n",Failure.c_str());fclose(log);
            }
        }
        void Report(const InstallProgress &progress,const std::string &phase,size_t done,size_t total){
            if(progress)progress(phase,done,total);
        }
        bool Replace(const std::string &src,const std::string &dst){
            // Recovery may be retried safely; untouched or already-restored files need no writes.
            if(Exists(dst)&&Same(src,dst))return true;
            const auto tmp=dst+".gnx-new",parked=dst+".gnx-old";
            if(!Remove(tmp)||!Copy(src,tmp)||!Same(src,tmp)){
                const int err=errno;Remove(tmp);RecordFailure("Stage replacement",dst,err);return false;
            }
            // FAT cannot reliably overwrite an existing file by rename. Park the old
            // destination first rather than deleting the only working copy.
            if(Exists(dst)){
                if(!Remove(parked)||rename(dst.c_str(),parked.c_str())!=0){
                    const int err=errno;Remove(tmp);RecordFailure("Park existing file",dst,err);return false;
                }
            }
            if(rename(tmp.c_str(),dst.c_str())!=0){
                const int err=errno;
                if(!Exists(dst)&&Exists(parked))rename(parked.c_str(),dst.c_str());
                Remove(tmp);RecordFailure("Activate replacement",dst,err);return false;
            }
            if(!Same(src,dst)){
                RecordFailure("Verify replacement",dst,0);
                if(Exists(parked)&&Remove(dst))rename(parked.c_str(),dst.c_str());
                return false;
            }
            // Do not fail a verified replacement because a redundant old copy is locked.
            if(!Remove(parked))RecordFailure("Clean old copy",dst,errno);
            return true;
        }
        struct Writer {FILE *fp; uint64_t bytes=0,limit=0;uLong crc=0;};
        size_t Extract(void *arg,uint64_t offset,const void *data,size_t n){
            auto &w=*static_cast<Writer*>(arg);
            if(offset!=w.bytes||n>w.limit-w.bytes)return 0;
            if(fwrite(data,1,n,w.fp)!=n)return 0;
            w.crc=crc32(w.crc,static_cast<const Bytef*>(data),static_cast<uInt>(n));
            w.bytes+=n;return n;
        }
        void ClearStage(){
            for(size_t k=0;k<Count;k++)Remove(W("stage-",k));
        }
        bool Stage(std::string &message,uint64_t &largest){
            ClearStage();largest=0;
            auto z=zip_open(Package,0,'r');
            if(!z){message="Cannot open /glassnx/update.zip";return false;}
            unsigned seen=0;uint64_t total=0;bool ok=true;
            const auto n=zip_entries_total(z);
            if(n<=0||n>300)ok=false;
            for(ssize_t i=0;ok&&i<n;i++){
                if(zip_entry_openbyindex(z,i)!=0){ok=false;break;}
                const char *name=zip_entry_name(z);
                if(!name){ok=false;zip_entry_close(z);break;}
                for(size_t k=0;k<Count;k++)if(strcmp(name,Files[k])==0){
                    if(seen&(1u<<k)){ok=false;break;}
                    const auto size=zip_entry_size(z);
                    if(zip_entry_isdir(z)||size==0||size>64ULL*1024*1024||total+size>128ULL*1024*1024){ok=false;break;}
                    const auto path=W("stage-",k);
                    auto fp=fopen(path.c_str(),"wb");if(!fp){ok=false;break;}
                    Writer w{fp,0,size,crc32(0L,Z_NULL,0)};
                    const int rc=zip_entry_extract(z,Extract,&w);
                    const bool closed=fclose(fp)==0;
                    if(rc!=0||!closed||w.bytes!=size||w.crc!=zip_entry_crc32(z)){ok=false;break;}
                    seen|=1u<<k;total+=size;largest=std::max<uint64_t>(largest,size);break;
                }
                if(zip_entry_close(z)!=0)ok=false;
            }
            zip_close(z);
            if(!ok||seen!=All){ClearStage();message="Invalid or incomplete GlassNX ZIP. Previous rollback retained. Use the full inner release ZIP, not the Actions outer archive.";return false;}
            auto fp=fopen(W("stage-",Count-1).c_str(),"rb");
            char line[128]={},commit[128]={};
            ul::glassnx::ReleaseVersion version{};
            const bool valid=fp&&fgets(line,sizeof(line),fp)&&fgets(commit,sizeof(commit),fp)&&ul::glassnx::ParseBuildIdentifier(line,commit,version)&&fgetc(fp)==EOF&&!ferror(fp);
            if(fp)fclose(fp);
            if(!valid){ClearStage();message="Invalid GlassNX build identifier. Previous rollback retained.";return false;}
            return true;
        }
        bool WriteJournal(bool active,unsigned mask){
            auto fp=fopen(W("pending.tmp").c_str(),"wb");if(!fp)return false;
            const bool wrote=fprintf(fp,"GNX1 %u %u\n",active?1u:0u,mask)>0;
            const bool closed=fclose(fp)==0;
            return wrote&&closed&&rename(W("pending.tmp").c_str(),W("pending").c_str())==0;
        }
        bool ReadJournal(const std::string &path,bool &active,unsigned &mask){
            auto fp=fopen(path.c_str(),"rb");if(!fp)return false;
            unsigned a=0,m=0;const bool ok=fscanf(fp,"GNX1 %u %u",&a,&m)==2&&a<=1&&(m&~All)==0&&(m&((1u<<(ManagerIndex+1))-1))==((1u<<(ManagerIndex+1))-1);
            fclose(fp);if(!ok)return false;
            active=a!=0;mask=m;return true;
        }
        bool Restore(const std::string &journal,std::string &message,const InstallProgress &progress){
            bool active=false;unsigned mask=0;
            if(!ReadJournal(journal,active,mask)){message="No valid recovery journal";return false;}
            for(size_t k=0;k<Count;k++)if((mask&(1u<<k))&&!Exists(W("old-",k))){message="Recovery backup incomplete";return false;}
            // Never remove an unrelated HOME override.
            if(Exists(Active)&&!Same(Active,W("old-",0))&&!Same(Active,W("new-",0))){message="Different HOME override present; recovery stopped";return false;}
            if(!Remove(Active)){message="Could not disable HOME override";return false;}
            for(size_t k=0;k<Count;k++){
                Report(progress,"Restoring previous files",k,Count+1);
                const bool ok=(mask&(1u<<k))?Replace(W("old-",k),Dest(k)):Remove(Dest(k));
                if(!ok){message="Recovery stopped at file "+std::to_string(k+1)+"/"+std::to_string(Count)+". HOME disabled. See uManager log. "+Failure;return false;}
            }
            Report(progress,"Restoring HOME",Count,Count+1);
            if(active&&!Replace(W("old-",0),Active)){message="Recovery files restored; HOME remains disabled. Retry recovery.";return false;}
            if(!Remove(journal)){message="Files restored but recovery journal could not be cleared";return false;}
            Report(progress,"Recovery complete",Count+1,Count+1);
            message="Previous GlassNX files restored. Restart console.";return true;
        }
    }
    void SetGlassRecoveryMode(bool enabled){RecoveryMode=enabled;}
    bool IsGlassRecoveryMode(){return RecoveryMode;}
    bool GlassUpdatePending(){return Exists(W("pending"));}
    bool DisableHomeForRecovery(std::string &message){
        if(!GlassUpdatePending()){message="No interrupted update. Use the normal HOME toggle.";return false;}
        if(Absent(Active)){message="HOME override already absent. Restart to use Nintendo HOME.";return true;}
        if(!NonemptyFile(Active)){message="Cannot inspect HOME override; no files changed.";return false;}
        // Only remove an override with a byte-identical retained copy. Never
        // remove other HOME replacements, themes, or the recovery journal.
        bool known=false;
        for(const auto &candidate:{Dest(0),W("old-",0),W("new-",0)}){
            if(NonemptyFile(candidate)&&Same(Active,candidate)){known=true;break;}
        }
        if(!known){message="HOME override does not match a retained GlassNX file. No files changed.";return false;}
        if(remove(Active)!=0||!Absent(Active)){
            RecordFailure("Disable HOME for recovery",Active,errno);
            message="Could not verify HOME override removal. "+Failure;return false;
        }
        message="GlassNX HOME disabled. Restart to use Nintendo HOME. The interrupted update, backups and settings remain intact.";
        return true;
    }
    bool FinishVerifiedGlassUpdate(std::string &message){
        if(!IsGlassRecoveryMode()){message="Open the separate GlassNXRecovery app first.";return false;}
        bool active=false;unsigned mask=0;
        if(!ReadJournal(W("pending"),active,mask)){message="No valid pending recovery journal. Nothing changed.";return false;}
        bool installed=true,backups=true;
        for(size_t k=0;k<Count;k++){
            if(!NonemptyFile(W("new-",k))||!Same(W("new-",k),Dest(k)))installed=false;
            if((mask&(1u<<k))&&!NonemptyFile(W("old-",k)))backups=false;
        }
        const bool home=active?(NonemptyFile(Active)&&Same(Active,W("new-",0))):Absent(Active);
        if(!ul::glassnx::CanFinishPendingUpdate(true,installed,backups,home,!Absent(W("last")))){
            message=!installed?"Installed files do not match the staged update. Restore previous instead.":
                    !backups?"Rollback backup incomplete. No changes made.":
                    !home?"HOME activation does not match the journal. Restore previous instead.":
                    "Existing rollback journal or storage error. No changes made.";
            return false;
        }
        if(rename(W("pending").c_str(),W("last").c_str())!=0){
            RecordFailure("Finish verified update",W("last"),errno);
            message="Could not finalize update journal. "+Failure;return false;
        }
        // Preserve the ZIP: it may have been replaced since the interrupted run.
        message="Installed files match the staged update. Rollback retained. Restart console.";
        return true;
    }
    bool PrepareGlassRecovery(std::string &message){
        if(RecoveryMode)return true;
        if(!Replace(Dest(ManagerIndex),Recovery)){
            message="Cannot prepare separate recovery NRO. "+Failure;return false;
        }
        message="Recovery is ready. Exit Manager (+), open GlassNXRecovery in Homebrew Menu, then select Install ZIP or Restore previous. Do not delete the update-work folder.";
        return true;
    }
    bool RestoreGlassUpdate(std::string &message,const InstallProgress &progress){
        if(!RecoveryMode){message="Open GlassNXRecovery to restore; the Manager executable must not be running.";return false;}
        Failure.clear();
        if(GlassUpdatePending())return Restore(W("pending"),message,progress);
        if(!Exists(W("last"))){message="No previous update backup";return false;}
        if(rename(W("last").c_str(),W("pending").c_str())!=0){message="Cannot start recovery";return false;}
        return Restore(W("pending"),message,progress);
    }
    bool InstallGlassUpdate(std::string &message,const InstallProgress &progress){
        if(!RecoveryMode){message="Open GlassNXRecovery to install; the Manager executable must not be running.";return false;}
        Failure.clear();
        if(GlassUpdatePending()){message="Interrupted update detected. Restore previous version first.";return false;}
        if(!IsBasePresent()||!Exists(Dest(ManagerIndex))){message="Current GlassNX installation incomplete";return false;}
        const bool active=IsSystemActive();
        if(Exists(Active)&&!active){message="Different HOME override installed. Update stopped.";return false;}
        if(mkdir("sdmc:/glassnx/update-work",0777)!=0&&errno!=EEXIST){message="Cannot create update workspace";return false;}
        // Validation uses separate files, leaving the previous rollback intact
        // until the new ZIP, installed inputs and available capacity are checked.
        Report(progress,"Validating update archive",0,Count*2+3);
        uint64_t largest=0;
        if(!Stage(message,largest))return false;
        uint64_t backup=0;
        for(size_t k=0;k<Count;k++){
            struct stat st{};
            const auto dest=Dest(k);
            if(stat(dest.c_str(),&st)!=0){
                if(k==Count-1&&errno==ENOENT)continue;
                ClearStage();message="Required installed file missing or unreadable. Previous rollback retained.";return false;
            }
            if(!S_ISREG(st.st_mode)||st.st_size<=0||static_cast<uint64_t>(st.st_size)>64ULL*1024*1024){
                ClearStage();message="Unexpected installed file size. Previous rollback retained.";return false;
            }
            backup+=static_cast<uint64_t>(st.st_size);
            largest=std::max(largest,static_cast<uint64_t>(st.st_size));
        }
        struct statvfs capacity{};
        if(statvfs("sdmc:/",&capacity)!=0||!capacity.f_frsize){
            ClearStage();message="Cannot verify SD free space. Previous rollback retained.";return false;
        }
        const uint64_t free=static_cast<uint64_t>(capacity.f_bavail)*capacity.f_frsize;
        if(!ul::glassnx::HasUpdateSpace(free,backup,largest)){
            ClearStage();message="Not enough SD space for safe backup and replacement. Previous rollback retained.";return false;
        }
        if(!Exists(Recovery)){ClearStage();message="Recovery NRO missing. Previous rollback retained.";return false;}
        // All preflight checks passed. Replace the old rollback generation only
        // now; no live HOME files are modified before the new journal is written.
        if(!Remove(W("last"))){ClearStage();message="Cannot clear old recovery journal";return false;}
        for(size_t k=0;k<Count;k++){
            // Both names are in the same workspace. Promote the validated file
            // by rename rather than holding a second copy of the whole ZIP.
            const auto from=W("stage-",k),to=W("new-",k);
            if(!Remove(to)||rename(from.c_str(),to.c_str())!=0){
                RecordFailure("Promote verified file",to,errno);
                ClearStage();message="Could not prepare verified update; installed files unchanged. "+Failure;return false;
            }
        }
        ClearStage();
        unsigned mask=0;
        for(size_t k=0;k<Count;k++){
            Report(progress,"Backing up installed files",k+1,Count*2+3);
            if(Exists(Dest(k))){
                if(!Copy(Dest(k),W("old-",k))||!Same(Dest(k),W("old-",k))){message="Backup failed; installation unchanged";return false;}
                mask|=1u<<k;
            } else if(k!=Count-1){message="Required installed file missing";return false;}
        }
        // The separate recovery executable is already running. Never replace it here.
        if(!Exists(Recovery)){message="Recovery NRO missing; no changes made";return false;}
        if(!WriteJournal(active,mask)){message="Could not create recovery journal";return false;}
        if(active&&!Remove(Active)){message="Could not disable HOME; restore using manager";return false;}
        for(size_t k=0;k<Count;k++){
            Report(progress,"Installing verified files",Count+k+1,Count*2+3);
            if(Replace(W("new-",k),Dest(k)))continue;
            const auto install_error=Failure;
            std::string recovery;
            const bool restored=Restore(W("pending"),recovery,progress);
            message=restored?"Update failed; previous files restored. "+install_error:recovery;
            return false;
        }
        // Enable only after all new binaries were verified. Preserve disabled state.
        Report(progress,"Activating verified HOME",Count*2+1,Count*2+3);
        if(active&&!Replace(W("new-",0),Active)){
            std::string recovery;
            const bool restored=Restore(W("pending"),recovery,progress);
            message=restored?"Activation failed; previous files restored":recovery;return false;
        }
        if(rename(W("pending").c_str(),W("last").c_str())!=0){message="Files installed; recovery journal remains. Restore or reboot carefully.";return false;}
        Remove(Package);
        Report(progress,"Update complete",Count*2+3,Count*2+3);
        message="GlassNX updated. Previous files backed up. Restart console.";return true;
    }
}
