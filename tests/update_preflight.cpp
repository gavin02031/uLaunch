#include <ul/glassnx/UpdatePreflight.hpp>
#include <cassert>
#include <limits>
using namespace ul::glassnx;
int main(){
    ReleaseVersion v{};
    const std::string sha="Commit: "+std::string(40,'a');
    assert(ParseBuildIdentifier("GlassNX v0.44\n",sha+"\n",v));
    assert((v==ReleaseVersion{0,44,0}));
    assert(ParseBuildIdentifier("GlassNX v0.43.1\r\n",sha+"\r\n",v));
    assert(!ParseBuildIdentifier("GlassNX v0.44evil",sha,v));
    assert(!ParseBuildIdentifier("GlassNX v0.44","Commit: "+std::string(40,'z'),v));
    assert(!ParseBuildIdentifier("GlassNX v0.44","",v));
    assert(!ParseBuildIdentifier("GlassNX v0.44",sha+"x",v));
    assert(HasUpdateSpace(UpdateReserve+100,60,40));
    assert(!HasUpdateSpace(UpdateReserve+99,60,40));
    assert(!HasUpdateSpace(0,0,0));
    assert(!HasUpdateSpace(UpdateReserve,UINT64_MAX,1));
    for(unsigned bits=0;bits<4;++bits)assert(CanParkHomeOverride(bits&1,bits&2)==(bits==3));
    for(unsigned bits=0;bits<32;++bits)
        assert(CanFinishPendingUpdate(bits&1,bits&2,bits&4,bits&8,bits&16)==(bits==15));
}
