#include "glassnx_policy.h"
#include <assert.h>
int main(void){
    assert(glassnx_block_host("ads.doubleclick.net"));
    assert(glassnx_block_host("DOUBLECLICK.NET"));
    assert(!glassnx_block_host("notdoubleclick.net"));
    assert(!glassnx_block_host("doubleclick.net.example.org"));
    assert(!glassnx_block_host(NULL));
    assert(glassnx_block_host("ads.doubleclick.net."));
    assert(glassnx_block_host("DOUBLECLICK.NET."));
    assert(!glassnx_block_host("notdoubleclick.net."));
    assert(!glassnx_block_host("doubleclick.net.example.org."));
    assert(glassnx_redirect_allowed("example.org.","EXAMPLE.ORG",true,true));
    assert(glassnx_redirect_allowed("example.org","example.org.",true,true));
    assert(!glassnx_redirect_allowed("example.org.","other.org.",true,true));
    assert(!glassnx_redirect_allowed("example.org.","example.org",true,false));
    assert(!glassnx_redirect_allowed("doubleclick.net.","doubleclick.net",true,true));
    assert(!glassnx_redirect_allowed(".",".",true,true));
    assert(glassnx_redirect_allowed("example.org","EXAMPLE.ORG",true,true));
    assert(!glassnx_redirect_allowed("example.org","other.org",true,true));
    assert(!glassnx_redirect_allowed("example.org","example.org",true,false));
    assert(!glassnx_redirect_allowed(NULL,"example.org",false,true));
    assert(!glassnx_redirect_allowed("doubleclick.net","doubleclick.net",true,true));
}
