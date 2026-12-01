#include <ul/glassnx/ReleaseVersion.hpp>
#include <cassert>
int main(){
 using namespace ul::glassnx;
 ReleaseVersion a{},b{};
 assert(ParseReleaseTag("GlassNX-v0.41",a));
 assert(ParseReleaseTag("GlassNX-v0.100",b)&&b>a);
 assert(ParseReleaseVersion("1.0.2",b)&&b>a);
 for(auto s:{"GlassNX-v0.01","GlassNX-v0.41/","GlassNX-v0","GlassNX-v0.41.1.2","GlassNX-v99999.1","GlassNX-v0.41-beta"})assert(!ParseReleaseTag(s,b));
 const std::string file="GlassNX-v0.41.zip",hash(64,'a');std::string out;
 assert(ParseReleaseChecksum(hash+"  "+file+"\n",file,out)&&out==hash);
 assert(!ParseReleaseChecksum(hash+"  other.zip\n",file,out));
 assert(!ParseReleaseChecksum(hash+"  "+file+"\nextra",file,out));
}
