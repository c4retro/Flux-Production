# Flux v0.2.8 - Read-only offset preflight

Base: Flux v0.2.7 (user-reported working). No change to `flux.dll`, its renderer or its menu, and no change to the injector DLL load or auto-start sequence.

Changes:
- Read-only **RVA image-bound preflight** per candidate; never equates "inside image" with a proven offset.
- When an installed module image is known and an unbound RVA cannot fit, `OffsetManager` reports an invalid address instead of silently treating it as an ordinary unverified candidate.
- Launcher prints Steam-build/profile compatibility and a structural summary. Diagnostics JSON records the status and reason for every offset, and counts.
- Added three portable regression tests for unbound research, impossible RVAs and missing module/field data.
- Updated console banner to v0.2.8.

**Important:** Existing `offsets.json` remains unverified research. No values were silently replaced with web data, no live CS2 game was available here, and this update does NOT assert a single verified in-game address. Any future actual verification must bind to the exact installed build and pass independent semantic tests.

Run `injector.exe --diagnose-cs2` before the normal launcher to produce `%LOCALAPPDATA%\Flux\reports\cs2-<PID>.json`. This mode does not load the DLL. Do not share reports containing paths and module data publicly without review.
