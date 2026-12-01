/* GlassNX browser policy; GPL-2.0-only, for the separate NetSurf process. */
#ifndef GLASSNX_BROWSER_POLICY_H
#define GLASSNX_BROWSER_POLICY_H
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
static inline bool glassnx_domain_match(const char *host, const char *domain)
{
    if (!host || !domain) return false;
    size_t h = strlen(host), d = strlen(domain);
    if (!d || h < d) return false;
    return strcasecmp(host + h - d, domain) == 0 &&
        (h == d || host[h-d-1] == '.');
}
static inline bool glassnx_block_host(const char *host)
{
    static const char *const domains[] = {
        "doubleclick.net", "googlesyndication.com", "googleadservices.com",
        "adnxs.com", "adsrvr.org", "taboola.com", "outbrain.com"
    };
    for (size_t i = 0; i < sizeof(domains)/sizeof(domains[0]); ++i)
        if (glassnx_domain_match(host, domains[i])) return true;
    return false;
}
static inline bool glassnx_redirect_allowed(const char *from, const char *to,
                                            bool from_https, bool to_https)
{
    if (!from || !to) return false;
    return (!from_https || to_https) && strcasecmp(from,to) == 0 &&
           !glassnx_block_host(to);
}
#endif
