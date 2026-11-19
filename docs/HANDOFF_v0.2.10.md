# Flux v0.2.10 - development handoff

## Purpose and preserved baseline

Build on **v0.2.9** source (which in turn incorporated the v0.2.8a link fix).
Preserve the existing CS2 auto-launcher, `flux.dll`, renderer, menu behavior,
settings files, offset research profile, and all Visual Studio project identities.
No changes were made to the DLL/renderer/menu or the normal CS2 startup code.
Only the existing read-only probe was moved into its own translation unit and expanded.

## Implemented

- `injector.exe --probe-cs2`: opt-in, no DLL injection or writes. Native handle
  is opened with read/query rights by `WindowsReadOnlyMemory`; separate lifetime
  handle is SYNCHRONIZE only.
- The Steam build guard is **26598758**; unrecognized or different builds refuse
  to read offset candidates. The build check alone does not verify their semantics.
- The original five candidates are still sampled (pawn, health, team, scene-node,
  origin) and six **additional research candidates** are sampled: `m_lifeState`
  (`uint8`), `m_vecVelocity` (`vec3`), `dwViewAngles` (`vec3`),
  `dwLocalPlayerController` (`pointer64`), `m_iMaxHealth` (`int32`),
  `dwViewMatrix` (`matrix4x4`).
- Candidate names, `OffsetKind`, `DataType`, module and RVA-in-image bounds
  are checked before reading. Structure field offsets are added with overflow
  checks to the current pointer and memory readability is checked before reads.
- Console shows event classifications: player availability, team switches,
  damage, death, subsequent HP restoration, raw life state changes, max health,
  controller readability, and movement start/stop. 30-s heartbeat helps show
  the utility is active. A debounced speed threshold reduces jitter messages.
- A distinct **JSONL** report is saved in `%LOCALAPPDATA%\Flux\reports`.
  First record is session metadata (including observed client.dll SHA256 and
  research candidate values), then each approximately one-second sample with
  timestamps and detailed values, and a summary on exit. View angles and the
  complete 16-value matrix are included for manual controlled comparison.
- `ProbeEvents.h` has no Windows dependencies and is covered by six new portable
  synthetic tests. Original menu and offset tests remain unchanged.
- `docs/evidence/local_behavioral_v0.2.9.json` records the five previously
  supported definitions **without** upgrading their status in `offsets.json`.

## Verify on Windows (not performed here)

1. Keep the known-working v0.2.9 and v0.2.8a folders and binary backups untouched.
2. Extract this v0.2.10 ZIP into a new folder. Open `Injector_EXE/Injector_EXE.sln`.
3. Select `Debug | x64`, **Clean** and **Rebuild**. Only rebuilding the EXE is
   necessary for probe mode. `flux.dll` is not included prebuilt.
4. Ensure the pinned `offsets.json` is alongside `bin/x64/Debug/injector.exe`;
   build copies it only when absent. Check for stale copied profiles.
5. Launch CS2 in a **private `-insecure` session**, enter Aim Botz or your local
   practice map. From PowerShell in `bin/x64/Debug` run:

   ```powershell
   .\injector.exe --probe-cs2
   ```

6. While stationary, note whether speed is near zero. Move/jump: compare
   velocity changes with origin, and watch for `Movement: started/stopped`.
   Rotate the camera several times, without moving the character: inspect
   `view_angles` and `view_matrix` in JSONL for changes; they are *not*
   automatically marked verified. Check `controller_available` and compare
   `max_health`/`life_state_raw` across damage and death. Switch teams, then
   respawn. **Compare values against HUD and observed behavior manually.**
7. Quit the probe with Q/Esc in its console. Report should end with a
   `summary` record. Share this JSONL and any compile/launch errors for review.
8. For normal launcher regression, only test after building the matching DLL
   separately and preserving backups; plain `injector.exe` remains automatic
   `flux.dll` loading, not probe mode.

## Reliability boundaries / unknowns

- All 11 candidates remain research-only in `offsets.json` and cannot be used
  by game features as VERIFIED. Five older fields have evidence of behavioral
  consistency for build 26598758 only; none is fully fingerprint-bound.
- New raw values are plausibility-filtered, not semantically proven. The source
  probe does *not* resolve navmesh, bone arrays, other players or autonomous
  behavior. No aim, ESP, recoil, firing or walkbot functionality is added.
- Sampling is approximately 1 Hz and may miss short lived transitions. Null
  JSON fields mean unreadable/implausible values, not necessarily invalid offsets.
- An interrupted process may leave the JSONL without a final summary; preserve
  the last complete line. Never use these reports as anti-cheat safety claims.
- Windows/MSVC compile, live CS2 correctness, actual telemetry values, and
  game stability are **not tested** in the authoring environment.

## Rollback

Restore the untouched v0.2.9 `Injector_EXE` source/build folder and execute
that version's `--probe-cs2`. `Flux_DLL`/normal launcher source was not
changed by the new probe implementation. Do not overwrite the original
working binaries or versioned copies.
