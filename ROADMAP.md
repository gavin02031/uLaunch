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
Reviewed HTTPS file handoff to the verified queue is implemented. Two resident tabs now share a single browser process. Background transfers and Store update
discovery remain open. Core now returns through the existing HOME lifecycle
when optional system applets reject launch. Startup error 2128-0100 still
requires matched Core logs and an Atmosphère report from an affected console.

Store product pages now inspect local NRO metadata in the two conventional
paths derived from the catalog ID, /switch/id.nro and /switch/id/id.nro.
Comparable numeric versions show update availability. Other layouts and
automatic update discovery remain open. Downloads require confirmation.
