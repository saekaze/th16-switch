# Changelog

## 1.00a-r1

- First Switch release of Touhou 16 on the johnthreekay/th16 decompilation
  (commit in `UPSTREAM_COMMIT`), compiled natively for ARM64.
- The 640x480 picture at the full screen height, pillarboxed.
- Vsync pacing with a 60 Hz timer fallback.
- Shorter shader path for the most common sprite and bullet draws.
- Requests the system's handheld performance profile (GPU 460.8 MHz) when
  started with full RAM.
- `th16-switch.log` and `log.txt` are written next to the game data.
