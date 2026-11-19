# FLUX v0.2.46 | Read-only entity enumeration stride test

## Source baseline and evidence

- Started exclusively from FLUX v0.2.45 full source ZIP. No rebuild from scratch.
- User-provided v0.2.45 Probe JSONL (`probe-16440-6660171.jsonl`, build `26772654`) recorded 19 read-only layout comparisons. Candidate chunk table `0x10`, stride `0x70` matched the independently observed local controller in 19/19 snapshots and direct pawn in 16/19. Eight other combinations matched neither consistently.
- At samples 360, 390 and 540 the directly observed pawn differed from the handle-indexed pawn even with stride `0x70`; possible transitions must not be assumed to explain all mismatches.
- Signature/build/fingerprint match is a research gate, **not semantic verification**.

## Focused modifications

- `src/game/EntityProjection.h`: add `kReadOnlyProbeEntryStrideCandidate = 0x70` and `probeEntryPointerOffset()`, **separate** from existing `kEntryStrideCandidate = 0x78` and `entryPointerOffset()` used by experimental ESP.
- `Injector_EXE/src/ProbeCs2.cpp`: only the standalone read-only probe's entity enumeration (including controller-to-pawn handle resolution) tests `0x10/0x70` rather than `0x10/0x78`. JSONL `entity_layout` records the new candidate. Preserve nine-layout comparison every 30 samples, 1..64 primary scan, and 1..128 bounded comparison.
- Log previous local controller, pawn handle, direct pawn and indexed pawn pointer snapshots, flags for observed pointer changes (nullable when data missing), sample health/life state and evidence during mismatches. Record transition and mismatch totals in the session summary. These are descriptions of observations, never claims about their cause.
- Change CLI banner and JSONL session metadata to `0.2.46`. Add a portable regression test asserting probe-only 0x70 while the ESP helper remains 0x78.

## Unchanged scope

- GUI/launcher appearance and behavior, injector DLL loading, game DLL, ESP feature code and feature activation.
- Both module fingerprints, Steam build `26772654`, unbound 65-entry research `offsets.json`, and guard behavior. No offsets are marked verified; nothing writes to CS2 during Probe.
- This package does **not** merge any developer tools into the launcher.

## User validation

1. Extract into a fresh folder. Build `Flux_Launcher_GUI.sln` in Visual Studio 2026, Debug | x64.
2. Start a private `-insecure` practice session with bots and run **Probe**, not Launch/Inject.
3. Collect about 120–180 samples and press Stop. Upload the newest `reports/probe-*.jsonl`.
4. Check `entity_candidates.entity_layout`, `candidate_count`, `local_cross_check.pointer_history`, `mismatch_evidence`, and final `summary.local_pointer_transition_counts`.
5. A successful local-controller or pawn match does **not** constitute verification of enemy-player enumeration, model skeleton data, on-screen projection, or any cheat feature.

Windows MSVC compilation and live CS2 operation remain unverified until the user runs them.

## Test record in packaging environment

- Portable core with GCC C++20 release: **90 passed, 0 failed** (includes new probe-versus-ESP stride regression).
- Portable GUI console controls and wiring checks: **10 passed, 0 failed**.
- Targeted byte-for-byte scope audit versus v0.2.45 ZIP: **four existing files changed**, plus this new handoff. All other source and assets unchanged. Read-only probe and unchanged ESP call paths inspected.
- ASan/UBSan sanitizer attempt: timed out during compilation; **not passed or completed**.
- Existing `tests/audit_projects.py`: fails its original `len(solutions) == 2` assertion because the current source contains three solutions including the GUI solution. It is a stale test assumption and was deliberately left untouched.
- No Windows MSVC compile/link or CS2 live runtime verification was possible in this environment.
