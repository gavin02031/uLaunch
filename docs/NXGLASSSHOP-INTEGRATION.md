# GlassNX Shop — integration boundary

Reference: gavin02031/nxglassshop at bdf6d395ba06efae4e118af08d016001743d960c, fork of i3sey/pipensx. The reviewed README, BUILD, CMake, source inventory and third-party notices identify distinct catalog, torrent, download manager, installer, web, UI and proposed background-service responsibilities. Its current NRO requires application mode. Its GPLv3 license and third-party dependencies must be reviewed for compatibility with GlassNX's GPLv2 license before linking. No upstream source or assets are copied by this commit.

## Native implementation
- Original GlassNX UI, new Shop header and consistent dark palette.
- Installed software opens the existing native Storage Center with return to Shop; active transfers must first pause.
- All / Active / Queued / Finished / Errors queue filters use original queue indices, preserving the target of pause, retry, remove and reverify. A filtered-out task cannot be selected accidentally.
- Existing HTTPS, checksum, source-slot and safe archive behavior retained.
- No separate NRO is required for these features.

## Future work
A complete runtime integration is not delivered. Evaluate a separately licensed, optional and resource-bounded backend for authorized transfers, with an explicitly versioned interface and safe process lifecycle. Do not run a full Borealis renderer or unbounded network engine in HOME/Core. Test memory, suspend, sleep, SD removal and queue persistence. No default third-party game catalog, entitlement changes, ticket import or automatic commercial-game installation is introduced. Use only authorized content and publisher-provided or user-owned sources.

## QA
Test filters with interleaved statuses and active queue transitions, empty filters, removal/retry/reverify, touch and controller parity, Installed software entry/return, refusal while a job is active, Safe Mode, and both drives. Host tests verify filtering/index mapping; native build and hardware testing are separate.

## Backend preservation and build gate
The fork remains the independent GPLv3 source of truth; no source files or presets are removed from it. A read-only GitHub Actions workflow checks out its exact revision, including pinned dependencies, and compiles its existing headless portable torrent CLI. This does not run network transfers or ship the CLI, catalog, or installer in GlassNX. Passing this gate verifies host compilation only. Native Switch backend compilation, bounded transfer service, explicit authorization of sources, and IPC integration remain open. The upstream daemon currently exposes a diagnostic endpoint rather than a torrent engine. Its documented system-pool measurements rule out treating a full daemon as a drop-in replacement. Any separately distributed backend must retain its own license and notices, and not be linked into the GPLv2 shell without compatibility review.
