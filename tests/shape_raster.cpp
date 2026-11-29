#include <ul/glassnx/ShapeRaster.hpp>
#include <cassert>
#include <iostream>
int main(){
    using ul::glassnx::RasterShape;
    auto circle=RasterShape(36,36,36,36,18,247,249,255,255,false);
    auto ring=RasterShape(36,36,36,36,18,247,249,255,255,true);
    assert(circle.size()==36*36*4 && ring.size()==circle.size());
    const auto alpha=[](const auto &v,int x,int y){return v[(y*36+x)*4+3];};
    assert(alpha(circle,0,0)==0 && alpha(circle,18,18)==255);
    assert(alpha(ring,18,18)==0 && alpha(ring,18,1)>0);
    for(int y=0;y<36;y++)for(int x=0;x<36;x++)assert(alpha(circle,x,y)==alpha(circle,35-x,y));
    auto big=RasterShape(90,24,360,96,30,150,170,220,100,false);
    assert(big.size()==90*24*4 && big[(12*90+45)*4+3]==100);
    assert(RasterShape(0,1,1,1,0,0,0,0,0,false).empty());
    std::cout<<"GlassNX shape raster passed\n";
}
