#include <ul/glassnx/Browser.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    assert(BrowserUrl("https://example.org/docs"));
    assert(BrowserHost("https://example.org/docs?private=1")=="example.org");
    assert(!BrowserUrl("http://example.org"));
    assert(!BrowserUrl("https://user@example.org"));
    assert(!BrowserUrl("https://example.org/"+std::string(500,'a')));
    assert(BrowserBookmarkFile(0)=="browser-0.txt");
    assert(BrowserBookmarkFile(-1).empty()&&BrowserBookmarkFile(4).empty());
}
