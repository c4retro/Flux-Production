# FLUX v0.2.49 - Experimental Box ESP candidate (source only)

Starting point: **remote `v0.2.48-bhop-working` commit**. This experimental patch changes only the Box ESP entity resolution candidate, supporting layout helper, related tests and documentation. It does **not** edit Bunny Hop, protected GUI/menu/renderer files, injection lifecycle, or the dumper.

## Why

The v0.2.46 read-only probe found 10 player candidates in 56 stable snapshots using a **chunk table at `0x10` and entity entry stride `0x70`** for CS2 Steam build **26772654**. The original Box ESP still resolved entity pointers using a historical **`0x78`** stride. This mismatch can prevent the local pawn cross-check from succeeding. The observed `0x70` is still a *research candidate*, not a validated live Box ESP implementation.

## Change scope

- Box ESP only now uses a dedicated `espEntryPointerOffset()` helper mapped to the probe's `0x70` candidate. Historical `entryPointerOffset()` (`0x78`) remains unchanged for comparison.
- Box ESP refuses to sample if the current installed CS2 build and `client.dll` / `engine2.dll` disk SHA-256 values differ from the known probe fingerprint. The supplied offsets remain **unverified** and are **not** silently upgraded.
- The **direct pawn == indexed pawn** check must pass before any opponent processing. The feature remains read-only and only scans up to 64 controller slots.
- The pre-existing Box on-screen test status now distinguishes counts of controllers, plausible pawns, opposing pawns, usable origins and projected boxes. No menu appearance changes.
- Preserves approximate 72-unit standing head height; orientation/matrix and bone data remain speculative. No promise of correct 2D boxes yet.

## Test protocol (Windows, in-person validation required)

1. Preserve the working `v0.2.48-bhop-working` source and binary folder. Download the `dev/v0.2.49` branch ZIP into a **new** folder.
2. Open `Flux_Launcher_GUI/Flux_Launcher_GUI.sln` in Visual Studio 2026, **Debug | x64**, build all matching parts. Do not mix old DLL and injector binaries.
3. Run only in a private `-insecure` practice session with bots. If the current CS2 version does not match build `26772654` and the two pinned DLL hashes, Box ESP will decline to read candidate memory.
4. Enable **ESP > Box** in the existing in-game menu, then hide the menu. Look for `ESP TEST / ...` near the top-right.
5. Record the exact status text and whether red boxes appear around opposing alive players. If `boxes=0`, the counters distinguish an entity-link, origin-read, or projection problem; do not assume the renderer failed.
6. Disable Box if the game behaves unexpectedly. Report the screenshot and status. Continue evidence-led investigation rather than guessing offsets or disabling safeguards.

## Validation boundaries

Portable GCC/Clang tests, UI source-lock check and structural assertions can validate **source changes** only. Windows/MSVC compilation, the actual DLL and CS2 gameplay/graphics behavior require user-side testing. Existing `v0.2.48` Bunny Hop had earlier user-confirmed repeated jumps, and this patch does not edit that implementation.
