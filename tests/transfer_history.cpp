#include <ul/glassnx/TransferHistory.hpp>
#include <cassert>
using ul::glassnx::TransferHistory;
int main(){
    TransferHistory h;h.Update(0,0);h.Update(512,500);assert(h.Count()==0);
    h.Update(1024,1000);assert(h.Count()==1&&h.RecentRate()==1024);
    h.Update(3072,2000);assert(h.Peak()==2048&&h.RecentRate()==1536);
    assert(h.Eta(3072,6144)==2);assert(h.Eta(6144,6144)==0);
    for(unsigned i=3;i<80;i++)h.Update(3072+(i-2)*1024,i*1000);
    assert(h.Count()==30&&h.Peak()==1024&&h.RecentRate()==1024);
    h.Update(0,81000);assert(h.Count()==0&&h.Eta(0,5000)==0);
    h.Update(0,82000);assert(h.RecentRate()==0);
    h.Reset();assert(h.Count()==0);
}
