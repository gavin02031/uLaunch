# Music and optional Spotify companion QA

GlassNX Music plays local audio files under /glassnx/music. Shuffle and repeat choices and volume persist. The separately installed Switify NRO is detected at /switch/Switify/Switify.nro. GlassNX does not redistribute Switify, access its credentials, authenticate Spotify, or implement a Spotify streaming engine.

Upstream: https://github.com/DomazinUS/Switify/releases

Follow its installation and login instructions. Full application memory requires a configured homebrew takeover app. From Apps > Music use ZR or tap the Spotify button. Confirm opening the external player. The optional upstream overlay/background service is independent; do not assume that local GlassNX audio or the built-in Control Center controls it.

Test on hardware:
- Empty local library, absent companion, present companion and missing takeover app.
- Cancel launch; close game; disable Safe Mode; launch; return from app.
- Verify local audio stops before launching the external player and HOME remains usable if launch fails.
- Shuffle 1, 2, and many songs; previous and next; end with repeat disabled, repeat library, repeat one; failed decode.
- Restart and verify volume, shuffle and repeat settings. Confirm local audio stays stopped during native app transitions.
- Verify no credential files or private account data are read, copied, logged or packaged.

Spotify Premium is required by the upstream player. Account compatibility and network availability are not guaranteed. Native streaming and background playback are upstream functionality, not verified on GlassNX.
