# FLUX v0.2.45 | November 19 small CS2 patch / read-only Probe refresh

## Evidence

- FLUX v0.2.44 Probe refused Steam build `26772654` because it expected `26748068`. The gate exited code 3 **before reading offsets**.
- User-provided v0.2.44 Diagnosis: client.dll SHA256 `9e0fd6aa19a8cb491c45ae5e9ce3d13716892a42c578e0c4911cf9c3ffaa67ee`; engine2.dll SHA256 `604e3d5420023826991c7c0ac575229b39e505912f7ae0d5ea5b82900970f79e`.
- Earlier client.dll SHA256 `39de4a6d1881ebf9726a43ffcb1e05ce12d007750053afc52eed5a97b7d21c7d`. engine2.dll SHA256 unchanged.
- User-run native C++ dumper v0.1.1 generated `output.zip`; `modules.json` fingerprints **exactly match** Diagnosis for both modules. The dumper's `offsets.json` repeated `dwEntityList=0x270C680`, `dwLocalPlayerController=0x252ED78`, `dwLocalPlayerPawn=0x2557538` and changed two secondary candidate global addresses: `dwGameRules: 0x1BAE5F0 -> 0x2556E78`, `dwSensitivity: 0x25546C8 -> 0x2554648`. Unique signatures are research candidates, **not semantic verification**.

## Exact changes

- `src/game/ProbeBuildGate.h`: guard read-only Probe on `26772654` and exact fingerprints of BOTH modules.
- `offsets.json`: stage a new, deliberately **UNBOUND** 65-entry research inventory for current build, preserving null module SHA fields so no game-facing features are activated. Update only two changed source-candidate values and their provenance; keep 2 missing values and all other candidates. Source provenance and caveats preserved.
- `Injector_EXE/src/ProbeCs2.cpp`: require staged research profile ID and guard, update session metadata version to `0.2.45`; preserve 9 read-only entity-layout hypotheses and all existing sampling logic.
- `Injector_EXE/src/diagnostics/Console.h`: version banner `0.2.45`.
- `tests/game_tests.cpp`: reject old build and client fingerprint; assert new profile stays UNBOUND, count/2 missing/candidate provenance, and 2 updated native candidates.

No changes to GUI, DLL, renderer, menu, injector process-write flow, or entity-list traversal logic. FLUX v0.2.44 remains a recoverable ZIP baseline. New-build fingerprints and candidate offsets do **not** prove any structure's runtime correctness.

## Windows test

1. Extract the new ZIP to its own folder, build `Flux_Launcher_GUI.sln` using Debug | x64, then start CS2 in a private `-insecure` bot session.
2. Click **Probe**. The `26772654` + both-fingerprint guard must pass; otherwise exit code 3 and upload the mismatch output.
3. Collect 90-180 samples; Stop; upload `reports/probe-*.jsonl`.
4. Inspect `entity_candidates.layout_comparison`. Do not interpret any matching hypothesis as verified without repeated structural and semantic cross-checks.

Portable regression tests cannot validate an MSVC Windows build or CS2 runtime behavior.
