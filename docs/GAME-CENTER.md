# Game Center 2.0 — media preview
The existing Game Center includes user-specific Horizon statistics, local milestone journal, Odyssey save goals, Album screenshots and an Artwork Studio. The preview expands the individual game page without writing game data.

## Trailers
Place a locally authorized trailer at /glassnx/trailers/<lowercase 16-digit title ID>.gnxt. Convert MP4 or other local video on a computer with Python 3 and FFmpeg:
```
python3 tools/glassnx_trailer.py trailer.mp4 0100000000010000 --output trailers
```
The converter uses the first 30 seconds, 480x270 at 10 fps, muted. The file is a bounded sequential JPEG stream with fixed header, frame count and little-endian frame lengths, not an MP4 decoder. No videos are bundled or fetched. No audio, online streaming or automatic metadata discovery yet.

On an individual game page, after 10 uninterrupted seconds a valid local trailer plays in the hero region once. Any controller or touch input stops playback and resets the timer. X toggles autoplay for the current visit. Leaving the page, sleep/transition or suspended-game/Safe Mode releases the file and texture. Invalid files fall back to artwork without retrying every frame. No new GPU target or background thread. One streaming texture is updated at most 10 times per second. Decoder cost and battery impact need actual Switch Lite measurements.

QA: missing/truncated/oversized/wrong-resolution preview; 9.9s vs 10s; input while playing; X disable/enable; switching titles; leaving page; suspend/resume; sleep; failed decoding; repeat after input; no launch or screenshot regression. Host tests cover header, idle and JPEG dimension checks, not native decoder performance.
