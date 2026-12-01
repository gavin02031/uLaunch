#include <ul/glassnx/StorageIndex.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    std::vector<StorageSoftware> all{{4,"Z",2},{2,"A",3},{3,"A",5},{1,"B",1},{5,"C",8},{6,"D",0}};
    SortStorage(all);
    auto internal=FilterStorage(all,false),sd=FilterStorage(all,true);
    assert(internal.size()==3&&sd.size()==2);
    assert(internal[0].id==2&&internal[1].id==3&&internal[2].id==1);
    assert(sd[0].id==2&&sd[1].id==4);
    assert(StorageSelection(internal,1,0)==2);
    assert(StorageSelection(sd,1,9)==1);
    assert(StorageSelection({},1,9)==0);
    for(unsigned location=0;location<16;++location){
        assert(CanArchiveStorage(location,false)==(location==1||location==3));
        assert(CanArchiveStorage(location,true)==(location==2||location==3));
    }
}
