/* GlassNX browser policy; GPL-2.0-only, for the separate NetSurf process. */
#ifndef GLASSNX_BROWSER_POLICY_H
#define GLASSNX_BROWSER_POLICY_H
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
/* DNS absolute names may carry a terminal root dot. */
static inline size_t glassnx_host_length(const char *host)
{
    size_t n = strlen(host);
    return n && host[n-1] == '.' ? n-1 : n;
}
static inline bool glassnx_domain_match(const char *host, const char *domain)
{
    if (!host || !domain) return false;
    size_t h = glassnx_host_length(host), d = glassnx_host_length(domain);
    if (!d || h < d) return false;
    return strncasecmp(host + h - d, domain, d) == 0 &&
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
/* Two ASCII digits: 1 blocks, 0 allows. Invalid input retains both filters. */
static inline unsigned glassnx_filter_flags(const char *value,size_t size)
{
    if (size != 2 || (value[0] != '0' && value[0] != '1') ||
        (value[1] != '0' && value[1] != '1')) return 3;
    return (value[0] == '1' ? 1u : 0u) | (value[1] == '1' ? 2u : 0u);
}
static inline unsigned glassnx_filters(void)
{
    static int flags = -1;
    if (flags < 0) {
        flags = 3;
        FILE *file = fopen("sdmc:/glassnx/store/browser-filters","rb");
        if (file) {
            char value[3];
            size_t count = fread(value, 1, sizeof(value), file);
            if (!ferror(file)) flags = (int)glassnx_filter_flags(value, count);
            fclose(file);
        }
    }
    return (unsigned)flags;
}
static inline bool glassnx_redirect_with_filters(const char *from, const char *to,
                                            bool from_https, bool to_https, bool strict, bool block_ads)
{
    if (!from || !to) return false;
    size_t f = glassnx_host_length(from), t = glassnx_host_length(to);
    return f != 0 && t != 0 && (!from_https || to_https) &&
           ((!strict && to_https) || (f == t && strncasecmp(from,to,f) == 0)) &&
           (!block_ads || !glassnx_block_host(to));
}
static inline bool glassnx_redirect_allowed_mode(const char *from,const char *to,
                                            bool from_https,bool to_https,bool strict)
{
    return glassnx_redirect_with_filters(from,to,from_https,to_https,strict,true);
}
static inline bool glassnx_redirect_allowed(const char *from,const char *to,
                                            bool from_https,bool to_https)
{
    return glassnx_redirect_allowed_mode(from,to,from_https,to_https,true);
}
/* Four fixed records, each tied to the exact host selected in HOME. */
#define GLASSNX_SITE_SLOTS 4
#define GLASSNX_SITE_BYTES 512
static inline bool glassnx_site_bookmarked(const char *record, const char *url)
{
    if (strncmp(url, "https://", 8) != 0) return false;
    const char *host = url + 8;
    size_t length = strcspn(host, "/?");
    const char *space = strchr(record, ' ');
    return length && space && (size_t)(space-record) == length &&
        strncasecmp(record, host, length) == 0;
}
static inline int glassnx_site_mode(const char *record, const char *host)
{
    if (!record || !host) return -1;
    const char *space = strchr(record, ' ');
    size_t length = glassnx_host_length(host);
    if (!space || !length || (size_t)(space - record) != length ||
        strncasecmp(record, host, length) != 0) return -1;
    if (strcmp(space + 1, "strict") == 0) return 1;
    if (strcmp(space + 1, "balanced") == 0) return 0;
    return -1;
}
static inline bool glassnx_strict_policy(const char *value)
{
    return !value || strcmp(value,"balanced") != 0;
}
#endif
