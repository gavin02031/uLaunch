#!/usr/bin/env python3
"""Patch only the audited, pinned NetSurf Switch source tree."""
from pathlib import Path
import shutil
import sys

root = Path(sys.argv[1])
here = Path(__file__).resolve().parent

def replace(path, old, new):
    p = root / path
    s = p.read_text()
    if s.count(old) != 1:
        raise SystemExit(f"Unexpected upstream source: {path} ({s.count(old)} matches)")
    p.write_text(s.replace(old, new, 1))

for dest in ("netsurf/content", "netsurf/desktop"):
    shutil.copyfile(here / "glassnx_policy.h", root / dest / "glassnx_policy.h")

replace("netsurf/content/fetch.c",
        '#include "content/fetch.h"',
        '#include "content/fetch.h"\n#include "content/glassnx_policy.h"')
replace("netsurf/content/fetch.c",
        "\tfetch = calloc(1, sizeof (*fetch));",
        """#ifdef __SWITCH__
    lwc_string *policy_host = nsurl_get_component(url, NSURL_HOST);
    if (policy_host != NULL) {
        bool blocked = glassnx_block_host(lwc_string_data(policy_host));
        lwc_string_unref(policy_host);
        if (blocked) return NSERROR_BAD_URL;
    }
#endif
\tfetch = calloc(1, sizeof (*fetch));""")

replace("netsurf/content/llcache.c",
        '#include "content/fetch.h"',
        '#include "content/fetch.h"\n#include "content/glassnx_policy.h"')
replace("netsurf/content/llcache.c",
        "\t/* Bail out if we've no way of handling this URL */",
        """#ifdef __SWITCH__
    lwc_string *src_host = nsurl_get_component(src_url, NSURL_HOST);
    lwc_string *dst_host = nsurl_get_component(dst_url, NSURL_HOST);
    bool allowed = true;
    if (src_host != NULL) {
        allowed = glassnx_redirect_allowed(lwc_string_data(src_host),
                dst_host ? lwc_string_data(dst_host) : NULL,
                strncasecmp(nsurl_access(src_url), "https:", 6) == 0,
                strncasecmp(nsurl_access(dst_url), "https:", 6) == 0);
    }
    if (src_host) lwc_string_unref(src_host);
    if (dst_host) lwc_string_unref(dst_host);
    if (!allowed) return NSERROR_UNSAFE_REDIRECT;
#endif
\t/* Bail out if we've no way of handling this URL */""")

# Upstream window.open redirects the current page rather than opening a window.
replace("netsurf/content/handlers/javascript/quickjs/runtime.js",
        "global.open = function (url) { if (url) location.href = url; return null; };",
        "global.open = function () { return null; }; // GlassNX: block scripted popups.")

# Preserve upstream credits and GPLv2 notices; rebrand only application metadata.
replace("tools-switch/package.sh",
        '--create "NetSurf" "NetSurf Switch port" "3.12"',
        '--create "GlassNX Browser" "NetSurf Switch contributors" "0.45"')
