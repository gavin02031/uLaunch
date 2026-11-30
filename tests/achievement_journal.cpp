#include <ul/glassnx/AchievementJournal.hpp>
#include <cassert>
#include <cstdlib>
#include <unistd.h>
int main(){
    using namespace ul::glassnx;
    char dir[]="/tmp/glassnx-achievements-XXXXXX";assert(mkdtemp(dir));
    const std::string path=std::string(dir)+"/user",other=std::string(dir)+"/other";
    AchievementJournal j;
    assert(j.Load(path)&&j.titles.empty());
    assert(j.Observe(10,45,2,100)==0); // historical import, no false new toast
    assert(j.titles[10].unlocked[0]==100);
    assert(j.Observe(10,60,5,200)==((1u<<1)|(1u<<3)));
    assert(j.events.size()==2);
    assert(j.Observe(10,0,0,300)==0); // system reset does not revoke unlocks
    assert(j.titles[10].minutes==60&&j.titles[10].launches==5);
    assert(j.Append(10,400,0));assert(j.Save(path));
    AchievementJournal reload;assert(reload.Load(path));
    assert(reload.titles.at(10).unlocked[3]==200&&reload.events.size()==3);
    assert(reload.Observe(10,60,5,500)==0);
    assert(reload.Load(other)&&reload.events.empty()&&reload.titles.empty());
    for(unsigned i=0;i<300;i++)assert(j.Append(10,500+i,0));
    assert(j.events.size()==AchievementJournal::MaxEvents);
    auto fp=fopen(other.c_str(),"wb");assert(fp);fputs("corrupt\n",fp);fclose(fp);
    assert(!reload.Load(other));assert(reload.titles.empty());
    unlink(path.c_str());unlink(other.c_str());rmdir(dir);
    puts("Achievement journal checks passed");
}
