# GlassNX Browser (experimental)
Independent Nintendo Switch NRO, based on the pinned etonedemid/netsurf-switch
tree (NetSurf GPLv2). Built separately from HOME, preserving upstream license
and corresponding patched source. Do not link into the HOME executable.

The default configuration uses a small hostname-based ad filter (label-boundary
matching), disables scripted window.open, and rejects cross-host network
redirects and HTTPS downgrades. Same-host redirects remain supported.
These are deliberately conservative defaults: some legitimate sign-ins,
CDN redirects and content may fail. They are not a complete ad blocker or
a defense against all script-driven navigation. No DNS or firmware change
is needed. No site-specific integration, credentials, or catalogs included.

Build from the separate Build GlassNX Browser workflow. The artifact is
experimental until compiled and tested on actual Switch hardware. Once
validated, copy the NRO to /switch/GlassNX-Browser/GlassNX-Browser.nro and
launch it through the normal homebrew launcher. Native HOME integration,
configurable blocking, full redirect handling, and modern web compatibility
are not yet complete.

## GlassNX v0.45 prerelease
The Store Browser now opens the independent NRO when it is installed at the path above; it does not fall back to Nintendo's web applet. The release workflow attaches the browser NRO, checksum, GPL license, and corresponding patched source separately from the HOME update ZIP. Existing Manager versions only install their fixed HOME allowlist and do not install the NRO. The browser is experimental and requires device testing.

## v0.46 development
Store > Browser > ZR selects Strict or Balanced. Strict permits same-host redirects; Balanced also permits redirects to other HTTPS hosts. Both reject HTTPS downgrades. Ad-domain and scripted window.open blocking are enabled by default. Under ZR > Content filters each can be toggled independently. The setting is read on the next browser launch; update the independent NRO as well as HOME.

### Site redirect preferences
Select a bookmark, press ZR, then choose its hostname to set Strict,
Balanced, or Use default. Rules apply to redirects originating on that
exact host, including requests made during navigation. Subdomains use
their own policy. If two slots contain rules for the same host the first
matching slot wins. Changing a slot to another host makes its old rule
inactive. The browser reads preferences on its next launch.

The experimental browser artifact includes GlassNX-Browser-SD.zip.
Verify SHA256SUMS beside the source archive and ZIP, then extract the
ZIP at the SD root with the Switch powered off. Back up an existing NRO
before replacing it. HOME and Manager can be updated independently.

### Sending a file to Downloads
Open a non-media HTTPS file link that NetSurf cannot render. With the page
focused, press Minus and review the full URL. Choose Save link to store it
on SD, including its query string. Close Browser with Plus. In HOME open
Store > Browser > Download link, enter the publisher's byte count and
SHA-256, and confirm. Start the transfer in Downloads. One link can wait
at a time. Discard it from the same screen. Transfers use the Store staging,
storage checks, FAT32 splitting, and verification. Sign-in cookies are not
shared across processes. Browser X opens the address keyboard, Y reloads
when the page has focus.

### Resident tabs
Tap Tab 1 or click the right stick with the page focused to open a second
blank tab. Use X to enter its address. The same tab control switches back.
Each tab retains its own live document, navigation history and scroll
position. Both share the browser process and close together with Plus.
The two-tab cap bounds window count. Heavy pages can still exhaust memory.

### Tab isolation
Pending file links now belong to the tab that requested them. Minus reviews the active tab's link only. The toolbar close button closes one tab when two are open; Plus still exits Browser. Returning to the remaining tab restores its document and focus. Hardware testing is required.

### Address and search
Press X to enter an HTTPS address, or replace the current address with
`? search words` to explicitly search DuckDuckGo Lite. Search text is encoded
as a URL; ordinary addresses are never automatically sent to a search engine.
Leading and trailing spaces are removed, and invalid or oversized inputs are
rejected. Existing redirect and content filters still apply; Strict mode may
block links that redirect across hosts. Search service and keyboard behavior
need device testing.
