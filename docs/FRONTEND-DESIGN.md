# Prism frontend refinement

Design references studied: [SUMEE! Lite](https://github.com/getzemani63/sumee-lite) at a0a4b94cace5006305cf7b4fb5cd38e2b6b86475 (README, AppIconView, AppGridPage, HeaderView, GameCardView, GameLiveAreaView); iiSU is an artwork-first handheld frontend inspiration already recorded in GLASSNX-PRISM.md.

SUMEE's CC BY-NC-SA 4.0 license is not the license of GlassNX. No SUMEE code, images, sounds or icons are imported. The native C++ implementation uses original layout mathematics and existing GlassNX assets and renderer.

## First pass
- Square, softly rounded game artwork with a stable label area and selection frame; utility/homebrew tiles have circular artwork and a different optical treatment.
- Focus expansion is constrained inside the existing hit rectangle, with static focus in conservative mode.
- Floating dock uses small circular utility symbols and a restrained ring for focus.
- Home featured title and device widgets have clearer hierarchy. Keep the existing touch/controller routes, game page, installed-game launch, storage and recovery behavior.
- Library and Apps share the original typography and material components but use different visual identities.
- No new GPU targets, network requests, assets or dependencies.

## Device acceptance
Check Home/Library/Apps on Switch Lite at stock clocks with each wallpaper, controller and touch, 0/1/many titles, long names, homebrew without icons, favorites, active game, Safe Mode, reduced motion, page changes, and all five dock slots. Confirm no clipping, no overlap with labels, readable selection, unchanged launch/close behavior and no frame-time regression. Host tests validate geometry only; actual device performance remains unverified.
