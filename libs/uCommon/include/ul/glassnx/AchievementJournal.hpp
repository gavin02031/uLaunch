#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cerrno>
#include <string>
#include <map>
#include <vector>
namespace ul::glassnx {
    using U64=std::uint64_t;
    struct AchievementDef {const char *name,*description; U64 target; bool time;};
    inline constexpr std::array<AchievementDef,6> AchievementDefs{{
        {"First launch","Launch once",1,false},{"Regular player","Launch 5 times",5,false},
        {"Dedicated player","Launch 20 times",20,false},{"First hour","Play for 1 hour",60,true},
        {"Ten hours","Play for 10 hours",600,true},{"Fifty hours","Play for 50 hours",3000,true}
    }};
    struct TitleProgress {U64 minutes=0,launches=0;bool observed=false;std::array<U64,6> unlocked{};};
    struct ActivityEvent {U64 title=0,when=0;unsigned kind=0;}; // 0 launch, 1..6 milestone
    struct AchievementJournal {
        std::map<U64,TitleProgress> titles;
        std::vector<ActivityEvent> events;
        static constexpr size_t MaxTitles=1024,MaxEvents=256;
        bool Append(U64 title,U64 when,unsigned kind){
            if(!title||!when||kind>6)return false;
            if(events.size()>=MaxEvents)events.erase(events.begin());
            events.push_back({title,when,kind});return true;
        }
        unsigned Observe(U64 id,U64 minutes,U64 launches,U64 now){
            if(!id||!now||(!titles.count(id)&&titles.size()>=MaxTitles))return 0;
            auto &p=titles[id];const bool first=!p.observed;p.observed=true;
            p.minutes=std::max(p.minutes,minutes);p.launches=std::max(p.launches,launches);
            unsigned newly=0;
            for(unsigned i=0;i<AchievementDefs.size();++i){
                const auto &d=AchievementDefs[i];
                if(!p.unlocked[i]&&(d.time?p.minutes:p.launches)>=d.target){
                    p.unlocked[i]=now;
                    // Existing history is imported silently; dates mean first observed.
                    if(!first){newly|=1u<<i;Append(id,now,i+1);}
                }
            }
            return newly;
        }
        bool Load(const std::string &path){
            titles.clear();events.clear();
            auto fp=fopen(path.c_str(),"rb");if(!fp)return errno==ENOENT;
            AchievementJournal next;char line[384]{};bool ok=fgets(line,sizeof(line),fp)&&std::string(line)=="GlassNXAchievements 1\n";
            unsigned lines=0;
            while(ok&&fgets(line,sizeof(line),fp)){
                if(++lines>MaxTitles+MaxEvents){ok=false;break;}
                if(line[0]=='T'){
                    unsigned long long id=0,m=0,l=0,u[6]{};unsigned observed=0;
                    if(sscanf(line,"T %llx %llu %llu %u %llu %llu %llu %llu %llu %llu",&id,&m,&l,&observed,&u[0],&u[1],&u[2],&u[3],&u[4],&u[5])!=10||!id||observed>1||next.titles.count(id)||next.titles.size()>=MaxTitles){ok=false;break;}
                    TitleProgress p;p.minutes=m;p.launches=l;p.observed=observed!=0;
                    for(unsigned i=0;i<6;i++)p.unlocked[i]=u[i];
                    next.titles.emplace(id,p);
                }else if(line[0]=='E'){
                    unsigned long long id=0,t=0;unsigned k=0;
                    if(sscanf(line,"E %llx %llu %u",&id,&t,&k)!=3||!id||!t||k>6||next.events.size()>=MaxEvents){ok=false;break;}
                    next.events.push_back({id,t,k});
                }else ok=false;
            }
            if(ferror(fp))ok=false;
            fclose(fp);
            if(ok){titles.swap(next.titles);events.swap(next.events);}return ok;
        }
        bool Save(const std::string &path) const{
            const auto tmp=path+".tmp";auto fp=fopen(tmp.c_str(),"wb");if(!fp)return false;
            bool ok=fprintf(fp,"GlassNXAchievements 1\n")>0;
            for(const auto &v:titles){
                const auto &p=v.second;
                if(fprintf(fp,"T %016llx %llu %llu %u",static_cast<unsigned long long>(v.first),static_cast<unsigned long long>(p.minutes),static_cast<unsigned long long>(p.launches),unsigned(p.observed))<0)ok=false;
                for(auto t:p.unlocked)if(fprintf(fp," %llu",static_cast<unsigned long long>(t))<0)ok=false;
                if(fputc('\n',fp)==EOF)ok=false;
            }
            for(const auto &e:events)if(fprintf(fp,"E %016llx %llu %u\n",static_cast<unsigned long long>(e.title),static_cast<unsigned long long>(e.when),e.kind)<0)ok=false;
            if(fclose(fp)!=0)ok=false;
            if(ok&&rename(tmp.c_str(),path.c_str())==0)return true;
            remove(tmp.c_str());return false;
        }
    };
}
