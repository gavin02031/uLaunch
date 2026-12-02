#include <ul/glassnx/NroAssets.hpp>
#include <cassert>
int main(){
    using ul::glassnx::NroAssetFits;
    assert(NroAssetFits(2048,1024,56,56,968,1024));
    assert(!NroAssetFits(2048,1024,56,56,969,1024));
    assert(!NroAssetFits(2048,1024,56,55,1,1024));
    assert(!NroAssetFits(2048,1024,56,56,0,1024));
    assert(!NroAssetFits(2048,1024,56,56,968,967));
    assert(!NroAssetFits(2048,1024,56,UINT64_MAX,1,1024));
    assert(!NroAssetFits(2048,UINT64_MAX,56,56,1,1024));
}
