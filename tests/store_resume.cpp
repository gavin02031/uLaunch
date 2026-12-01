#include <ul/glassnx/StoreResume.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    const auto g=StorePartBytes;
    std::uint64_t offset=0;
    assert(StoreResumePrefix(5*g,{g,g,123},offset)&&offset==2*g+123);
    assert(StoreResumePrefix(5*g,{g,g,0},offset)&&offset==2*g);
    assert(!StoreResumePrefix(5*g,{g,123,1},offset));
    assert(!StoreResumePrefix(5*g,{g+1},offset));
    assert(StoreResumePrefix(100,{50},offset)&&offset==50);
    assert(StoreResumePrefix(100,{},offset)&&offset==0);
    assert(!StoreResumePrefix(100,{100,0},offset));
    assert(StoreResumePrefix(5*g,{g,g,g,g,g},offset)&&offset==5*g);
    assert(StoreExactRange(" bytes 50-99/100\r\n",50,100));
    assert(!StoreExactRange("bytes 0-99/100",50,100));
    assert(!StoreExactRange("bytes 50-98/100",50,100));
    assert(!StoreExactRange("bytes 50-99/*",50,100));
    assert(!StoreExactRange("bytes 50-100/101",50,100));
    assert(!StoreExactRange("bytes 0-99/100",0,100));
    assert(StoreExactRange("bytes 4294967296-5368709119/5368709120",4*g,5*g));
}
