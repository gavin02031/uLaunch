#include "glassnx_policy.h"
#include <assert.h>
#include "glassnx_address.h"
int main(void){
    char out[500];
    assert(glassnx_address_url("  example.org/a?b=1  ",out,sizeof(out)) && !strcmp(out,"https://example.org/a?b=1"));
    assert(glassnx_address_url("HTTPS://Example.org",out,sizeof(out)) && !strcmp(out,"https://Example.org"));
    assert(glassnx_address_url("? Switch & games",out,sizeof(out)) && !strcmp(out,"https://lite.duckduckgo.com/lite/?q=Switch%20%26%20games"));
    assert(glassnx_address_url("? caf\xc3\xa9",out,sizeof(out)) && !strcmp(out,"https://lite.duckduckgo.com/lite/?q=caf%C3%A9"));
    assert(glassnx_address_url("example.org:8443",out,sizeof(out)) && !strcmp(out,"https://example.org:8443"));
    assert(glassnx_address_url("https://[::1]:8443",out,sizeof(out)));
    assert(!glassnx_address_url("javascript:alert(1)",out,sizeof(out)));
    assert(!glassnx_address_url("http://example.org",out,sizeof(out)));
    assert(!glassnx_address_url("https://user@example.org",out,sizeof(out)));
    assert(!glassnx_address_url("https://",out,sizeof(out)));
    assert(!glassnx_address_url("?   ",out,sizeof(out)));
    assert(!glassnx_address_url("example.org\n",out,sizeof(out)));
    assert(!glassnx_address_url("example.org",out,8));
    assert(!glassnx_address_url("? test",out,10));

    assert(glassnx_filter_flags("10",2)==1);
    assert(glassnx_filter_flags("01",2)==2);
    assert(glassnx_filter_flags("00",2)==0);
    assert(glassnx_filter_flags("0",1)==3 && glassnx_filter_flags("02",2)==3);
    assert(glassnx_redirect_with_filters("example.org","doubleclick.net",true,true,false,false));
    assert(!glassnx_redirect_with_filters("example.org","doubleclick.net",true,false,false,false));
    assert(glassnx_site_bookmarked("example.org strict","https://EXAMPLE.org?x"));
    assert(!glassnx_site_bookmarked("example.org strict","https://example.org.invalid"));
    assert(glassnx_site_mode("example.org balanced","Example.org.")==0);
    assert(glassnx_site_mode("example.org strict","example.org")==1);
    assert(glassnx_site_mode("example.org balanced","sub.example.org")==-1);
    assert(glassnx_site_mode("example.org balancedX","example.org")==-1);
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
    assert(glassnx_strict_policy(NULL)&&glassnx_strict_policy("bad")&&glassnx_strict_policy("strict"));
    assert(!glassnx_strict_policy("balanced"));
    assert(glassnx_redirect_allowed_mode("example.org","example.net",true,true,false));
    assert(!glassnx_redirect_allowed_mode("example.org","example.net",true,false,false));
    assert(!glassnx_redirect_allowed_mode("example.org","example.net",false,false,false));
    assert(!glassnx_redirect_allowed_mode("example.org","ads.doubleclick.net",true,true,false));
}
