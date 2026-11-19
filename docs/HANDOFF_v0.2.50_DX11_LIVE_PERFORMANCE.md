# FLUX v0.2.50 experimental DX11 live-frame and performance diagnosis

**Status: source-level candidate; Windows/MSVC and CS2 frame stability not yet verified.**

Based on `fix/v0.2.49-esp-bhop-stability` (preserve the previously tested version in a separate folder). The user has confirmed Bunny Hop was recovered and the Box ESP ALL/TEAM/ENEMY filter works; severe frame-rate problems persist even with Box=0. Never claim the changes here fix the frame-time problem without an A/B test.

## Technical correction

DX11 is the *rendering* API; it does not offer a CS2 player list or enemy world coordinates. Attempting to infer those from back-buffer pixels or GPU readbacks would be slower and unreliable. Instead, this experiment draws through the **existing DX11 renderer**, with **current-frame player state obtained through an explicitly bounded guarded local memory reader** in the injected process. There are no asynchronous entity/position snapshots, delayed smoothing buffers or 50ms player sampling loop. We retain the old 0x70 entity-entry research candidate and verified-build fingerprint checks. The background thread now only performs *one-time* build/module SHA verification. Safety: private `-insecure` practice only; no anti-cheat bypass and no game-memory writes.

## Performance scope

- Cache the confirmed DXGI swap-chain device identity instead of re-querying `IDXGISwapChain::GetDesc` and `GetDevice` on every Present callback. Re-check on swap-chain change. Unrelated swap chains remain unmodified.
- Cache `GetBuffer(0)`, the derived render-target-view and dimensions until the existing ResizeBuffers hook invalidates them. Device loss also invalidates the cache. **Do not remove the D3D11.1 state isolation**: it protects the game's pipeline and is relevant to past lighting complaints.
- Guard transient in-process pointer reads with a tiny MSVC SEH copy boundary, a canonical-user-address check and a 256-byte per-read cap. Do not call `VirtualQueryEx` or `ReadProcessMemory` in the Box ESP per-frame hot path. Retain the original Windows diagnostic reader unchanged for separate research tools and Bunny Hop.
- Limit the Box ESP's direct frame work to approximately 1.8ms before aborting the remaining slots; a `budget-limited` HUD warning means the view is incomplete, not a verified player count. No artificial old position reuse.
- Log `PERF DX11` summaries every 5 seconds in the **integration** log. `flux_*_us` measures the pre-Present callback; `present_*_us` includes the game's native Present wait/VSync and cannot by itself be assigned to FLUX. Units are microseconds; divide by 1000 for milliseconds.

## A/B testing

1. Build from a **fresh directory**, Visual Studio 2026, Debug|x64. Test only with matching binaries in private `-insecure` bots.
2. Compare game with **no FLUX injection**, then FLUX with Box=0 and Bunny Hop=0, then Box=0/Bunny Hop=1, Box=1/Bunny Hop=0, and both=1.
3. In each case record stable FPS, largest frame spike and a few `PERF DX11` lines. Do not diagnose based solely on average FPS or standing in the CS2 menu.
4. For Box=1, test ENEMY, TEAM and ALL. If HUD says `budget-limited`, we need to optimize the player traversal further rather than increase the budget blindly.
5. Confirm Bunny Hop remains repeatable through multiple landings and respawns. The Bunny Hop source, UI-locked renderer and menu assets are unmodified.
6. For lighting anomalies, compare no-injection versus injected runs and include the DX11 log. If corruption occurs, stop rather than disable state restoration.

Portable source tests and Linux C++ tests can catch regressions but not prove Windows ABI, SEH behavior, render-thread frame time, or CS2 input consumption. Do **not** merge into main until a real build and A/B test pass.
