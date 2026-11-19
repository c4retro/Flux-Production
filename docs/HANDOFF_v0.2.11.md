# Flux v0.2.11 handoff

**Source baseline:** `Flux_v0_2_10_Event_Based_Offset_Probe.zip`. Work continues
in a new extracted copy. The older ZIP remains an external rollback snapshot.

## Completed source modifications

1. Removed `StandaloneTest/`, its solution project mapping and build outputs,
   the launcher-only flags, the unused owned-process helper, and DLL test-only
   exports. Runtime bootstrap now rejects any non-CS2 target, including legacy
   mode requests. The DLL ABI structure retains an equivalent reserved field
   layout. Active DLL renderer/menu/graphics and settings code remain intact.
2. Both `probe-*.jsonl` and diagnostic `cs2-*.json` now save under
   `<injector executable directory>/reports/`. Console events are also written
   to JSONL so closing the terminal does not erase them. Normal logs remain
   under `%LOCALAPPDATA%/Flux/logs` (different from diagnostic reports).
3. Bounded wait for client module initialization, observed Steam build guard
   `26598758`, and observed user-session client SHA-256 fingerprint guard.
4. Additional **research-only** candidates: `dwEntityList` module RVA,
   `CCSPlayerController.m_hPlayerPawn` handle field, and
   `CBasePlayerController.m_bIsLocalPlayerController` boolean.
5. Once per five samples the JSONL includes `entity_candidates` with
   candidate controller/pawn slots, team/health/position and inferred head/feet
   projected pixels. The entity list chunk-pointer layout, 0x78 entry stride,
   and projected head height are HYPOTHESES and require live verification.
6. Portable `EntityProjection.h` plus synthetic tests guard index calculations,
   projection center, visibility, invalid W and invalid viewport conditions.

## Windows acceptance checklist (NOT completed in this authoring environment)

- Extract new directory, **Clean + Rebuild both DLL and EXE** in Visual Studio
  2026 Debug x64 and Release x64. Do not mix previous compiled binaries.
- Run `tests/run_windows.ps1` (now builds/test core/launcher without old host).
- Launch CS2 **with `-insecure`** into a private offline/practice map.
  Run `.\injector.exe --probe-cs2` before and after game readiness; verify no
  startup crash, no unexpected game process termination, and report creation.
- Observe several local and bot player entities, stationary camera rotation
  and moving positions. Compare projected coordinates manually against visible
  players: row-major assumption, pawn association, and head estimate are NOT
  verified by static tests.
- Verify normal `.\injector.exe` loads the matching `flux.dll`; press Insert
  to show/hide the original menu, Save settings, and quit cleanly.
- Inspect JSONL final summary, ensure entity snapshot counts and events agree.
- Roll back by switching to untouched v0.2.10 backup if any regressions occur.

## Not implemented

No drawing of boxes or enemy-only ESP in this release. The new data is not
promoted to a VERIFIED game-offset profile; 40 existing values remain research
candidates and 2 definitions remain missing. No game-memory writes in probe.
