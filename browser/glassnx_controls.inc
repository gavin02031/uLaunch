/* Switch framebuffer controls. Compiled into the independent GPLv2 browser. */
/* Pending file links belong to the window that requested them. */

static void glassnx_stage_link(struct gui_window *gw)
{
    if (!gw->glassnx_pending_url[0]) {
        fbtk_set_text(gw->status, "Open an HTTPS file link first");
        return;
    }
    SwkbdConfig keyboard;
    char reviewed[sizeof(gw->glassnx_pending_url)] = {0};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) return;
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetGuideText(&keyboard, "Save this link on SD for HOME Downloads?");
    swkbdConfigSetOkButtonText(&keyboard, "Save link");
    swkbdConfigSetInitialText(&keyboard, gw->glassnx_pending_url);
    Result rc = swkbdShow(&keyboard, reviewed, sizeof(reviewed));
    swkbdClose(&keyboard);
    if (R_FAILED(rc) || strcmp(reviewed, gw->glassnx_pending_url) != 0) return;

    mkdir("sdmc:/glassnx", 0777);
    mkdir("sdmc:/glassnx/store", 0777);
    const char *path = "sdmc:/glassnx/store/browser-request";
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) {
        fbtk_set_text(gw->status, "Cannot save link. Review pending request in HOME.");
        return;
    }
    size_t length = strlen(reviewed);
    bool saved = write(fd, reviewed, length) == (ssize_t)length;
    if (close(fd) != 0) saved = false;
    if (!saved) remove(path);
    if (saved) gw->glassnx_pending_url[0] = 0;
    fbtk_set_text(gw->status, saved ? "Link saved. Open Store > Browser > Download link in HOME." : "SD write failed");
}

static void glassnx_address(struct gui_window *gw)
{
    SwkbdConfig keyboard;
    char address[500] = {0};
    if (R_FAILED(swkbdCreate(&keyboard, 0))) return;
    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetGuideText(&keyboard, "Enter HTTPS website");
    nsurl *current;
    if (browser_window_get_url(gw->bw, true, &current) == NSERROR_OK) {
        swkbdConfigSetInitialText(&keyboard, nsurl_access(current));
        nsurl_unref(current);
    }
    Result rc = swkbdShow(&keyboard, address, sizeof(address));
    swkbdClose(&keyboard);
    if (R_FAILED(rc) || !address[0]) return;
    char url[sizeof(address) + 8];
    snprintf(url, sizeof(url), "%s%s", strstr(address, "://") ? "" : "https://", address);
    if (strncmp(url, "https://", 8) != 0) {
        fbtk_set_text(gw->status, "Enter an HTTPS address");
        return;
    }
    fb_url_enter(gw->bw, url);
}
