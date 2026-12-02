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
        bool blocked = (glassnx_filters() & 1u) && glassnx_block_host(lwc_string_data(policy_host));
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
        allowed = glassnx_redirect_with_filters(lwc_string_data(src_host),
                dst_host ? lwc_string_data(dst_host) : NULL,
                strncasecmp(nsurl_access(src_url), "https:", 6) == 0,
                strncasecmp(nsurl_access(dst_url), "https:", 6) == 0, mode != 0, (glassnx_filters() & 1u) != 0);
    }
    if (src_host) lwc_string_unref(src_host);
    if (dst_host) lwc_string_unref(dst_host);
    if (!allowed) return NSERROR_UNSAFE_REDIRECT;
#endif
\t/* Bail out if we've no way of handling this URL */""")

# Upstream window.open redirects the current page rather than opening a window.
replace("netsurf/content/handlers/javascript/quickjs/runtime.js",
        "global.open = function (url) { if (url) location.href = url; return null; };",
        """global.open = global.__glassnxBlockPopups !== false
    ? function () { return null; }
    : function (url) { if (url) location.href = url; return null; };""")

# Preserve upstream credits and GPLv2 notices; rebrand only application metadata.
replace("tools-switch/package.sh",
        '--create "NetSurf" "NetSurf Switch port" "3.12"',
        '--create "GlassNX Browser" "NetSurf Switch contributors" "0.46"')

shutil.copyfile(here / "glassnx_address.h", root / "netsurf/frontends/framebuffer/glassnx_address.h")
gui = "netsurf/frontends/framebuffer/gui.c"
controls = (here / "glassnx_controls.inc").read_text()
replace(gui, "static uint64_t fb_kbd_armed_time;", """#include <fcntl.h>
#include <unistd.h>
static int fb_url_enter(void *pw, char *text);
""" + controls + "\nstatic uint64_t fb_kbd_armed_time;")
replace(gui, "/* not media; returning NULL aborts the fetch */", """#ifdef __SWITCH__
        if (parent) {
            parent->glassnx_pending_url[0] = 0;
            if (url_s && strncmp(url_s, "https://", 8) == 0 &&
                strlen(url_s) < sizeof(parent->glassnx_pending_url)) {
                strcpy(parent->glassnx_pending_url, url_s);
                if (parent->status)
                    fbtk_set_text(parent->status, "Press Minus to review this download link");
            }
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

# Two resident NetSurf windows keep independent documents, JS heaps and history.
replace(gui, "/* Pending file links belong to the window that requested them. */",
        "static void glassnx_tabs(struct gui_window *gw);")
replace(gui, "case NSFB_KEY_F6: glassnx_stage_link(gw); break;",
        "case NSFB_KEY_F6: glassnx_stage_link(gw); break;\n        case NSFB_KEY_F7: glassnx_tabs(gw); break;")
replace("libnsfb/src/surface/sdl2.c", "case SDL_CONTROLLER_BUTTON_BACK:",
        "case SDL_CONTROLLER_BUTTON_RIGHTSTICK: code = NSFB_KEY_F7; break;\n        case SDL_CONTROLLER_BUTTON_BACK:")
replace(gui, "gw = calloc(1, sizeof(struct gui_window));", """#ifdef __SWITCH__
    if (window_list && window_list->next) return NULL;
#endif
    gw = calloc(1, sizeof(struct gui_window));""")
replace(gui, "/* map and request redraw of gui window */", """#ifdef __SWITCH__
    if (window_list) fbtk_set_mapping(window_list->window, false);
#endif
    /* map and request redraw of gui window */""")
replace(gui, "static struct gui_window *\ngui_window_create", """#ifdef __SWITCH__
static void glassnx_tabs(struct gui_window *gw)
{
    if (!window_list || gw != window_list) return;
    struct gui_window *next = gw->next;
    if (!next) {
        nsurl *url;
        if (nsurl_create("about:blank", &url) != NSERROR_OK) return;
        nserror rc = browser_window_create(BW_CREATE_HISTORY | BW_CREATE_TAB,
                url, NULL, gw->bw, NULL);
        nsurl_unref(url);
        if (rc != NSERROR_OK) {
            fbtk_set_text(gw->status, "Could not open second tab");
        } else {
            fbtk_set_text(window_list->status, "Second tab. X: address   R stick: switch tab");
        }
        return;
    }
    fbtk_set_mapping(gw->window, false);
    gui_window_remove_from_window_list(next);
    gui_window_add_to_window_list(next);
    fbtk_set_mapping(next->window, true);
    fbtk_set_focus(next->browser);
}
#endif

static struct gui_window *
gui_window_create""")
replace(gui, "framebuffer_run();\n\n\t\tbrowser_window_destroy(bw);",
        """framebuffer_run();
        while (window_list) browser_window_destroy(window_list->bw);""")
# Media navigation is scheduled by the download handler. Preserve its owner
# if the user switches tabs before the callback is dispatched.
replace(gui, "static void fb_media_page_cb(void *pw)", """struct glassnx_media_page {
    struct gui_window *owner;
    char *page;
};
static void fb_media_page_cb(void *pw)""")
replace(gui, "char *page = pw;", "struct glassnx_media_page *request = pw;\n    char *page = request->page;")
replace(gui, "if (page != NULL && window_list != NULL &&", """struct gui_window *owner = window_list;
    while (owner && owner != request->owner) owner = owner->next;
    if (page != NULL && owner != NULL &&""")
replace(gui, "browser_window_navigate(window_list->bw, url, NULL,", "browser_window_navigate(owner->bw, url, NULL,")
replace(gui, "\tfree(page);\n}\n#endif", "\tfree(page);\n    free(request);\n}\n#endif")
replace(gui, """framebuffer_schedule(0, fb_media_page_cb,
			fb_media_page_url(url_s, is_audio));""", """struct glassnx_media_page *request = malloc(sizeof(*request));
    if (request) {
        request->owner = parent ? parent : window_list;
        request->page = fb_media_page_url(url_s, is_audio);
        if (framebuffer_schedule(0, fb_media_page_cb, request) != NSERROR_OK) {
            free(request->page);
            free(request);
        }
    }""")
replace(gui, '#define NSFB_TOOLBAR_DEFAULT_LAYOUT "blfsrukmjtc"', """#ifdef __SWITCH__
#define NSFB_TOOLBAR_DEFAULT_LAYOUT "blfsrunkmjtc"
#else
#define NSFB_TOOLBAR_DEFAULT_LAYOUT "blfsrukmjtc"
#endif""")
replace("netsurf/frontends/framebuffer/gui.h", "struct fbtk_widget_s *bookmark;",
        "struct fbtk_widget_s *bookmark, *bookmarks, *tabs;\n    char glassnx_pending_url[500];")
replace(gui, "static uint64_t fb_kbd_armed_time;", """static int glassnx_tab_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    if (cbi->event->type == NSFB_EVENT_KEY_UP) glassnx_tabs(cbi->context);
    return 0;
}
static uint64_t fb_kbd_armed_time;""")
replace(gui, """case 'k': /* bookmark this page */
			widget = fbtk_create_text_button""", """#ifdef __SWITCH__
        case 'n':
            widget = fbtk_create_text_button(toolbar,
                    xdir == 1 ? xpos : xpos - FB_BKM_BUTTON_WIDTH,
                    padding, FB_BKM_BUTTON_WIDTH, -padding, frame_col,
                    FB_COLOUR_BLACK, glassnx_tab_click, gw);
            gw->tabs = widget;
            fbtk_set_text(widget, window_list ? "Tab 2" : "Tab 1");
            break;
#endif
		case 'k': /* bookmark this page */
			widget = fbtk_create_text_button""")
replace(gui, 'fbtk_set_text(widget, "Bkmks");', 'gw->bookmarks = widget;\n            fbtk_set_text(widget, "Bkmks");')
replace(gui, """case 'k': /* bookmark this page */
		case 'm': /* show bookmarks */
			/* not tracked for resize; skip their width */
			widget = NULL;
			x = y = h = 0;
			w = FB_BKM_BUTTON_WIDTH;
			xpos += xdir * (w + padding);
			itmtype += xdir;
			continue;""", """case 'n':
        case 'k':
        case 'm':
            widget = *itmtype == 'n' ? gw->tabs :
                     *itmtype == 'k' ? gw->bookmark : gw->bookmarks;
            x = xdir == 1 ? xpos : xpos - FB_BKM_BUTTON_WIDTH;
            y = padding;
            w = FB_BKM_BUTTON_WIDTH;
            h = -padding;
            break;""")

dom = "netsurf/content/handlers/javascript/quickjs/qjs_dom.c"
replace(dom, '#include "utils/config.h"', '#include "utils/config.h"\n#include "content/glassnx_policy.h"')
replace(dom, 'JS_SetPropertyStr(ctx, global, "self",', '''JS_SetPropertyStr(ctx, global, "__glassnxBlockPopups", JS_NewBool(ctx, (glassnx_filters() & 2u) != 0));
    JS_SetPropertyStr(ctx, global, "self",''')

runtime = "netsurf/content/handlers/javascript/quickjs/runtime.js"
replace(runtime, """TextEncoder.prototype.encodeInto = function (s, dest) {
	var b = utf8Encode(toStr(s)), n = Math.min(b.length, dest.length);
	dest.set(b.subarray(0, n));
	return { read: s.length, written: n };
};""", (here / "encode_into.js").read_text().strip())
replace(runtime, "this._list = init._list.slice();",
        "this._list = init._list.map(function (p) { return p.slice(); });")
replace(runtime, """delete: function (k) { k = toStr(k); this._list = this._list.filter(function (p) { return p[0] !== k; }); this._update(); },""",
        """delete: function (k, v) {
        k = toStr(k);
        if (v !== undefined) v = toStr(v);
        this._list = this._list.filter(function (p) {
            return p[0] !== k || (v !== undefined && p[1] !== v);
        });
        this._update();
    },""")
params_getall = "getAll: function (k) { k = toStr(k); return this._list.filter(function (p) { return p[0] === k; }).map(function (p) { return p[1]; }); },\n\t"
replace(runtime, params_getall + "has: function (k) { return this.get(k) !== null; },",
        params_getall + """has: function (k, v) {
        k = toStr(k);
        return v === undefined ? this.get(k) !== null : this.getAll(k).indexOf(toStr(v)) >= 0;
    },""")

# Closing the active tab is deferred to avoid freeing an event's widget in its callback.
replace(gui, "/* close browser window icon click routine */", """#ifdef __SWITCH__
static void glassnx_close_tab(void *pw)
{
    struct gui_window *owner = window_list;
    while (owner && owner != pw) owner = owner->next;
    if (!owner || fb_complete) return;
    if (!owner->next && !owner->prev) {
        fb_complete = true;
        return;
    }
    browser_window_destroy(owner->bw);
}
#endif
/* close browser window icon click routine */""")
replace(gui, """static int
fb_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
\tif (cbi->event->type != NSFB_EVENT_KEY_UP)
\t\treturn 0;

\tfb_complete = true;""", """static int
fb_close_click(fbtk_widget_t *widget, fbtk_callback_info *cbi)
{
    if (cbi->event->type != NSFB_EVENT_KEY_UP)
        return 0;
#ifdef __SWITCH__
    if (window_list && window_list->next) {
        framebuffer_schedule(0, glassnx_close_tab, window_list);
        return 0;
    }
#endif
    fb_complete = true;""")
replace(gui, """gui_window_destroy(struct gui_window *gw)
{
\tgui_window_remove_from_window_list(gw);

\tfbtk_destroy_widget(gw->window);

\tfree(gw);""", """gui_window_destroy(struct gui_window *gw)
{
#ifdef __SWITCH__
    bool was_active = gw == window_list;
    framebuffer_schedule(-1, glassnx_close_tab, gw);
#endif
    gui_window_remove_from_window_list(gw);
    fbtk_destroy_widget(gw->window);
    free(gw);
#ifdef __SWITCH__
    if (was_active && window_list && !fb_complete) {
        fbtk_set_mapping(window_list->window, true);
        fbtk_set_focus(window_list->browser);
        if (window_list->tabs) fbtk_set_text(window_list->tabs, "Tab 1");
    }
#endif""")
