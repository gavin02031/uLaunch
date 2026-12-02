#include <ul/glassnx/StoreUpdates.hpp>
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
    using State=ul::glassnx::StoreUpdateState;
    assert(ul::glassnx::StoreCompareInstalled(false,"",false,"","1.2")==State::NotFound);
    assert(ul::glassnx::StoreCompareInstalled(true,"1.0",false,"","1.2")==State::Available);
    assert(ul::glassnx::StoreCompareInstalled(false,"",true,"1.2","1.2")==State::Current);
    assert(ul::glassnx::StoreCompareInstalled(true,"2.0",true,"2.0","1.2")==State::Newer);
    assert(ul::glassnx::StoreCompareInstalled(true,"1.0",true,"2.0","3.0")==State::Conflict);
    assert(ul::glassnx::StoreCompareInstalled(true,"dev",false,"","1.2")==State::Unknown);
}
