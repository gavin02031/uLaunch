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
    std::uint8_t raw[0x80]{};
    raw[0]=4;raw[8]=5;raw[16]=10;raw[24]=20;
    raw[32]=5;raw[40]=1;raw[41]=1;
    const auto parts=DecodeStorageBreakdown(raw,sizeof(raw),4);
    assert(parts.application==5&&parts.patch==10&&parts.addon==20&&parts.Total()==35);
    const auto sdparts=DecodeStorageBreakdown(raw,sizeof(raw),5);
    assert(sdparts.application==257&&sdparts.patch==0&&sdparts.addon==0);
    std::vector<StorageSoftware> breakdown{{10,"One",3},{11,"Two",2},{12,"Unknown",2}};
    breakdown[0].internal_parts=parts;breakdown[0].sd_parts=sdparts;
    breakdown[1].sd_parts={100,20,5};
    const auto summary=SummarizeStorage(breakdown,true);
    assert(summary.known.application==357&&summary.known.patch==20&&summary.known.addon==5);
    assert(summary.unknown==1&&!summary.overflow);
    assert(UnclassifiedBytes(summary,1000,500)==118);
    assert(UnclassifiedBytes(summary,1000,900)==-1);
    assert(UnclassifiedBytes(summary,1000,-1)==-1);
    assert(SummarizeStorage(breakdown,false).known.Total()==35);
    breakdown[1].sd_parts={std::numeric_limits<std::int64_t>::max(),0,0};
    assert(SummarizeStorage(breakdown,true).overflow);
    assert(DecodeOccupiedSize(raw,sizeof(raw),4)==35);
    assert(DecodeOccupiedSize(raw,sizeof(raw),5)==257);
    assert(DecodeOccupiedSize(raw,127,4)==-1);
    assert(DecodeOccupiedSize(nullptr,sizeof(raw),4)==-1);
    raw[64]=4;assert(DecodeOccupiedSize(raw,sizeof(raw),4)==-1);raw[64]=0;
    raw[15]=128;assert(DecodeOccupiedSize(raw,sizeof(raw),4)==-1);raw[15]=0;
    raw[0]=0;assert(DecodeOccupiedSize(raw,sizeof(raw),4)==-1);raw[0]=4;
    raw[8]=255;for(int i=9;i<15;++i)raw[i]=255;raw[15]=127;
    assert(DecodeOccupiedSize(raw,sizeof(raw),4)==-1);
    assert(FormatStorageBytes(-1)=="Size unavailable");
    assert(FormatStorageBytes(0)=="0 B");
    assert(FormatStorageBytes(1073741824)=="1.00 GiB");
    all[0].sd_bytes=10; // first sorted A, id 2
    for(auto &item:all)if(item.id==4)item.sd_bytes=20;
    sd=FilterStorage(all,true);assert(sd[0].id==4&&sd[1].id==2);
    assert(FreedStorageBytes(10,100)==90);
    assert(FreedStorageBytes(10,10)==0);
    assert(FreedStorageBytes(-1,100)==-1);
    assert(FreedStorageBytes(100,10)==-1);
    StorageSoftware removable{42,"Game",3,100,200,true};
    assert(CanRemoveSoftware(removable,true)&&CanRemoveSoftware(removable,false));
    removable.named=false;assert(!CanRemoveSoftware(removable,true));removable.named=true;
    removable.sd_bytes=-1;assert(!CanRemoveSoftware(removable,true)&&CanRemoveSoftware(removable,false));
    removable.sd_bytes=0;assert(!CanRemoveSoftware(removable,true));
    removable.location=5;assert(!CanRemoveSoftware(removable,false));
    for(unsigned location=0;location<16;++location){
        assert(CanArchiveStorage(location,false)==(location==1||location==3));
        assert(CanArchiveStorage(location,true)==(location==2||location==3));
    }
}
