# Flux v0.2.12 handoff: diagnose zero player entities

## Baseline and problem

Input source: `Flux_v0.2.11.zip` (preserved separately).
Live v0.2.11 user log: `probe-11704-1900859.jsonl`, Steam build 26598758,
client.dll SHA256 `99a6720b29d8b477d55f0a2d7fd4333b5df13f354ba723804e996bead1231aa8`.
923 gameplay samples, 184 entity snapshots, 0 candidate players even while
local pawn/controller and camera matrices were read successfully.
**The exact entity-discovery failure stage was not observable in v0.2.11.**

## Probe changes

See `CHANGELOG_v0.2.12.md`. In the new JSONL, every record with
`type="entity_candidates"` contains:

- `list_pointer`: whether `dwEntityList` read succeeded, canonical address
  check and returned pointer as hex when available.
- `attempted_controller_slots`: 64 only when the list pointer is readable.
- `rejection_counts`: stage name -> number of first failures within this scan.
  No downstream failure is counted after a slot has already failed.
- `rejection_examples`: at most 2 slot/index pairs for each failure stage.
- `local_cross_check`: controller and pawn pointer availability, direct
  controller->pawn handle readability and index, whether the hypothesized
  entity list maps that handle back to the known local pawn, and whether either
  known pointer is encountered in slots 1..64.
- `view_matrix_available`, `local_origin_projection`, `candidate_players` and
  `candidate_count`. A null projection is not automatically a failed offset.
- `most_common_failure`: the leading first failure in that scan, or null.

The last `type="summary"` adds `entity_first_failure_counts`,
`local_controller_seen_in_entity_snapshots`, and
`local_pawn_seen_in_entity_snapshots`.
Console output includes `[ENTITY]` every 60 samples. JSONL remains the
primary evidence; no read-only process accesses are replaced with writes.

## Running on Windows

1. Keep v0.2.11 and v0.2.10 source/binaries backed up.
2. Extract the new `Flux_v0.2.12.zip` to a new directory.
3. In VS2026, build `Injector_EXE/Injector_EXE.sln` Debug x64. Rebuild
   `Flux_DLL/Flux_DLL.sln` too if testing the normal launcher; no DLL source
   changes were made for this milestone.
4. Join a **private -insecure** practice/Aim Botz session and run
   `.\injector.exe --probe-cs2` from `bin\x64\Debug`.
5. Play with bots alive for at least 60 seconds. On exit, upload the newest
   `bin\x64\Debug\reports\probe-*.jsonl` for analysis.
6. Review `rejection_counts` and direct local handle mapping; do not patch
   presumed entity offsets blindly. If entity discovery succeeds, next test
   projected pixel coordinates versus actually visible known player positions.

## Outcomes needed before ESP drawing

- Demonstrate stable nonlocal controller/pawn resolution and validate the
  local player cross-check.
- Independently verify world-to-screen projection convention and client size.
- Revalidate on a changed Steam build or client.dll fingerprint.
- Windows Debug/Release build and live gameplay tests still pending.

## Test status

- Portable Release C++20: 58/58 PASS.
- Structural project audit and research provenance: PASS.
- ASan/UBSan: 58/58 PASS when running the compiled sanitizer executable directly. The wrapper command timed out while compiling.
- Windows/MSVC Debug/Release: NOT TESTED in authoring environment.
- Live CS2 v0.2.12: NOT TESTED. No functional ESP exists.

## Scope controls

No DLL source touched in v0.2.12. Launcher normal load path, menu/renderer,
settings and the research-only `offsets.json` are unchanged. `FluxCoreTests`
remains in the DLL solution as in v0.2.11; moving it into its own solution is
an optional later cleanup and was NOT performed in this diagnostic patch.
