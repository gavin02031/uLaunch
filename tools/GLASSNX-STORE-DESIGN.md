# GlassNX Store — v0.45 design

Public builds ship without personal sources. Keep per-console sources under /glassnx/store/ outside packaged assets and Git. Never bundle third-party game catalogs, private URLs, tokens or credentials. Preserve this directory across updates.

## Initial scope

- Public homebrew catalog for software authorized by its publishers.
- User-configurable HTTPS JSON catalog for files the user is authorized to download.
- Local file import from SD. No site-specific scraping or login bypass.
- Native Liquid Glass storefront with Sources, My Collection, Homebrew and Downloads.
- Read-only catalog first; explicit download confirmation, then checksum verification.
- Show actual available storage. Reject oversized or insufficient-space transfers; stage to an isolated downloads folder.
- No automatic title installation or writes into Nintendo content storage in the initial implementation.

## Proposed catalog v1

A JSON object with version: 1, name, and items. Each item has id, name, type, version, description, bytes, sha256, and HTTPS url. Optional artwork URL. Validate types, lengths, URL scheme, item count, duplicate IDs, and byte bounds. Credentials remain in local config, never logs or catalog exports. Verify TLS and checksums, refuse executable auto-launch and archive traversal. A matching checksum is not an independent publisher signature.

## QA gates

Empty catalog, malformed fields, duplicate IDs, untrusted TLS, expired link, low storage, interrupted download, checksum mismatch, cancel, restart, and update preserving local sources. Hardware testing is required before release.

v0.45 development preview: native Discover/Homebrew/My Collection/Sources/Downloads UI, one local or HTTPS JSON catalog, a persistent queue, HTTPS worker, SD space and SHA-256 checks, cancellation, real transfer graph and estimated remaining time. Open from Apps > Store, the + menu, or choose Store as the dock shortcut. Files are staged under /glassnx/store/downloads with .download extension; no automatic installation or background downloading. Public releases contain no personal sources. External-site compatibility and Switch hardware behavior remain unverified.

## Large authorized downloads

The transfer accepts up to 64 GiB per catalog item, subject to free space. Files larger than 2 GiB minus one byte are saved in a .download.parts directory containing ordered 1 GiB parts and a manifest (size, expected SHA-256, count). This conservative threshold avoids signed file-offset and FAT32 limitations. The complete byte stream is hashed before promotion of the staging directory. On recheck, all expected part lengths and the complete SHA-256 are verified. No automatic join or installation; parts can be exported for authorized use. Interrupted staging directories are preserved for inspection after unexpected shutdown; pausing preserves recognized staging files for resume. Test actual multi-GiB transfers, low storage, cancellation at part boundaries and power-loss recovery on hardware.

## Product details
Native item screen with bounded description lines and optional user-requested HTTPS PNG artwork (2 MiB, max 1280 x 720). One decoded texture per open detail screen; no background artwork prefetch or cache. No new third-party catalogs bundled. Hardware testing required.

## Resume preview
A per-item identity marker permits recovery of a contiguous single-file or multipart prefix after pause, network failure or unexpected shutdown. The worker rehashes saved bytes, checks remaining space, validates an exact 206 Content-Range before appending, and verifies the complete digest before promotion. Unsupported range responses preserve the partial; old unmarked staging and unknown files are never overwritten. No background transfers; physical interruption tests remain required.

The network speed graph samples only new network bytes, excluding rehashed local data.

## Private source slots
Sources supports four independently switchable catalogs. Slot 1 retains the original catalog.json and source.txt; slots 2–4 use slot-1 through slot-3 prefixes in /glassnx/store. Active selection persists in active-source. Enter an authorized HTTPS JSON catalog URL or copy a compatible local JSON file to its slot. No private URLs are bundled; no generic website scraping. Catalogs are viewed individually, while the download queue is shared.

## v0.45 hardware acceptance checklist
- On Switch Lite, open Store and navigate all six tabs with controller and touch. Confirm four private source slots remain independent after restart.
- Use a small authorized test file with known SHA-256; verify queue persistence, successful transfer and a subsequent existing-file verification.
- Pause an authorized multipart transfer, restart HOME, resume on a server supporting byte ranges; compare the complete digest and ordered part lengths. Repeat against a range-ignoring server; saved data must not be overwritten.
- With Artwork Studio key configured, select a queue row and press ZR. Reopen Store with Wi-Fi off: cached art should restore without preventing queue controls. Missing or mismatched art must retain a placeholder.
- Open a harmless HTTPS documentation site through Browser and return using HOME. Verify bookmark persistence. The system browser does not intercept downloads.
- Confirm no catalog URLs or artwork keys are included in the release ZIP. No auto-install or game entitlement changes.
