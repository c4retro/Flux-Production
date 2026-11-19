# Flux v0.1.3 | Held arrow-key repeat

- Up/Down: immediate navigation, then repeat after 320 ms approximately every 60 ms.
- Left/Right: immediate value edit; repeat numeric Smoothing and FOV.
- Boolean rows: toggle once per physical press; no oscillating on hold.
- Insert, Enter, End and F11: edge-triggered.
- Focus loss cancels repeat; focus regain primes physically held keys.
- Added deterministic core tests for delay, cadence, release, and focus.
- No changes to settings.json schema/location, launcher process handling, or CS2 integration.
- Windows/MSVC compilation and on-screen held-key behavior remain to be tested.
