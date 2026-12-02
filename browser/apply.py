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
        '#include "content/fetch.h"\n#include "content/glassnx_policy.h"\n#include <stdio.h>')
replace("netsurf/content/llcache.c",
        "\t/* Bail out if we've no way of handling this URL */",
        """#ifdef __SWITCH__
    lwc_string *src_host = nsurl_get_component(src_url, NSURL_HOST);
    lwc_string *dst_host = nsurl_get_component(dst_url, NSURL_HOST);
    bool allowed = true;
    if (src_host != NULL) {
        static int strict_mode = -1;
        if (strict_mode < 0) {
            char value[16] = {0};
            FILE *fp = fopen("sdmc:/glassnx/store/browser-policy", "rb");
            if (fp != NULL) {
                size_t n = fread(value, 1, sizeof(value)-1, fp);
                if (ferror(fp) || !feof(fp) || n == 0) value[0] = 0;
                fclose(fp);
            }
            strict_mode = glassnx_strict_policy(value);
        }
        static char sites[GLASSNX_SITE_SLOTS][GLASSNX_SITE_BYTES];
        static bool loaded;
        if (!loaded) {
            for (int i = 0; i < GLASSNX_SITE_SLOTS; ++i) {
                char path[80];
                snprintf(path, sizeof(path), "sdmc:/glassnx/store/browser-site-%d", i);
                FILE *file = fopen(path, "rb");
                if (!file) continue;
                size_t count = fread(sites[i], 1, sizeof(sites[i]), file);
                if (count == sizeof(sites[i]) || ferror(file) ||
                    memchr(sites[i], 0, count)) sites[i][0] = 0;
                fclose(file);
                char bookmark[500] = {0};
                snprintf(path, sizeof(path), "sdmc:/glassnx/store/browser-%d.txt", i);
                file = fopen(path, "rb");
                if (!file) {
                    sites[i][0] = 0;
                    continue;
                }
                count = fread(bookmark, 1, sizeof(bookmark), file);
                if (count == sizeof(bookmark) || ferror(file) ||
                    memchr(bookmark, 0, count) ||
                    !glassnx_site_bookmarked(sites[i], bookmark)) sites[i][0] = 0;
                fclose(file);
            }
            loaded = true;
        }
        int mode = strict_mode;
        for (int i = 0; i < GLASSNX_SITE_SLOTS; ++i) {
            int site = glassnx_site_mode(sites[i], lwc_string_data(src_host));
            if (site >= 0) {
                mode = site;
                break;
            }
        }
        allowed = glassnx_redirect_allowed_mode(lwc_string_data(src_host),
                dst_host ? lwc_string_data(dst_host) : NULL,
                strncasecmp(nsurl_access(src_url), "https:", 6) == 0,
                strncasecmp(nsurl_access(dst_url), "https:", 6) == 0, mode != 0);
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
        '--create "GlassNX Browser" "NetSurf Switch contributors" "0.46"')

gui = "netsurf/frontends/framebuffer/gui.c"
controls = (here / "glassnx_controls.inc").read_text()
replace(gui, "static uint64_t fb_kbd_armed_time;", """#include <fcntl.h>
#include <unistd.h>
static int fb_url_enter(void *pw, char *text);
""" + controls + "\nstatic uint64_t fb_kbd_armed_time;")
replace(gui, "/* not media; returning NULL aborts the fetch */", """#ifdef __SWITCH__
        if (url_s && strncmp(url_s, "https://", 8) == 0 &&
            strlen(url_s) < sizeof(glassnx_pending_url)) {
            strcpy(glassnx_pending_url, url_s);
            if (parent && parent->status)
                fbtk_set_text(parent->status, "Press Minus to review this download link");
        } else {
            glassnx_pending_url[0] = 0;
        }
#endif""")
replace(gui, "case NSFB_KEY_DELETE:", """#ifdef __SWITCH__
        case NSFB_KEY_F2: glassnx_address(gw); break;
        case NSFB_KEY_F5: browser_window_reload(gw->bw, false); break;
        case NSFB_KEY_F6: glassnx_stage_link(gw); break;
#endif
        case NSFB_KEY_DELETE:""")
replace("libnsfb/src/surface/sdl2.c", "case SDL_CONTROLLER_BUTTON_START:",
        "case SDL_CONTROLLER_BUTTON_BACK: code = NSFB_KEY_F6; break;\n        case SDL_CONTROLLER_BUTTON_START:")
