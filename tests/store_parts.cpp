#include <ul/glassnx/StoreParts.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    assert(StorePartCount(0)==0);
    assert(StorePartCount(StoreMaxFileBytes+1)==0);
    assert(!StoreSplit(StoreSingleLimit)&&StorePartCount(StoreSingleLimit)==1);
    assert(StorePartCount(1ULL<<31)==2);
    assert(StorePartCount(1ULL<<32)==4);
    assert(StorePartCount((1ULL<<32)+1)==5);
    assert(StorePartLength((1ULL<<32)+1,4)==1);
    assert(StorePartLength((1ULL<<32)+1,5)==0);
    assert(StorePartCount(StoreMaxFileBytes)==64);
    assert(StoreWriteSpan(5ULL<<30,StorePartBytes-7,100)==7);
    assert(StoreWriteSpan(5ULL<<30,StorePartBytes,100)==100);
    assert(StoreWriteSpan(5ULL<<30,(5ULL<<30)-1,100)==1);
    assert(StoreWriteSpan(5ULL<<30,5ULL<<30,100)==0);
    assert(StorePartName(0)=="part-000"&&StorePartName(63)=="part-063");
    for(auto size:{StoreSingleLimit,StoreSingleLimit+1,StoreMaxFileBytes-1,StoreMaxFileBytes}){
        std::uint64_t sum=0;
        for(std::uint64_t i=0;i<StorePartCount(size);++i)sum+=StorePartLength(size,i);
        assert(sum==size);
    }
}
