#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <cerrno>
#include <string>
#include <vector>
#include <set>
namespace ul::glassnx {
using SmoU32=std::uint32_t;
using SmoU64=std::uint64_t;
inline constexpr SmoU64 SmoTitleId=0x0100000000010000ULL;
inline constexpr size_t SmoMaxSave=4*1024*1024;
struct SmoProgress {SmoU32 moons=0,worlds=0;};
struct SmoGoal {const char *name,*description;SmoU32 target;bool world;};
inline constexpr std::array<SmoGoal,12> SmoGoals{{
    {"First Moon","Collect 1 distinct Power Moon",1,false},
    {"Moon Hunter","Collect 10 distinct Power Moons",10,false},
    {"Lunar Explorer","Collect 50 distinct Power Moons",50,false},
    {"Century of Moons","Collect 100 distinct Power Moons",100,false},
    {"Lunar Collector","Collect 250 distinct Power Moons",250,false},
    {"Moon Master","Collect 500 distinct Power Moons",500,false},
    {"Fossil Falls","Unlock Cascade Kingdom",1,true},
    {"Desert Journey","Unlock Sand Kingdom",2,true},
    {"New Donk City","Unlock Metro Kingdom",7,true},
    {"Bowser's Stronghold","Unlock Bowser's Kingdom",12,true},
    {"To the Moon","Unlock Moon Kingdom",13,true},
    {"Homecoming","Unlock Mushroom Kingdom",14,true}
}};
inline bool SmoGoalMet(const SmoProgress &p,size_t i){
    if(i>=SmoGoals.size())return false;
    const auto &g=SmoGoals[i];return g.world?(p.worlds&(1u<<g.target))!=0:p.moons>=g.target;
}
// Read-only, bounded subset of little-endian BYML v3. Format references:
// switchbrew.org/wiki/Mario_Odyssey_(Save_Format)
// github.com/anorum/mario_odyssey_save_editor (save_model.py / byml_parser.py).
// Only inspect WorldInfo and ShineData; never deserialize arbitrary nested nodes.
class SmoReader {
    const std::vector<std::uint8_t> &b;
    bool ok=true;
    size_t keys=0,key_count=0;
    bool Range(size_t p,size_t n) const{return p<=b.size()&&n<=b.size()-p;}
    SmoU32 Word(size_t p){
        if(!Range(p,4)){ok=false;return 0;}
        return SmoU32(b[p])|(SmoU32(b[p+1])<<8)|(SmoU32(b[p+2])<<16)|(SmoU32(b[p+3])<<24);
    }
    size_t Offset(SmoU32 v){if(v<16||v>b.size()-16){ok=false;return 0;}return size_t(v)+16;}
    bool Node(size_t p,unsigned type,size_t limit,size_t &n){
        const auto w=Word(p);n=w>>8;
        return ok&&(w&255)==type&&n<=limit;
    }
    bool KeyEquals(size_t index,const char *name){
        if(index>=key_count){ok=false;return false;}
        const size_t rel=Word(keys+4+4*index);
        if(!ok||rel<4+4*key_count||rel>b.size()-keys){ok=false;return false;}
        size_t p=keys+rel,i=0;
        for(;i<128&&Range(p+i,1);++i){
            if(b[p+i]==0)return name[i]==0;
            if(name[i]==0||b[p+i]!=static_cast<unsigned char>(name[i]))return false;
        }
        return false;
    }
    struct Value {unsigned type=0;SmoU32 raw=0;};
    bool Get(size_t p,const char *name,Value &v){
        size_t n=0;if(!Node(p,0xc1,4096,n)||!Range(p+4,n*8))return false;
        bool found=false;
        for(size_t i=0;i<n;++i){
            const auto h=Word(p+4+i*8);
            if(KeyEquals(h&0xffffff,name)){
                if(found)return false;
                v={h>>24,Word(p+8+i*8)};found=true;
            }
        }
        return ok&&found;
    }
    bool Array(Value v,size_t limit,size_t &n,size_t &p,size_t &vals){
        if(v.type!=0xc0)return false;
        p=Offset(v.raw);if(!ok||!Node(p,0xc0,limit,n))return false;
        vals=p+4+((n+3)&~size_t(3));return Range(p+4,n)&&Range(vals,n*4);
    }
    bool Entry(size_t p,size_t vals,size_t i,size_t &out){
        if(b[p+4+i]!=0xc1)return false;
        out=Offset(Word(vals+i*4));return ok;
    }
    bool Int(Value v,SmoU32 &out){if(v.type!=0xd1&&v.type!=0xd3)return false;out=v.raw;return true;}
public:
    explicit SmoReader(const std::vector<std::uint8_t> &data):b(data){}
    bool Read(SmoProgress &result){
        if(b.size()<32||b.size()>SmoMaxSave||b[16]!='Y'||b[17]!='B'||b[18]!=3||b[19]!=0)return false;
        // Save header CRC32 covers bytes after the checksum.
        SmoU32 crc=0xffffffffu;
        for(size_t i=4;i<b.size();++i){crc^=b[i];for(int j=0;j<8;++j)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}
        if((crc^0xffffffffu)!=Word(0))return false;
        keys=Offset(Word(20));const auto root=Offset(Word(28));
        if(!ok||!Node(keys,0xc2,8192,key_count)||!key_count||!Range(keys+4,key_count*4))return false;
        Value worlds,shines;
        if(!Get(root,"WorldInfo",worlds)||!Get(root,"ShineData",shines))return false;
        SmoProgress next{};size_t n=0,p=0,vals=0;
        if(!Array(worlds,64,n,p,vals)||!n)return false;
        for(size_t i=0;i<n;++i){
            size_t obj=0;Value v;SmoU32 id=0;
            if(!Entry(p,vals,i,obj)||!Get(obj,"UnlockedWorldId",v)||!Int(v,id))return false;
            if(id==0xffffffffu)continue;
            if(id>63)return false;
            if(id<32)next.worlds|=1u<<id;
        }
        if(!Array(shines,4096,n,p,vals)||!n)return false;
        std::set<SmoU32> ids;
        for(size_t i=0;i<n;++i){
            size_t obj=0;Value got,idv;SmoU32 id=0;
            if(!Entry(p,vals,i,obj)||!Get(obj,"IsGet",got)||got.type!=0xd0||got.raw>1||
               !Get(obj,"UniqueId",idv)||!Int(idv,id))return false;
            if(got.raw){if(id==0xffffffffu)return false;ids.insert(id);}
        }
        if(!ok||ids.size()>4096)return false;
        next.moons=static_cast<SmoU32>(ids.size());result=next;return true;
    }
};
struct SmoJournal {
    SmoProgress best{};
    bool observed=false;
    std::array<SmoU64,12> unlocked{};
    unsigned Observe(const SmoProgress &p,SmoU64 now){
        if(!now)return 0;
        const bool first=!observed;observed=true;
        best.moons=std::max(best.moons,p.moons);best.worlds|=p.worlds;
        unsigned mask=0;
        for(size_t i=0;i<unlocked.size();++i)if(!unlocked[i]&&SmoGoalMet(best,i)){
            unlocked[i]=now;if(!first)mask|=1u<<i;
        }
        return mask;
    }
    unsigned Count() const{unsigned n=0;for(auto t:unlocked)if(t)++n;return n;}
    std::vector<size_t> EarnedByObservation() const{
        std::vector<size_t> goals;
        for(size_t i=0;i<unlocked.size();++i)if(unlocked[i])goals.push_back(i);
        std::stable_sort(goals.begin(),goals.end(),[&](size_t a,size_t b){
            return unlocked[a]>unlocked[b];
        });
        return goals;
    }
    bool Load(const std::string &path){
        *this={};auto fp=fopen(path.c_str(),"rb");if(!fp)return errno==ENOENT;
        SmoJournal next;unsigned m=0,w=0,o=0;
        bool ok=fscanf(fp,"GlassNXSmo 1 %u %x %u",&m,&w,&o)==3&&m<=4096&&o<=1;
        next.best={m,w};next.observed=o!=0;
        for(size_t i=0;i<next.unlocked.size();++i){
            unsigned long long t=0;
            if(fscanf(fp,"%llu",&t)!=1){ok=false;break;}
            next.unlocked[i]=t;
            if((t!=0)!=(next.observed&&SmoGoalMet(next.best,i)))ok=false;
        }
        char extra=0;if(fscanf(fp," %c",&extra)==1||ferror(fp))ok=false;
        fclose(fp);if(ok)*this=next;return ok;
    }
    bool Save(const std::string &path) const{
        const auto tmp=path+".tmp";auto fp=fopen(tmp.c_str(),"wb");if(!fp)return false;
        bool ok=fprintf(fp,"GlassNXSmo 1 %u %x %u",best.moons,best.worlds,unsigned(observed))>0;
        for(auto t:unlocked)if(fprintf(fp," %llu",static_cast<unsigned long long>(t))<0)ok=false;
        if(fputc('\n',fp)==EOF)ok=false;
        if(fclose(fp)!=0)ok=false;
        if(ok&&rename(tmp.c_str(),path.c_str())==0)return true;
        remove(tmp.c_str());return false;
    }
};
}
