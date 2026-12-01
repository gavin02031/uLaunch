#include <ul/glassnx/StoreArtwork.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    std::string png("\x89PNG\r\n\x1a\n",8);
    png+=std::string("\0\0\0\x0dIHDR",8);
    png+=std::string("\0\0\x05\0\0\0\x02\xd0",8);
    png.resize(33);
    png[24]=8;png[25]=6;
    const auto fix_crc=[&](){
        std::uint32_t crc=0xffffffffu;
        for(std::size_t i=12;i<29;++i){
            crc^=std::uint8_t(png[i]);
            for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1)?0xedb88320u:0u);
        }
        crc^=0xffffffffu;
        for(unsigned i=0;i<4;++i)png[29+i]=char(crc>>(24-8*i));
    };
    fix_crc();
    unsigned w=0,h=0;
    assert(StorePngDimensions(png,w,h)&&w==1280&&h==720);
    png[29]^=1;assert(!StorePngDimensions(png,w,h));fix_crc();
    png[24]=4;fix_crc();assert(!StorePngDimensions(png,w,h));
    png[24]=8;png[28]=2;fix_crc();assert(!StorePngDimensions(png,w,h));
    png[28]=0;png[16]=1;fix_crc();assert(!StorePngDimensions(png,w,h));
    assert(!StorePngDimensions("not an image",w,h));
    auto lines=StoreDescriptionLines("one two three four",7,3);
    assert(lines.size()==3&&lines[0]=="one two"&&lines[1]=="three"&&lines[2]=="four");
    auto unicode=StoreDescriptionLines("\xc3\xa9\xc3\xa9\xc3\xa9",2,2);
    assert(unicode.size()==2&&unicode[0].size()==4&&unicode[1].size()==2);
    assert(StoreDescriptionLines("one two three",3,1)[0]=="one...");
}
