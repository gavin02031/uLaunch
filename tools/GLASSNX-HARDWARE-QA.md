# GlassNX v0.15 device acceptance checklist

Use a backed-up SD card, known working HOME override and stock clocks. Do not add any sysmodule or enable Enhanced Glass during the baseline test. Keep the existing safe-mode file mechanism and recovery manager available. Install the complete release with the console powered off.

1. Cold boot, select profile, idle for 2 minutes. Visit all six pages. Test touch and controller navigation.
2. Launch an installed game, play, press HOME, resume. Repeat 10 times. Check for screenshot ghosting, input or audio bugs, and stalled transitions.
3. Close a suspended game from HOME. Verify Resume/Close disappears and wallpaper is clean. Repeat across three games. Never interrupt saving.
4. Sleep and wake from HOME and during a game. Repeat 5 times. Check that the game still works.
5. Enable About > Performance overlay. Record 30 seconds idle HOME, 30 seconds library navigation, 30 seconds Control Center, and 30 seconds while a game is suspended. Logs record callback FPS and longest frame interval; 60 FPS / 16.7ms is a target, not verified performance.
6. Test custom system icons, all four theme files if installed, and SteamGridDB with no game running. Try invalid key, offline mode and cancellation; original artwork should remain available.
7. Only after baseline passes, repeat 1–5 with Enhanced GPU Glass enabled. If crashes occur, disable it or use Safe Mode.
8. Save the relevant /glassnx/log_uMenu.log, /glassnx/log_uSystem.log and /atmosphere/crash_reports/ or fatal_errors/ records. Note firmware, Atmosphere version, emuMMC, active sysmodules, title, action, and build identifier. Do not include API keys or personal information.

Stop and revert to the known working HOME override if Atmosphere crashes recur. Test Discord separately only after baseline is stable. A host smoke test does not validate Switch GPU behavior.

## v0.18 acceptance additions
Verify all 4 wallpaper themes and compare with the attached art pack; log must say loaded from SD wallpaper pack. Test Home, Library, Apps, Settings, Control Center, lock screen, profile selector and Artwork Studio. Exercise each native applet handoff and return. Test at stock clocks over a 30-minute session, 20 launch/HOME/resume/close cycles and 10 sleep/wake cycles, then a normal multi-hour play session. For performance overlay, capture 60 seconds per screen after warm-up; target 59–60 FPS, p95 interval near 17ms, under 1% intervals over 18ms during steady navigation; record worst stalls including network/import and page switches separately. The histogram caps the reported p95 bucket at 81ms for 80ms or greater. No device acceptance claim until console logs and observation pass. Stop on any recurring fatal error; disable HOME override using the manager or a powered-off SD backup.

## v0.20 acceptance additions
On HOME press Down and move across each dock icon; test Up/B to return to games, and Down again while dock is focused. Verify Reduce Motion (UI Motion off) and suspended-game conservative mode. Settings > Controls > Dock center shortcut: cycle all five actions, reboot and verify preference persistence; test older preferences without Dock field. HOME Y and touch Search: submit and cancel, search games/apps/folders in current folder; X system keyboard, L shift, R symbols, Y delete, + submit. Test no-results clear and library-only search. Toggle Quiet in Notifications using Y and touch; ensure saved alerts still appear. Test launch/resume/close, sleep/wake, and repeated cold boots at stock clocks before calling stable.

## v0.21 acceptance additions
Test dock animation and notification badge in all wallpapers, reduced motion, Safe Mode and while a game is suspended. With the dock focused tap the already selected title: first tap must only select, second tap opens it. Right-stick click must not open title options from the dock. Home Y: submit an empty query, search games/apps/folders, B returns Home, Y clears into Library; X edit and clear query. Test keyboard byte limit and native fallback. In Appearance, controller left/right changes each slider and persists after reboot. Verify very low battery fill (do not deliberately deep-discharge). Repeat v0.20 baseline before claiming stable.

## v0.22 Prism acceptance additions
Verify profile/status header, About version, Safe Mode label, all wallpapers, battery bar at available normal/low charge, and shelf pagination (including more than 45 titles if available). In Quick Controls test all ten targets using D-pad and touch: sliders reserve left/right for value, up/down changes focus, upper/lower shortcuts remain reachable, B restores previous page. Check system state labels with and without a suspended title and enhanced glass flag. No clock-management claims. Verify Activity remains accessible via + and dock. Full baseline and native build still required.

## v0.23 native surfaces acceptance
System settings: tap all six categories, use L/R and D-pad, verify active category and first-row focus, return using visible Back and B. Enter Bluetooth paired/discover submenus, verify Back preserves cleanup and returns to category, then Home. Theme Studio: verify active theme indicator, scroll, tap Back, reopen multiple times, preview correct icon and cancel theme change; use a backed-up SD for apply/restart tests. Profile picker: all account cards, touch/controller focus, add-user handoff, pagination. Check shared glass buttons and sliders for clipped corners in all four wallpapers and conservative mode. Repeat v0.22 baseline and package checks before claiming stable.

## v0.24 device feedback regression checks
Open advanced System Settings and Theme Studio using each wallpaper, especially 1280x720 SD images: no white strip, no cropped wallpaper, readable rows and matching Home appearance. Verify missing wallpaper fallback; verify Back and HOME, repeated entry and exit, theme switch, sleep/wake and suspended-game return. Check firmware row fits and GlassNX version reads 0.24. Search keyboard: confirm white text remains readable on selected and unselected keys, symbols, shift, cancellation and system keyboard fallback. Check storage status against actual free space (do not deliberately fill SD), and test known Sphaira forwarder names and explicit category override. If Sphaira was manually marked Game, use right-stick title options > App or Automatic. Repeat lifecycle baseline and confirm release package and build ID.

## v0.25 Game Hub acceptance
From Home and Library open Game Hub via right-stick or touch. Verify title/cover/hero/status, cancel, launch, resume, add/remove favorite, reboot persistence, classification choices and rollback on failed save. Test favorite-filter removal and app classification, changing folder or title list, suspended title, Safe Mode, no art, and artwork edit/cancel/return. Verify profile avatar and X open collection overview when no title is suspended, counts reflect existing shared environment records, Favorites and Recently Played links reset prior search, Nintendo profile handoff, and X still closes suspended games only via confirmation. Activity clear sheet defaults to Keep alerts; test B and touch cancel before confirming clear. Ensure modal inputs do not propagate to Home/Library. Repeat lifecycle and wallpaper tests from v0.24. No device acceptance claim until verified.

## v0.26 controller language checks
Verify face button legends, stick-click rings, shoulder pairs and highlighted D-pad arms at 720p on all wallpapers. Check hints on Home with and without a suspended title, dock focused and unfocused, Library and Apps filters, Quick Controls slider vs shortcut focus, Settings, Activity, keyboard, Game Hub, Profile, Artwork Studio and Close Game. Verify they describe the real hardware actions; confirm existing touch action buttons still work and decorative hints do not activate anything. Check text cache and frame pacing in conservative rendering. Repeat v0.25 acceptance and confirm package build ID.

## v0.27 system experience acceptance
From Home dock, Quick Controls and Power settings, open the native Power Center: A on initial Back and B must cancel; test Sleep/wake, then cancel both restart and shutdown confirmations with A on Cancel, B, and touch. After saving and backing up SD, test actual restart/power off using the existing system handlers. Test lock screen with all wallpapers, custom lockscreen.jpg, without a selected account, and with a suspended game; verify full coverage, A and touch unlock, HOME unlock and fresh-touch latch. Toggle Lock screen previews under Settings > Power, verify history count remains but text and older preview are hidden, including first frame after re-entry; verify persistence on reboot and restore visible mode. No lock authentication is provided. Repeat lifecycle baseline and verify the published ZIP.

## v0.28 performance recovery checks
At stock clocks and no suspended game, leave Home idle for 15 seconds, measure callback FPS/late%, then navigate shelf and dock and compare Library/Apps/Quick Controls. Test default Performance and optional Quality with enhanced GPU glass off. Capture frame sample logs (render_submit_ms vs callback interval; last histogram bin includes >250 ms). Check reduced corner fidelity, static focus, artwork and cached glass; confirm keyboard, power, lock, theme changes and game launch/resume/close. Verify Minus recovery and Plus+Minus return, correct restored legacy top icons, low-battery notifications and status refresh. Do not claim 60 FPS without measurements.

## v0.29 fast path acceptance
Compare v0.28 and v0.29 in Performance at stock clocks after 15 seconds on Home and during shelf movement; record FPS/late% plus render_submit_ms from logs. Check keyboard, Quick Controls, button glyphs and rounded selection outlines in every theme, Quality profile, Safe Mode and suspended state. Add/remove entries, switch folders, search, toggle favorite/category, change sort, launch/resume/close and verify no stale indices or titles. Check that cache memory stays bounded (3 MiB new shapes, 2 MiB small surfaces, 6 MiB material textures) and package tests pass. No hardware FPS claim until measured.

## v0.30 Files and blur checks
Open Files from Apps touch and left-stick click, Storage settings, and the optional center dock shortcut. Test empty and nested folders, root Back, X close, L/R page jumps, A metadata, Y refresh, long filenames, non-ASCII names, SD errors and a directory larger than 512 entries. Confirm read-only behavior and no per-frame directory polling; verify blocked access with a suspended game and Safe Mode. Confirm dock shortcut persists, existing preferences still load, and no regression to launch/resume/close. Compare Home idle and navigation FPS/late% against 0.29 at stock clocks; change all themes and blur strength and inspect material appearance and cache warm-up. Native package validation required.

## v0.31 personalization acceptance
Open Settings > Appearance > Theme Studio; navigate every tile with D-pad and touch, apply all seven accents, reset with Y and return with B. Check selected cards, header, dock, Files and settings on all four wallpapers; ensure destructive/status colors and white controller symbols remain readable. Test preference persistence after reboot, old preference file without optional fields, and clock formatting at midnight/noon/afternoon and while offline. Check wallpaper previews populate gradually, X cycles wallpaper, and installed themes remain reachable via Homebrew. Test safe and suspended modes, baseline lifecycle, Performance vs Quality, and release package. Record actual FPS and late-frame percentage; no hardware claim until measured.

## v0.32 game page acceptance
Open Game Hub via right-stick on several installed titles, compare playtime and launches to the same Nintendo profile, verify no fake zero on denied service, refresh Y, switch profiles and reopen. Exercise all six actions and directional routes, touch, B back, artwork/category changes, launch/resume and suspended behavior. Check captures for exact title ID in NAND/SD and no unrelated images, empty/unavailable/partial scan, L/R pagination, thumbnail decode errors and X Album; repeat with missing SD and suspended game. Verify all six milestones against real playtime and launches and unknown status on failed query. Measure Home and game page performance at stock clocks; verify package and baseline lifecycle.

## v0.33
Test A and touch on games, folders, utilities, search results and suspended titles; verify Play, Quick play, B, HOME and Safe Mode. Check dates against system history and missing statistics. Verify no double activation, all game page actions, performance and release package.

## v0.34 cinematic library acceptance
On real Switch Lite compare SMO, AC Mirage and Minecraft Dungeons II to the v0.33 photos. Verify full-bleed art without distortion, readable title on bright/dark art, visible Play triangle and label, long titles, no artwork fallback, first/last dates, achievement earned/unknown, screenshots before and after gallery, pagination and return to first page, and all directional routes and touch. Test absent/denied Album, safe/suspended state, close/resume and artwork/category/favorites. Enable diagnostics and compare page and Home FPS. Confirm archive and build before installation.

## v0.35 journal and media checks
Verify first import does not toast, subsequent threshold crossing toasts once after persistence, progress survives reboot and lower system counters, different Nintendo users and NANDs stay isolated, journal failures do not overwrite malformed data. Test profile timeline, paging, screenshot full view/back, movie listing and Album fallback, large/missing/denied captures and conservative rendering. No claim of story achievements or native video playback. Verify release package and actual hardware FPS.

## v0.36 personalization and audio
Verify previous v0.35 journal compilation and runtime persistence, profile isolation, totals, showcase and timeline. In Game customization test both flags independently, confirm/cancel launch, direct launch, resume and right-stick access, reboot persistence, default A opens game page and safe mode recovery. Create /glassnx/music and test small MP3/WAV/OGG/FLAC files, empty/missing folder, malformed files, unsupported codecs, play/pause/stop, track navigation, volume, touch, exiting/returning, and applet/game lifecycle; verify menu BGM restoration and no overlapping music. Toggle system sounds, confirm opt-in setting persists, check navigation and milestone cues, verify stock-clock FPS and safe/suspended mode. Check release package.

## v0.37 wake acceptance
Test at least 10 physical-power-button sleeps/wakes and 10 GlassNX Power Center sleeps at stock clocks. Record wake in slow motion: first visible UI should be lock screen, not HOME; no prior-HOME fade, no stale clock/notifications, no unlock from held A/touch. Test HOME unlock, A/touch unlock, selected/unselected profiles, lock screen disabled, suspended game, Music audio cleanup and post-wake sound. Verify 12/24-hour format, wallpaper override, empty notifications and hidden previews, charging/low battery, and subsequent launch/resume. Physical wake timing depends on system delivery and must be tested on hardware.

## v0.39 Control Center
Test without sys-clk, disabled service, supported API v4, and incompatible versions. Confirm no write on opening, Cancel, low battery, invalid/high SoC temperature, Safe Mode, unsupported frequencies, changed profile, or active global override. Read back saved profile in sys-clk Manager, verify other profiles unchanged and clear selected profile; check actual clocks on next game resume, temperatures and stability. Test long HOME on HOME, in game, in another applet and locked; stock overlay may still handle the event. Short HOME and ZL/ZR must retain behavior. Verify wake, audio, and build package. Never infer delivered clock or FPS from requested preset.

## v0.39 wake regression
Check all lock-screen labels at cold launch/manual lock, physical power sleep/wake from HOME, game page, profile, software sleep, auto sleep, disabled lock screen, suspended game, and a foreground game without HOME. Check A/touch after wake, held inputs, 12/24-hour date, custom wallpaper, notification privacy, and repeat ten sleep cycles. Record wake with slow-motion video; verify no HOME flash. Core must fall back within 900 ms if menu cannot acknowledge; no permanent sleep blocker. Install matched Core/Menu. No hardware guarantee until measured.

## v0.40
Test music with two short audio files: natural end advances, final end restores BGM, repeat wraps, pause does not advance, unsupported next track stops without repeated decode, stop/refresh/back and sleep clean up. Toggle sound cues repeatedly; verify no overlap or stale chunks after wake. Browse fullscreen screenshots across page boundaries, skip movies, hide/show controls, back and failed decode preserve selection. Verify v0.39 wake regression and full package.

## v0.41 online updater
Check current release, development preview, offline and wrong clock/CA, GitHub HTTP failure, B cancel, interrupted network, SD full, wrong byte count/hash, existing staged ZIP, and pending recovery. Verify no live writes until explicit install confirmation. Download next published version, inspect staged ZIP, install from Manager with all games closed, reboot, verify matched versions and restore from recovery backup if needed. Check HOME shortcut and refusal when game suspended. Keep original SD backup. No claim of hardware update success until tested.

## v0.42
Start local audio then B out of Music; navigate HOME, Library, game page, Files, Settings, Control Center, and back to Music. Check next/repeat, pause, end-of-queue and stop restore menu BGM, touch and controller navigation on the mini-player, native applet/game/sleep/legacy transitions release audio. Confirm no playback in Safe Mode/suspended state. Open/dismiss single alerts with touch and X, verify persistence after reboot, quiet and clear-all, battery/achievement categories. Verify complete OTA release via v0.41 updater and no data loss. Test performance at stock clocks.

## v0.43
Back up save first. With SMO closed, open game page and check slot 1 save result. Compare distinct moon flags and kingdom unlocks against a trusted save inspector; do not equate distinct flags with total moons deposited. Test unsupported slot, invalid CRC, denied access, no account, suspended title, Safe Mode, two accounts and sys/emu separation. First import silent; gain new threshold, close title, reopen page or Y refresh, verify one notification and timestamp persists across restart. Verify no save writes; existing Activity milestones intact. Confirm OTA package and release notes.

## v0.46 development acceptance

- On Switch Lite record the exact firmware, Atmosphère version, commit, active
  sysmodules, and boot phase for each cold boot. For 2128-0100 collect the
  matching Atmosphère report and both GlassNX logs before the next reboot.
  Keep credentials and private URLs out of shared reports.
- Capture sleep entry and wake on video with the lock screen enabled. Check
  the first displayed frame and held-button suppression. Open and return
  from Album, profile, network settings and controller settings.
- Open two distinct pages, scroll both, switch with touch and the right
  stick, go back in each, reload, then quit to HOME. Repeat while one tab
  loads media. Check strict and balanced redirects on two controlled hosts,
  a subdomain, and an HTTPS downgrade.
- On a test SD use a small authorized HTTPS fixture. Cancel URL review,
  discard a pending link, reject a wrong size or SHA-256, interrupt and
  resume a valid transfer, and verify the final bytes externally. Confirm
  that an existing destination survives an attempted conflicting download.
- Compare rounded cards and selection outlines in regular and conservative
  rendering on the same screen. Record frame intervals for both.
