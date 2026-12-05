# GlassNX roadmap

- v0.45 — Store and Browser foundation (released).
- v0.46 — Browser & Store 2.0: browser compatibility, configurable protections, tabs, authorized transfer handoff, background transfer feasibility and homebrew updates.
- v0.47 — Game Center 2.0.
- v0.48 — Liquid Glass 2.0.
- v0.49 — Performance and stability.
- v0.50 — Foundation beta.
- v0.55 — Connect.
- v0.60 — Game Hub 3.0.
- v0.65 — Overlay.
- v0.70 — Advanced Files and Storage (moved from v0.46).
- v0.75 — Media.
- v0.80 — Extensions.
- v0.85 — Reliability.
- v0.90 — Optimization.
- v0.95 — Release candidate.
- v1.0 — Stable release.

Later milestones are targets, not guarantees. Keep critical reliability fixes in every release.

## v0.46 development status
Browser launcher bookmarks, recent hosts, default and exact-host redirect
preferences, and separate checksummed browser SD packaging are implemented.
Reviewed HTTPS file handoff to the verified queue is implemented. Two resident tabs now share a single browser process. Background transfers remain open. Store update discovery now scans the active catalog on a cancellable worker. Core now returns through the existing HOME lifecycle
when optional system applets reject launch. Startup error 2128-0100 still
requires matched Core logs and an Atmosphère report from an affected console.

Store product pages now inspect local NRO metadata in the two conventional
paths derived from the catalog ID, /switch/id.nro and /switch/id/id.nro.
Comparable numeric versions show update availability. ZR in Homebrew scans the active catalog and filters known updates. Other installation layouts remain open. Downloads require confirmation.

## Game Center, rendering and reliability
Gaming profile > Gaming activity > Trophies reads the selected profile's
existing Odyssey goal journal. It shows the most recently observed goals,
completion, best distinct-moon count, and one level per three verified
goals. Odyssey slot 1 is the supported save integration. Activity milestones
remain separate. Other games and console-wide session tracking remain open.

Pixel-center artwork clipping and cached geometry directions advance v0.48.
Bounded boot-time NRO metadata reads and shorter Core cache lock holds
advance v0.49. Switch Lite frame times, memory peaks, and repeated suspend
and resume still need measurement. v0.50 and later milestones remain open.

## Background transfer feasibility
The Store worker lives in the HOME applet process. When HOME finalizes to
start Browser or a game, its worker and network handles go away. Moving
the worker into Core would add HTTP, TLS, buffers and SD writes to the
critical boot process, which has a 20 MiB allocator. A separate optional
process needs single-owner queue arbitration with HOME, sleep and SD
lifecycle handling, and measured network and memory budgets alongside a
running game. The foreground queue and verified resume markers remain the
shipped transfer model until those requirements are tested on hardware.

## Storage hardware regression follow-up
Registered-font fallback prevents missing label textures across GlassShell. Storage lists now show per-drive occupied software size (application + patches + add-ons), largest first, with explicit unknown-size states. Unidentified titles cannot be archived. The occupied-size record is decoded from the documented Switchbrew layout with bounds/overflow checks; real firmware 23.x data and rendering still require console validation. Archive continues to affect all installed locations and preserves save data.

Storage removal now confirms per-drive sizes before archiving and rechecks running applications, storage locations and occupied sizes before invoking NS. Unknown or zero-size selections cannot be removed. The result shows observed free-space change, not a promise that reported occupied bytes exactly equal reclaimed bytes. This intentionally uses DeleteApplicationEntity (archive) rather than the less-documented complete-record removal operation, to retain the HOME icon and avoid save-data operations.

## Interrupted updater recovery
Manager exposes a cancel-first Nintendo HOME escape while a pending journal exists. It removes only an active override that byte-matches a retained nonempty GlassNX core file; it does not clear recovery state or enable an incomplete installation. Recovery can also explicitly finalize a pending transaction if all installed files match the staged generation, rollback files remain present, and HOME activation matches the journal. No binaries are replaced by this verification path. The staged ZIP is retained. Hardware QA of FAT failures and reboot behavior remains required.

## Advanced Storage Center — first implementation
Per-drive occupied-size decoding now retains base application, patch and add-on byte counts. Storage Center shows known category subtotals and reconciles them against measured used capacity; the residual is explicitly unclassified (including unscanned titles, non-software data and overhead), not a claimed filesystem scan. Missing or inconsistent data is reported instead of fabricated. X opens per-title details for both drives, and the existing archive confirmation and post-removal capacity checks remain. Duplicate title records are skipped and flagged partial. Move software, file cleanup and batch removal remain separate future work. Hardware validation remains required.

## Prism frontend polish
SUMEE Lite is a visual and architectural reference, not a code/asset dependency (CC BY-NC-SA vs GPL). Original native tile geometry distinguishes round utility icons from rounded square game art, keeps focus motion within the hit area and adds a selected label backing. The dock uses circular optical symbols and Library/Apps retain separate art treatments. See docs/FRONTEND-DESIGN.md for device acceptance. Existing launch, storage and recovery logic is unchanged.

## Game Center 2.0 media preview
Individual game pages now have an optional local muted trailer preview after 10 seconds without input. The first implementation uses bounded 480x270 JPEG frames at 10fps and a single streaming texture, stops on input or leaving the page, and disables during Safe Mode, suspended games and reduced motion. A local FFmpeg converter is supplied; no automatic MP4/online trailer playback or audio yet. See docs/GAME-CENTER.md. Hardware performance remains unverified.

## GlassNX Shop integration
The nxglassshop fork of pipensx has been reviewed. Native Shop UI now includes installed software management and download status filters while using the existing authorized HTTPS queue. The GPLv3 pipensx runtime, default external catalog, installer and Borealis UI are not linked into HOME; see docs/NXGLASSSHOP-INTEGRATION.md for architectural and licensing constraints.

## Recovery-first stabilization
Prioritize reversible HOME deactivation when binaries are missing, explicit activation, standalone recovery access, interrupted-update rollback tests, and conservative memory/performance improvements before expanding Store or frontend features. The first fix parks the single HOME override even when /glassnx is incomplete, without overwriting an existing backup. It does not automatically restore stock HOME on boot; see docs/HOME-RECOVERY.md.
