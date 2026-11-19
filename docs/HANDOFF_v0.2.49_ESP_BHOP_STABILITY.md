# FLUX v0.2.49 - Experimental ESP/Bunny Hop stability recovery

**Status: source-only patch; not yet validated by MSVC or a live CS2 build.**
**Base:** `dev/v0.2.49` (`c94ab6523cce4d3261a216e3ebb06dc06be4b1ec`).
**Recovery:** `v0.2.48-bhop-working` is unchanged; `main` and the earlier `dev/v0.2.49` branch remain unchanged.

## Evidence from owner's live test (November 19, 2026)

- Bunny Hop previously worked in v0.2.48 and initially in v0.2.49, but later stopped in the same test.
- Box ESP produced visible red outlines with diagnostics `boxes=5 pawns=9 enemy=5 origins=5 controllers=9`, and later `boxes=3 pawns=6 enemy=3 origins=3 controllers=9`. Player linkage and initial world-to-screen projection are therefore supported, although box dimensions/flicker are not yet validated.
- Owner reported severe stuttering and anomalous lighting, and reported that turning Box OFF **did not** restore normal performance. Do not claim Box scans are the only cause without isolation tests.
- `Players` was a persisted setting but the old Box ESP renderer hardcoded enemies, so TEAM/ALL didn't work.
- DX11 rendering and the existing menu work, but there is no frame-time trace isolating the hitch source yet.

## Fix boundaries

1. Box ESP's repeated memory reads, pointer/health/team checks and module SHA inspection now occur on a separate background `std::jthread`. The DXGI callback only copies bounded cached snapshots, applies the selected player filter, projects coordinates and submits rectangles. Snapshot freshness is limited to 250ms; scans run about every 50ms only while Box is enabled. Worker sleeps while disabled.
2. Correct persisted `Players` policy (`0=ALL`, `1=ENEMY`, `2=TEAM`), exclude the local pawn, and color included teammates blue. No menu layout/styling changes.
3. Keep the previously tested `0x10 / 0x70` read-only entity candidate, direct/indexed pawn consistency check, build+SHA guard, and no memory writes. Offset candidates are still **not independently verified**.
4. Limit box jitter with light frame-to-frame interpolation, rejecting offscreen/invalid/stale geometry. Existing approximate 72-unit head point remains unverified. A world-projected box behind a wall can be expected for this experimental visualizer.
5. Keep the known Space scan-code `SendInput` Bunny Hop input. Move read-only player ground-state inspection and its expensive initial fingerprint to a second worker (20ms cadence) so the render callback consumes a fresh bounded observation instead of repeatedly reading process memory.
6. Replace the former *permanent* Bunny Hop disable after three missed airborne observations with a pause **until Space is released**. A missed observation waits 650ms instead of 250ms; up to two bounded retries can recover a missed input while Space stays held. Real Windows input errors, invalid offsets or game-fingerprint mismatches still fail closed.
7. Do not edit any of the eight UI-locked source/artwork files, the injector, general renderer state restoration or menu navigation.

## Windows validation matrix (owner required)

Use a fresh directory. Build the `Flux_Launcher_GUI.sln` solution **Debug | x64** in Visual Studio 2026 and use only matching injector/DLL files. Test in private `-insecure` bots on an unchanged Steam build and module hashes. Do **not** update to `main` or promote to release on portable tests alone.

| Case | Box | Bunny Hop | What to capture |
| --- | --- | --- | --- |
| A | OFF | OFF | Baseline frametime/FPS with FLUX running versus without FLUX |
| B | OFF | ON | Several continuous Space-held jumps, FPS and Bunny Hop log messages |
| C | ON | OFF | Enemy, TEAM, ALL selection; stable rectangles, performance and ESP status text |
| D | ON | ON | Regression test both, performance, focus/menu/respawn behavior |

For each case compare *with and without* FLUX when feasible. If even A stutters, the general DXGI integration or game environment is implicated rather than just Box scanning. If Bunny Hop pauses, release/rehold Space and inspect the integration log (messages start `Bunny Hop:`). Any white appearance during spawn protection may be normal game behavior; persistent lighting corruption must be separately diagnosed with clean runtime comparisons.

## Validation status

- Python source-scope checks and the 8-file UI-lock check passed in assistant's local test copy.
- Portable C++20 filtering/unit test passed: 93/93 core tests under Clang (original v0.2.48 source plus scoped recovery edits). Not a native Windows build.
- **Untested:** threading under the real injected Windows DLL, game FPS/frametimes, actual Space pulse consumption, proper box stabilization and ally filters in a match. Requires owner feedback before merge or tag.
