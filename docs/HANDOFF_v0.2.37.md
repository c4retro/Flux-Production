# FLUX v0.2.37 — Existing Read-Only Probe Diagnostic Upgrade

Date: 2026-11-18

## Goal and baseline

Starting point: `Flux_v0.2.36_COMPACT_NATIVE_LAUNCHER_SOURCE.zip`, preserving its native launcher, injector loading behavior, DX11 DLL, menu, settings and profile manager, and research-only `offsets.json`.

**This is an upgrade of the existing `--probe-cs2` mode, not a replacement probe.** It does not discover offsets, modify target process memory, or automatically mark any candidate verified.

## Changed code

- `Injector_EXE/src/ProbeCs2.cpp`: records bounded, structured local-controller → pawn-handle → indexed entity-list → pawn reference evidence in the existing `probe-*.jsonl` report. Reports the first unavailable link and recommended next check; includes original direct/lookup pointers, the indexed lookup failure stage, per-session outcomes and periodic console summary. Session metadata now identifies probe diagnostics version 0.2.37.
- `src/game/EntityProbeDiagnostics.h`: adds a portable nine-way `LocalLinkOutcome` classifier, next-check text, and per-session tally. All success-only sessions are reported as no unresolved failures, not falsely as a missing controller.
- `tests/game_tests.cpp`: adds two regression tests covering every local-link failure stage, the successful candidate case, the diagnostic counter, and no-failure behavior.

No changes to: entity offsets, mask/stride hypotheses, other memory-read procedures, installed-build SHA check, any game write path, normal DLL loading, GUI launcher, menu or settings.

## What the probe records

In each `entity_candidates` JSONL record, look at:

- `local_cross_check.diagnosis`: normalized first failed dependency, e.g. `indexed_pawn_lookup_failed`, `indexed_pawn_differs_from_direct_pawn`, or `direct_and_indexed_pawn_agree_unverified`.
- `local_cross_check.next_check`: suggested next investigative step, not a claim of a particular bad offset.
- `local_cross_check.direct_controller_pointer`, `direct_pawn_pointer`, `direct_pawn_handle`, `direct_handle_index`, `indexed_pawn_chunk_pointer`, and `indexed_pawn_pointer` when available.
- `local_cross_check.index_lookup_failure`: existing concrete stage (`pawn_chunk_read_failed`, `pawn_entry_read_failed`, etc.) if the proposed layout fails.
- `rejection_counts` / `most_common_failure`: the existing per-slot entity traversal rejection totals.

In the `summary` record, check `local_link_diagnosis_counts`, `local_link_dominant_unresolved`, and `local_link_next_check`. The console periodically emits an `[ENTITY]` line with the leading slot failure and local-link diagnosis; it does not dump pointer addresses into the console.

## Tests and caveats

- Portable release test suite: **86 passed, 0 failed** (the prior suite had 84).
- Research/source provenance check: **PASS**, but this does not prove a live offset.
- `tests/audit_projects.py` still assumes exactly two Visual Studio solutions and rejects the existing newer GUI solution structure. Audit **not passed**; this is not caused by the probe changes.
- **Windows compilation and live CS2 observations are untested here.** The next step is to build and collect a new JSONL session on the target PC.
- `--probe-cs2` continues to refuse any Steam build other than `26598758` or a different `client.dll` SHA-256. Do not remove the guard just to force data collection.
- An indexed pointer match is one consistency check, **not** independent proof that the entity list or an offset is correct. The bone-array and navigation-mesh definitions remain missing. No ESP gameplay feature was implemented.

## Windows user test

1. Keep the historical v0.2.36 ZIP archived. Copy this ZIP from Downloads to Desktop and extract, as in the user's established workflow.
2. Rebuild `Injector_EXE/Injector_EXE.sln` in Debug | x64. The existing GUI and DLL sources are preserved and may be rebuilt separately if needed.
3. Start a controlled, private `-insecure` CS2 practice/bot session; verify its build matches the probe guard.
4. Open PowerShell in the binary output directory and run: `./injector.exe --probe-cs2`.
5. Observe several changes (join bots, move, damage, respawn) without using normal multiplayer. Press Q or Esc to stop and flush the JSONL.
6. Send the new `reports/probe-*.jsonl` file and the console output. Focus on the summary and repeated `local_cross_check` values. No raw addresses should be promoted to production code until separately validated.

## Intended next decision

Use the detailed stage counts to identify **which hypothesis to validate next**, not to guess a new hardcoded offset. If the handle is unreadable, examine the candidate controller/handle relationship; if entry dereferences fail, assess the proposed list layout and associated evidence; if pointers differ, compare the independent references across game states. Only then consider a narrowly scoped follow-up adjustment to the same probe.
