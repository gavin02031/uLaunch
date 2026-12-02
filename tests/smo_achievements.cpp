#include <ul/glassnx/SmoAchievements.hpp>
#include <cassert>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
using namespace ul::glassnx;
using Bytes=std::vector<std::uint8_t>;
static void Put(Bytes &b,size_t p,SmoU32 v){for(int i=0;i<4;++i)b[p+i]=static_cast<std::uint8_t>(v>>(i*8));}
static void Seal(Bytes &b){SmoU32 c=~0u;for(size_t i=4;i<b.size();++i){c^=b[i];for(int k=0;k<8;++k)c=(c>>1)^((0u-(c&1u))&0xedb88320u);}Put(b,0,~c);}
static Bytes Fixture(){
    Bytes b(512);b[16]='Y';b[17]='B';b[18]=3;
    // All offsets are relative to the BYML start at byte 16.
    Put(b,20,16);Put(b,28,160);
    const char *names[]={"WorldInfo","ShineData","UnlockedWorldId","IsGet","UniqueId"};
    Put(b,32,0xc2|(5u<<8));size_t p=60;
    for(size_t i=0;i<5;++i){Put(b,36+i*4,p-32);const auto n=strlen(names[i])+1;memcpy(b.data()+p,names[i],n);p+=n;}
    Put(b,176,0xc1|(2u<<8));Put(b,180,0xc0000000);Put(b,184,184);Put(b,188,0xc0000001);Put(b,192,224);
    Put(b,200,0xc0|(1u<<8));b[204]=0xc1;Put(b,208,200);
    Put(b,216,0xc1|(1u<<8));Put(b,220,0xd1000002);Put(b,224,7);
    Put(b,240,0xc0|(3u<<8));b[244]=b[245]=b[246]=0xc1;Put(b,248,256);Put(b,252,280);Put(b,256,304);
    for(size_t i=0;i<3;++i){const size_t q=272+i*24;Put(b,q,0xc1|(2u<<8));Put(b,q+4,0xd0000003);Put(b,q+8,i<2?1:0);Put(b,q+12,0xd1000004);Put(b,q+16,i<2?42:43);}
    Seal(b);return b;
}
int main(){
    SmoJournal cabinet;
    assert(cabinet.EarnedByObservation().empty());
    cabinet.unlocked[0]=100;
    cabinet.unlocked[3]=200;
    cabinet.unlocked[6]=200;
    assert((cabinet.EarnedByObservation()==std::vector<size_t>{3,6,0}));

    auto b=Fixture();SmoProgress p{};assert(SmoReader(b).Read(p));assert(p.moons==1&&p.worlds==(1u<<7));
    auto bad=b;bad[300]^=1;assert(!SmoReader(bad).Read(p));assert(p.moons==1);
    bad=b;Put(bad,184,0xfffffff0);Seal(bad);assert(!SmoReader(bad).Read(p));
    bad=b;Put(bad,280,2);Seal(bad);assert(!SmoReader(bad).Read(p));
    bad=b;Put(bad,188,0xc0000000);Seal(bad);assert(!SmoReader(bad).Read(p));
    SmoJournal j;assert(j.Observe(p,100)==0&&j.Count()==2);
    assert(j.Observe({10,(1u<<1)},200)==((1u<<1)|(1u<<6)));
    assert(j.Observe({0,0},300)==0&&j.Count()==4);
    char dir[]="/tmp/glassnx-smo-XXXXXX";assert(mkdtemp(dir));const std::string file=std::string(dir)+"/journal";
    assert(j.Save(file));SmoJournal k;assert(k.Load(file)&&k.Count()==4&&k.unlocked[1]==200);
    assert(k.Observe({10,0},400)==0);unlink(file.c_str());rmdir(dir);
    puts("SMO read-only progress parser and journal tests passed");
}
