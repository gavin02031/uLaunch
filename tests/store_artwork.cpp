#include <ul/glassnx/StoreArtwork.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    std::string png("\x89PNG\r\n\x1a\n",8);
    png+=std::string("\0\0\0\x0dIHDR",8);
    png+=std::string("\0\0\x05\0\0\0\x02\xd0",8);
    png.resize(33);
    unsigned w=0,h=0;
    assert(StorePngDimensions(png,w,h)&&w==1280&&h==720);
    png[16]=1;assert(!StorePngDimensions(png,w,h));
    assert(!StorePngDimensions("not an image",w,h));
    auto lines=StoreDescriptionLines("one two three four",7,3);
    assert(lines.size()==3&&lines[0]=="one two"&&lines[1]=="three"&&lines[2]=="four");
    auto unicode=StoreDescriptionLines("\xc3\xa9\xc3\xa9\xc3\xa9",2,2);
    assert(unicode.size()==2&&unicode[0].size()==4&&unicode[1].size()==2);
    assert(StoreDescriptionLines("one two three",3,1)[0]=="one...");
}
