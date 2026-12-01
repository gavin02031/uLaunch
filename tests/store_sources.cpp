#include <ul/glassnx/StoreSources.hpp>
#include <cassert>
#include <set>
using namespace ul::glassnx;
int main(){
    assert(StoreSlotFile(0,"catalog.json")=="catalog.json");
    assert(StoreSlotFile(0,"source.txt")=="source.txt");
    std::set<std::string> files;
    for(int i=0;i<StoreSourceCount;i++){
        assert(files.insert(StoreSlotFile(i,"catalog.json")).second);
        assert(files.insert(StoreSlotFile(i,"source.txt")).second);
        assert(StoreDecodeSlot(std::to_string(i))==i);
    }
    assert(StoreSlotFile(-1,"catalog.json").empty());
    assert(StoreSlotFile(StoreSourceCount,"catalog.json").empty());
    assert(StoreSlotFile(1,"../other").empty());
    assert(StoreDecodeSlot("9")==0&&StoreDecodeSlot("1\n")==0);
}
