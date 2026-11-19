# FLUX v0.2.44 | Read-only entity-layout comparison

## Source of evidence

- User-supplied `probe-9256-6391000.jsonl`, Steam build `26748068`, 661 samples, 132 entity snapshots, 623 complete local baseline samples.
- Local controller/pawn pointers are readable during active gameplay and their pawn handle is available.
- 127/132 local cross-checks fail at `indexed_pawn_lookup_failed`. All player-list scans have zero accepted entities.
- 128 snapshots observed the local pawn candidate handle index `545` or another readable index and the indexed read generally failed at `pawn_pointer_invalid`.

## Change summary

- Added a **research-only layout comparison** to `Injector_EXE/src/ProbeCs2.cpp` every 30 samples, under the existing Steam-build and two-module-fingerprint gate.
- Compares 9 explicitly marked hypotheses: chunk-base offsets `0x08`, `0x10`, `0x18` and entry strides `0x70`, `0x78`, `0x80`.
- Logs the proposed pawn chunk, pawn entry address, raw entry pointer, whether that pointer equals the independently read local pawn, and whether a controller candidate in slots 1..128 equals the known local controller.
- Existing read-only baseline (`0x10` / `0x78`, slots 1..64) unchanged. No offsets promoted to verified. No game memory writes.
- Extended portable address arithmetic helpers and added a test for alternative candidate math; previous tests unchanged.
- Only changed injector/version banner, `ProbeCs2.cpp`, `EntityProjection.h`, `tests/game_tests.cpp`, and this handoff. Launcher and DLL kept byte-for-byte identical.

## Test and next action

Build `Flux_Launcher_GUI.sln` Debug x64 in Visual Studio 2026, run private `-insecure` practice CS2 with bots, then select Probe. Collect 60+ samples and upload the new `probe-*.jsonl` file. Inspect `entity_candidates.layout_comparison` records and compare matching candidates across multiple snapshots. Do not assume any candidate is correct without runtime corroboration. The existing guard rejects unknown game builds or module changes.

**Build scope**: Portable tests on Linux are not MSVC or Windows validation. No runtime CS2 validation performed in this environment.
