#include <ul/glassnx/Browser.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    assert(BrowserUrl("https://example.org/docs"));
    assert(BrowserHost("https://example.org/docs?private=1")=="example.org");
    assert(!BrowserUrl("http://example.org"));
    assert(!BrowserUrl("https://user@example.org"));
    assert(!BrowserUrl("https://example.org/"+std::string(500,'a')));
    assert(BrowserNormalize("  example.org/docs  ")=="https://example.org/docs");
    assert(BrowserNormalize("http://example.org").empty());
    assert(BrowserNormalize("https://example.org/'x").empty());
    assert(BrowserNormalize("   ").empty());
    StoreItem transfer;
    std::string digest(64,'A');
    assert(BrowserTransfer("https://example.org/file","68719476736",digest,transfer));
    assert(transfer.bytes==StoreMaxFileBytes && transfer.sha256==std::string(64,'a'));
    assert(transfer.type=="file" && StoreSafeId(transfer.id));
    for(auto invalid:{"","0","-5","1e3","68719476737","123456789012345"})
        assert(!BrowserTransfer("https://example.org",invalid,digest,transfer));
    assert(!BrowserTransfer("http://example.org","23",digest,transfer));
    assert(!BrowserTransfer("https://example.org","23","abc",transfer));
    std::vector<std::string> h;
    BrowserRemember(h,"https://Example.org/path?token=secret");
    BrowserRemember(h,"https://another.org/");
    BrowserRemember(h,"https://EXAMPLE.ORG/new");
    assert(h.size()==2&&h[0]=="example.org"&&h[1]=="another.org");
    assert(BrowserHistoryEncode(h)=="example.org\nanother.org\n");
    assert(BrowserHistoryDecode(BrowserHistoryEncode(h))==h);
    assert(BrowserHistoryDecode("example.org/path\nuser@example.org\nexample.org\n").size()==1);
    for(int i=0;i<12;++i)BrowserRemember(h,"https://site"+std::to_string(i)+".org");
    assert(h.size()==BrowserHistoryLimit);
    assert(BrowserBookmarkFile(0)=="browser-0.txt");
    assert(BrowserBookmarkFile(-1).empty()&&BrowserBookmarkFile(4).empty());
}
