#include <ul/glassnx/Trailer.hpp>
#include <cassert>
using namespace ul::glassnx;
int main(){
    unsigned char h[12]={'G','N','X','T','R','1','\r','\n',44,1,0,0};
    assert(TrailerHeader(h,12)==300);
    h[8]=45;assert(!TrailerHeader(h,12));h[8]=0;h[9]=0;assert(!TrailerHeader(h,12));
    h[8]=1;assert(TrailerHeader(h,12)==1&&!TrailerHeader(h,11));
    assert(!TrailerReady(9999,true,true,false)&&TrailerReady(10000,true,true,false));
    assert(!TrailerReady(10000,false,true,false)&&!TrailerReady(10000,true,false,false)&&!TrailerReady(10000,true,true,true));
    unsigned char j[]={0xff,0xd8,0xff,0xc0,0,17,8,1,14,1,224,3,1,0x11,0,2,0x11,0,3,0x11,0,0xff,0xd9};
    assert(TrailerJpeg(j,sizeof(j)));
    j[10]=225;assert(!TrailerJpeg(j,sizeof(j)));j[10]=224;
    j[3]=0xc2;assert(!TrailerJpeg(j,sizeof(j)));j[3]=0xc0;
    assert(!TrailerJpeg(j,sizeof(j)-1));
}
